#pragma once

#include <array>
#include <cstdint>

#include "core/rng.h"

// Snake duel rules (Battlesnake style), independent of drawing and input.
constexpr int kBoardSize = 11;
constexpr int kCells = kBoardSize * kBoardSize;

enum class Dir : uint8_t { Up, Right, Down, Left };

struct Cell {
    int8_t x = 0, y = 0;

    bool operator==(Cell o) const { return x == o.x && y == o.y; }
    bool inside() const { return x >= 0 && y >= 0 && x < kBoardSize && y < kBoardSize; }
    int index() const { return y * kBoardSize + x; }
    Cell step(Dir d) const {
        constexpr int8_t dx[4] = {0, 1, 0, -1};
        constexpr int8_t dy[4] = {-1, 0, 1, 0};
        const int i = static_cast<int>(d);
        return {static_cast<int8_t>(x + dx[i]), static_cast<int8_t>(y + dy[i])};
    }
};

inline bool isReverse(Dir a, Dir b) {
    return ((static_cast<int>(a) + 2) & 3) == static_cast<int>(b);
}

struct Snake {
    static constexpr int kStartLength = 3;
    static constexpr int kMaxHealth = 100;

    std::array<Cell, kCells + 1> body{};  // [0] is the head
    Cell previousTail{};                  // where the tail was before the last step
    int length = 0;
    int health = kMaxHealth;
    Dir dir = Dir::Up;
    bool alive = true;
    bool grew = false;  // ate on the last step

    Cell head() const { return body[0]; }
};

struct Board {
    Snake snakes[2];
    std::array<bool, kCells> walls{};
    std::array<bool, kCells> food{};
    int foodCount = 0;
    int turn = 0;
};

enum class Outcome { Running, FirstWins, SecondWins, Draw };

namespace snake {

constexpr int kMinFood = 2;
constexpr float kExtraFoodChance = 0.15f;

void reset(Board& board, int map, Rng& rng);
// Moves both snakes at once. A request to reverse is ignored.
Outcome step(Board& board, Dir first, Dir second, Rng& rng);

}  // namespace snake
