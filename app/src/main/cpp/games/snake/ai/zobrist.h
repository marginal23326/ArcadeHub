#pragma once

#include "games/snake/ai/position.h"

namespace snake::ai {

struct Zobrist {
    uint64_t piece[kCells][4]{};
    uint64_t head[kCells][2]{};
    uint64_t tail[kCells][2]{};
    uint64_t health[2][101]{};

    Zobrist() {
        uint64_t seed = 0x9E3779B97F4A7C15ull ^ (static_cast<uint64_t>(kBoardSize) << 32) ^
                        (static_cast<uint64_t>(kBoardSize) << 8);
        auto next = [&seed] {
            seed += 0x9E3779B97F4A7C15ull;
            uint64_t z = seed;
            z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
            z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
            return z ^ (z >> 31);
        };
        for (auto& cell : piece) {
            for (int p = 1; p < 4; ++p) cell[p] = next();
        }
        for (auto& cell : head) {
            for (uint64_t& key : cell) key = next();
        }
        for (auto& cell : tail) {
            for (uint64_t& key : cell) key = next();
        }
        for (int h = 0; h <= 100; ++h) {
            health[0][h] = next();
            health[1][h] = next();
        }
    }

    uint64_t ofHealth(int side, int value) const {
        return health[side][value < 0 ? 0 : value > 100 ? 100 : value];
    }

    // The cell sets alone cannot tell a snake from its reverse.
    uint64_t ends(int side, const Body& body) const { return head[body.head()][side] ^ tail[body.tail()][side]; }

    uint64_t hash(const Position& pos, const Agent& me, const Agent& enemy) const {
        uint64_t h = 0;
        pos.food.forEach([&](int c) { h ^= piece[c][kFood]; });
        pos.bodies[0].forEach([&](int c) { h ^= piece[c][kMine]; });
        pos.bodies[1].forEach([&](int c) { h ^= piece[c][kTheirs]; });
        h ^= ofHealth(0, me.health) ^ ends(0, me.body);
        h ^= ofHealth(1, enemy.health) ^ ends(1, enemy.body);
        return h;
    }
};

}  // namespace snake::ai
