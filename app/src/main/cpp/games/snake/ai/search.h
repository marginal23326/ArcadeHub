#pragma once

#include <atomic>
#include <chrono>

#include "games/snake/ai/eval.h"
#include "games/snake/ai/table.h"
#include "games/snake/ai/zobrist.h"

namespace snake::ai {

struct RootMove {
    Dir dir;
    int score;
    bool ate;
};

struct RootResult {
    int score = 0;
    int move = -1;  // Dir, -1 = none
    int depth = 0;  // iteration that produced it
    bool timedOut = false;  // the deadline stopped a deeper iteration
    int childCount = 0;
    RootMove children[4];
};

struct Move {
    uint8_t cell, dir;
};

struct MoveList {
    Move moves[4];
    int count = 0;

    void push(Move m) { moves[count++] = m; }
};

// Iterative deepening alpha-beta over simultaneous turns: my move, then the
// enemy's worst reply (PVS on my moves).
class Search {
public:
    using Clock = std::chrono::steady_clock;

    Search(const Evaluator& eval, const Zobrist& zobrist, Table& table);

    // `deadline` of Clock::time_point{} means none. Neither it nor `cancel` ends
    // the first iteration, so there is always a move.
    RootResult run(Position& pos, Agent& me, Agent& enemy, int maxDepth, Clock::time_point deadline,
                   const std::atomic<bool>* cancel);

    uint64_t nodes() const { return nodes_; }

private:
    struct Reply {
        Move mine;
        const MoveList* replies;
        int depth, alpha, beta;
        uint64_t hash;
        int qDepth;
    };
    // Everything a turn changes, saved whole: copying back beats undoing it piece by piece.
    struct Saved {
        Bits food, bodies[2];
        Body::Mark marks[2];
        int health[2];
    };

    int node(int depth, int alpha, int beta, uint64_t hash, int qDepth);
    int worstReply(const Reply& query, int& replyDir);
    int searchTurn(Move mine, Move theirs, int depth, int alpha, int beta, uint64_t hash, int qDepth);
    int preferHopeful(const RootResult& root, uint64_t hash);
    bool extendLeaf(int qDepth) const;
    bool poll();
    Bits blocked() const;
    MoveList safeMoves(int side, const Bits& blocked) const;
    void order(MoveList& list, int head, const int* history, int hint) const;
    uint64_t makeMove(int side, Move move, uint64_t hash);
    Saved save() const;
    void restore(const Saved& saved);

    const Evaluator& eval_;
    const Zobrist& zobrist_;
    Table& table_;
    Position* pos_ = nullptr;
    Agent* agents_[2]{};
    Clock::time_point deadline_{};
    const std::atomic<bool>* cancel_ = nullptr;
    uint64_t nodes_ = 0;
    int rootDepth_ = 0;
    int rootFirst_ = kNoDir;
    bool aborted_ = false;
    RootResult current_;
    int history_[2][kCells * 4];
};

}  // namespace snake::ai
