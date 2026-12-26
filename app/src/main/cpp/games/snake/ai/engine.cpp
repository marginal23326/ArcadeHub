#include "games/snake/ai/engine.h"

#include <algorithm>

namespace snake::ai {
namespace {

uint32_t tableEntries(int depth) {
    if (depth <= 2) return 1u << 14;
    if (depth <= 4) return 1u << 15;
    if (depth <= 6) return 1u << 16;
    if (depth <= 10) return 1u << 18;
    return 1u << 22;
}

int reachable(const Position& pos, int start) {
    const Vec notLeft = Vec::load(kNotLeftColumn);
    const Vec notRight = Vec::load(kNotRightColumn);
    const Vec safe = Vec::load(kAllCells.without(pos.occupied()));
    Bits first;
    first.set(start);
    Vec front = Vec::load(first);
    Vec visited = front;
    int count = 1;
    while (front.any()) {
        front = front.neighbors(notLeft, notRight).without(visited) & safe;
        visited = visited | front;
        count += front.count();
    }
    return count;
}

// Used when the search has no move: the roomiest free neighbour.
Dir fallbackMove(const Position& pos, const Agent& me) {
    Dir best = Dir::Up;
    int bestCount = 0;
    for (int dir = 0; dir < 4; ++dir) {
        const int cell = kGeometry.step[me.body.head()][dir];
        if (cell < 0 || pos.occupied().test(cell)) continue;
        const int count = reachable(pos, cell);
        if (count > bestCount) {
            best = static_cast<Dir>(dir);
            bestCount = count;
        }
    }
    return best;
}

}  // namespace

void load(const Board& board, int self, Position& pos, Agent& me, Agent& enemy) {
    pos = {};
    for (int i = 0; i < kCells; ++i) {
        if (board.walls[i]) pos.walls.set(i);
        if (board.food[i]) pos.food.set(i);
    }
    Agent* agents[2] = {&me, &enemy};
    for (int side = 0; side < 2; ++side) {
        const Snake& snake = board.snakes[side == 0 ? self : 1 - self];
        *agents[side] = {};
        agents[side]->health = snake.health;
        for (int i = 0; i < snake.length; ++i) {
            const int cell = snake.body[i].index();
            agents[side]->body.pushBack(cell);
            pos.assign(cell, kMine + side);
        }
    }
}

Engine::Engine(const Weights& weights) : evaluator_(weights), search_(evaluator_, zobrist_, table_) {}

Decision Engine::decide(const Board& board, int self, const Limits& limits) {
    const auto started = Search::Clock::now();
    Position pos;
    Agent me, enemy;
    load(board, self, pos, me, enemy);

    uint32_t entries = tableEntries(limits.maxDepth);
    if (limits.maxTableEntries > 0) entries = std::min(entries, limits.maxTableEntries);
    table_.prepare(entries);

    Search::Clock::time_point deadline{};
    if (limits.moveTimeMs > 0) deadline = started + std::chrono::milliseconds(limits.moveTimeMs);
    const RootResult root =
        search_.run(pos, me, enemy, std::max(1, limits.maxDepth), deadline, limits.cancel);

    Decision out;
    out.move = root.move >= 0 ? static_cast<Dir>(root.move) : fallbackMove(pos, me);
    out.score = root.score;
    out.depth = root.depth;
    out.timedOut = root.timedOut;
    out.nodes = search_.nodes();
    out.childCount = root.childCount;
    std::copy(root.children, root.children + root.childCount, out.children);
    return out;
}

}  // namespace snake::ai
