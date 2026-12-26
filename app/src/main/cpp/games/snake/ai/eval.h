#pragma once

#include "games/snake/ai/position.h"

namespace snake::ai {

// Outcomes stay ordered loss < draw < 0 < win and far above the weights.
struct Weights {
    int win = 1'000'000'000;
    int loss = -1'000'000'000;
    int draw = -100'000'000;
    int length = 826;
    int eatReward = 14'193;
    int eatUrgency = 32;  // percent of eatReward added per ply still to search
    int territory = 3'265;
    double foodIntensity = 5'370.1582;
    double foodThreshold = 46.612;
    double foodExponent = 0.4783;
};

struct Territory {
    int mine = 0, theirs = 0;
    int myFoodTurn = 0, theirFoodTurn = 0;  // turn the flood first reaches food, 0 = never
    int myFood = 0, theirFood = 0;
};

// Snakes at least this long make a position a dense tail race.
constexpr int kDenseLength = 16;

class Evaluator {
public:
    explicit Evaluator(const Weights& weights);

    const Weights& weights() const { return weights_; }
    int evaluate(Position& pos, const Agent& me, const Agent& enemy) const;
    // Voronoi split with both tails about to leave. `pos` is restored on return.
    static Territory territory(Position& pos, const Agent& me, const Agent& enemy);

private:
    double panic(int buffer) const;

    static constexpr int kPanicEntries = 128;

    Weights weights_;
    double panic_[kPanicEntries];
};

}  // namespace snake::ai
