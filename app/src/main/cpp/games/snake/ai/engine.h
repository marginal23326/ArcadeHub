#pragma once

#include <atomic>

#include "games/snake/ai/search.h"

// The bot: a C++ port of strongsnake's snake-ai (single threaded, no network).
// Matches it move for move at a fixed depth on boards without walls.
namespace snake::ai {

struct Limits {
    int maxDepth = 8;               // in turns
    int moveTimeMs = 0;             // 0 = no time limit
    uint32_t maxTableEntries = 0;   // 0 = size by depth only
    const std::atomic<bool>* cancel = nullptr;
};

struct Decision {
    Dir move = Dir::Up;
    int score = 0;
    int depth = 0;
    bool timedOut = false;
    uint64_t nodes = 0;
    int childCount = 0;
    RootMove children[4];  // root moves of the last finished iteration
};

// Holds the hash table and keys; reuse it between turns. Not thread safe.
class Engine {
public:
    explicit Engine(const Weights& weights = {});

    // Both snakes must be alive.
    Decision decide(const Board& board, int self, const Limits& limits);

private:
    Evaluator evaluator_;
    Zobrist zobrist_;
    Table table_;
    Search search_;
};

void load(const Board& board, int self, Position& pos, Agent& me, Agent& enemy);

}  // namespace snake::ai
