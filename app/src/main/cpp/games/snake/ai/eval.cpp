#include "games/snake/ai/eval.h"

#include <algorithm>
#include <climits>
#include <cmath>

namespace snake::ai {
namespace {

// Turns of body release the flood models; later segments stay walls.
constexpr int kReleaseTurns = 16;
constexpr double kCrampThreshold = 1.3;  // territory cells per body segment
constexpr double kCrampWeight = 100.0;
constexpr double kEnemyPullPercent = 150.0;
constexpr int kFoodRaceCap = 6;
constexpr int kFoodRaceNever = 20;

// Frees one body segment per turn, tail first.
struct Release {
    int wait;  // turns before the first segment leaves
    int next;  // next segment from the head; 0 = used up

    int step(const Body& body) {
        if (wait > 0) {
            --wait;
            return kNoCell;
        }
        if (next == 0) return kNoCell;
        const int i = next--;
        const int cell = body.at(i);
        // Stacked segments: the one nearer the head frees the cell.
        if (i >= 2 && body.at(i - 1) == cell) return kNoCell;
        return cell;
    }
};

// Both fronts advance one step per turn. A contested cell goes to the longer snake;
// with equal lengths to neither. `Edge` is the sign of my length minus theirs.
// Both snakes' tails count as open: they are about to leave.
template <int Edge>
Territory flood(const Position& pos, const Agent& me, const Agent& enemy, const Bits& leaving) {
    const int myLen = me.body.size(), theirLen = enemy.body.size();

    Bits headCells;
    headCells.set(me.body.head());
    headCells.set(enemy.body.head());
    const Vec heads = Vec::load(headCells);
    const Bits foodCells = pos.food.without(leaving);
    const Bits bodies = (pos.bodies[0] | pos.bodies[1]).without(leaving);
    const Vec food = Vec::load(foodCells);
    const Vec notLeft = Vec::load(kNotLeftColumn);
    const Vec notRight = Vec::load(kNotRightColumn);

    const int myDelay = me.health >= 100, theirDelay = enemy.health >= 100;
    const int horizon = std::min(std::max(myLen + myDelay, theirLen + theirDelay), kReleaseTurns);
    Release myRelease{myDelay, myLen - 1};
    Release theirRelease{theirDelay, theirLen - 1};

    // Reaching food means eating it: the tail stays one turn longer (first food only).
    Territory out;
    bool myAte = !foodCells.any(), theirAte = myAte;

    Vec front0 = Vec::cell(me.body.head());
    Vec front1 = Vec::cell(enemy.body.head());
    Vec unvisited = Vec::load(kAllCells.without(bodies | pos.walls | headCells));  // by both fronts
    Vec adjacent0 = Vec::zero(), adjacent1 = Vec::zero();
    Vec owned0 = Vec::zero(), owned1 = Vec::zero();

    for (int turn = 1;; ++turn) {
        const Vec raw0 = front0.neighbors(notLeft, notRight);
        const Vec raw1 = front1.neighbors(notLeft, notRight);
        adjacent0 = adjacent0 | raw0;
        adjacent1 = adjacent1 | raw1;
        front0 = raw0 & unvisited;
        front1 = raw1 & unvisited;

        if (!(myAte && theirAte)) {
            const Hits hit = Vec::any(front0 & food, front1 & food);
            if (!myAte && hit.first) {
                myAte = true;
                out.myFoodTurn = turn;
                ++myRelease.wait;
            }
            if (!theirAte && hit.second) {
                theirAte = true;
                out.theirFoodTurn = turn;
                ++theirRelease.wait;
            }
        }
        if (turn <= kReleaseTurns) {
            const Vec freed = (Vec::cell(myRelease.step(me.body)) | Vec::cell(theirRelease.step(enemy.body)))
                                  .without(heads);
            unvisited = unvisited | freed;
            front0 = front0 | (freed & adjacent0);
            front1 = front1 | (freed & adjacent1);
        }

        // Every cell either front reached is now spoken for, won or not.
        const Vec reached = front0 | front1;
        const Vec contested = front0 & front1;
        unvisited = unvisited.without(reached);
        if (Edge <= 0) front0 = front0.without(contested);
        if (Edge >= 0) front1 = front1.without(contested);
        owned0 = owned0 | front0;
        owned1 = owned1 | front1;
        // A body that is still leaving can open a way later, so look only from the horizon on.
        if (turn >= horizon && !(front0 | front1).any()) break;
    }

    Vec::count(owned0, owned1, out.mine, out.theirs);
    Vec::count(owned0 & food, owned1 & food, out.myFood, out.theirFood);
    return out;
}

int nearestFood(const Bits& food, int from) {
    int best = INT_MAX;
    food.forEach([&](int cell) { best = std::min(best, manhattan(from, cell)); });
    return best;
}

}  // namespace

Evaluator::Evaluator(const Weights& weights) : weights_(weights) {
    panic_[0] = 0.0;
    for (int b = 1; b < kPanicEntries; ++b) {
        panic_[b] = weights.foodIntensity *
                    std::pow(weights.foodThreshold / (static_cast<double>(b) + 1.0), weights.foodExponent);
    }
}

// Pull toward food per step of distance, with `buffer` turns of health to spare.
double Evaluator::panic(int buffer) const {
    if (buffer <= 0) return weights_.foodIntensity * 100.0;
    return panic_[std::min(buffer, kPanicEntries - 1)];
}

Territory Evaluator::territory(const Position& pos, const Agent& me, const Agent& enemy) {
    Bits leaving;
    if (me.health < 100) leaving.set(me.body.tail());
    if (enemy.health < 100) leaving.set(enemy.body.tail());

    const int edge = me.body.size() - enemy.body.size();
    if (edge > 0) return flood<1>(pos, me, enemy, leaving);
    if (edge < 0) return flood<-1>(pos, me, enemy, leaving);
    return flood<0>(pos, me, enemy, leaving);
}

int Evaluator::evaluate(const Position& pos, const Agent& me, const Agent& enemy) const {
    if (me.health <= 0) return weights_.loss;
    if (enemy.health <= 0) return weights_.win;

    const int unit = weights_.territory;
    const Territory t = territory(pos, me, enemy);

    int score = me.body.size() * weights_.length;
    score += (t.mine - t.theirs) * unit;
    const auto cramp = [](int count, int length) {
        return std::max(0.0, kCrampThreshold - static_cast<double>(count) / static_cast<double>(length));
    };
    score += static_cast<int>((cramp(t.theirs, enemy.body.size()) - cramp(t.mine, me.body.size())) * kCrampWeight *
                              static_cast<double>(unit));
    score += (t.myFood - t.theirFood) * unit * 3;

    if (pos.food.any()) {
        // Path distance around bodies when the flood found food, else straight line.
        const int myDist = t.myFoodTurn > 0 ? t.myFoodTurn : nearestFood(pos.food, me.body.head());
        score -= static_cast<int>(static_cast<double>(myDist) * panic(me.health - myDist));

        const int theirDist = t.theirFoodTurn > 0 ? t.theirFoodTurn : nearestFood(pos.food, enemy.body.head());
        score += static_cast<int>(static_cast<double>(theirDist) * panic(enemy.health - theirDist) *
                                  kEnemyPullPercent / 100.0);

        const int mine = t.myFoodTurn > 0 ? t.myFoodTurn : kFoodRaceNever;
        const int theirs = t.theirFoodTurn > 0 ? t.theirFoodTurn : kFoodRaceNever;
        score += std::max(-kFoodRaceCap, std::min(kFoodRaceCap, theirs - mine)) * unit;
    }
    return score;
}

}  // namespace snake::ai
