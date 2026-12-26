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
            return -1;
        }
        if (next == 0) return -1;
        const int i = next--;
        const int cell = body.at(i);
        // Stacked segments: the one nearer the head frees the cell.
        if (i >= 2 && body.at(i - 1) == cell) return -1;
        return cell;
    }
};

// Both fronts advance one step per turn. A contested cell goes to the longer snake;
// with equal lengths to neither.
Territory flood(const Position& pos, const Agent& me, const Agent& enemy) {
    const int myLen = me.body.size(), theirLen = enemy.body.size();

    Bits heads;
    heads.set(me.body.head());
    heads.set(enemy.body.head());
    const Vec open = Vec::load(kAllCells.without(pos.occupied() | heads));
    const Vec food = Vec::load(pos.food);
    const Vec notLeft = Vec::load(kNotLeftColumn);
    const Vec notRight = Vec::load(kNotRightColumn);

    const int myDelay = me.health >= 100, theirDelay = enemy.health >= 100;
    const int horizon = std::min(std::max(myLen + myDelay, theirLen + theirDelay), kReleaseTurns);
    Release myRelease{myDelay, myLen - 1};
    Release theirRelease{theirDelay, theirLen - 1};

    // Reaching food means eating it: the tail stays one turn longer (first food only).
    Territory out;
    bool myAte = !pos.food.any(), theirAte = myAte;

    Bits a, b;
    a.set(me.body.head());
    b.set(enemy.body.head());
    Vec front[2] = {Vec::load(a), Vec::load(b)};
    Vec unvisited[2] = {open, open};
    Vec adjacent[2] = {Vec::zero(), Vec::zero()};
    Vec owned[2] = {Vec::zero(), Vec::zero()};
    const bool killMine = myLen <= theirLen, killTheirs = theirLen <= myLen;

    for (int turn = 1;; ++turn) {
        for (int i = 0; i < 2; ++i) {
            const Vec raw = front[i].neighbors(notLeft, notRight);
            adjacent[i] = adjacent[i] | raw;
            front[i] = raw & unvisited[i];
        }
        if (!myAte && (front[0] & food).any()) {
            myAte = true;
            out.myFoodTurn = turn;
            ++myRelease.wait;
        }
        if (!theirAte && (front[1] & food).any()) {
            theirAte = true;
            out.theirFoodTurn = turn;
            ++theirRelease.wait;
        }
        if (turn <= kReleaseTurns) {
            const int c0 = myRelease.step(me.body);
            const int c1 = theirRelease.step(enemy.body);
            if (c0 >= 0 || c1 >= 0) {
                Bits bits;
                if (c0 >= 0) bits.set(c0);
                if (c1 >= 0) bits.set(c1);
                bits = bits.without(heads);
                if (bits.any()) {
                    const Vec freed = Vec::load(bits);
                    for (int i = 0; i < 2; ++i) {
                        unvisited[i] = unvisited[i] | freed;
                        front[i] = front[i] | (freed & adjacent[i]);
                    }
                }
            }
        }
        const Vec contested = front[0] & front[1];
        if (killMine) front[0] = front[0].without(contested);
        if (killTheirs) front[1] = front[1].without(contested);
        if (myLen == theirLen) {
            unvisited[0] = unvisited[0].without(contested);
            unvisited[1] = unvisited[1].without(contested);
        }
        const Vec taken = front[0] | front[1];
        if (!taken.any()) {
            // A body that is still leaving can open a way later.
            if (turn >= horizon) break;
            continue;
        }
        owned[0] = owned[0] | front[0];
        owned[1] = owned[1] | front[1];
        unvisited[0] = unvisited[0].without(taken);
        unvisited[1] = unvisited[1].without(taken);
    }

    out.mine = owned[0].count();
    out.theirs = owned[1].count();
    out.myFood = (owned[0] & food).count();
    out.theirFood = (owned[1] & food).count();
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

Territory Evaluator::territory(Position& pos, const Agent& me, const Agent& enemy) {
    const Agent* agents[2] = {&me, &enemy};
    int cell[2], piece[2];
    for (int i = 0; i < 2; ++i) {
        cell[i] = agents[i]->health < 100 ? agents[i]->body.tail() : -1;
        piece[i] = cell[i] >= 0 ? pos.get(cell[i]) : kEmpty;
    }
    for (int c : cell) {
        if (c >= 0) pos.assign(c, kEmpty);
    }
    const Territory result = flood(pos, me, enemy);
    for (int i = 0; i < 2; ++i) {
        if (cell[i] >= 0) pos.assign(cell[i], piece[i]);
    }
    return result;
}

int Evaluator::evaluate(Position& pos, const Agent& me, const Agent& enemy) const {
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
