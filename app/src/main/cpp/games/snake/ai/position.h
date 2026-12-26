#pragma once

#include <cstdlib>

#include "games/snake/ai/bits.h"

// Search state. Cells are indices y * 11 + x with y upwards.
namespace snake::ai {

struct Geometry {
    int8_t x[kCells]{}, y[kCells]{};
    int8_t step[kCells][4]{};  // neighbour per Dir, -1 off the board

    constexpr Geometry() {
        for (int i = 0; i < kCells; ++i) {
            const int cx = i % kBoardSize, cy = i / kBoardSize;
            x[i] = static_cast<int8_t>(cx);
            y[i] = static_cast<int8_t>(cy);
            step[i][0] = static_cast<int8_t>(cy + 1 < kBoardSize ? i + kBoardSize : -1);
            step[i][1] = static_cast<int8_t>(cy > 0 ? i - kBoardSize : -1);
            step[i][2] = static_cast<int8_t>(cx > 0 ? i - 1 : -1);
            step[i][3] = static_cast<int8_t>(cx + 1 < kBoardSize ? i + 1 : -1);
        }
    }
};
inline constexpr Geometry kGeometry{};

inline int manhattan(int a, int b) {
    return std::abs(kGeometry.x[a] - kGeometry.x[b]) + std::abs(kGeometry.y[a] - kGeometry.y[b]);
}

// Ring buffer of body cells, [0] = head.
class Body {
public:
    int size() const { return size_; }
    int at(int i) const { return cells_[(head_ + i) & kMask]; }
    int head() const { return cells_[head_]; }
    int tail() const { return at(size_ - 1); }

    void pushFront(int cell) {
        head_ = (head_ - 1) & kMask;
        cells_[head_] = static_cast<uint8_t>(cell);
        ++size_;
    }
    void popFront() {
        head_ = (head_ + 1) & kMask;
        --size_;
    }
    int popBack() {
        const int cell = tail();
        --size_;
        return cell;
    }
    void pushBack(int cell) {
        cells_[(head_ + size_) & kMask] = static_cast<uint8_t>(cell);
        ++size_;
    }

private:
    static constexpr unsigned kMask = 127;
    static_assert(kCells + 2 <= kMask);

    uint8_t cells_[kMask + 1];
    unsigned head_ = 0;
    int size_ = 0;
};

struct Agent {
    Body body;
    int health = 0;
};

enum Piece : int { kEmpty = 0, kFood = 1, kMine = 2, kTheirs = 3 };

struct Position {
    Bits food;
    Bits bodies[2];  // me, enemy
    Bits walls;      // not part of the reference rules; empty on the open map

    Bits occupied() const { return bodies[0] | bodies[1] | walls; }

    int get(int cell) const {
        if (bodies[0].test(cell)) return kMine;
        if (bodies[1].test(cell)) return kTheirs;
        return food.test(cell) ? kFood : kEmpty;
    }

    void add(int cell, int piece) {
        if (piece == kMine) bodies[0].set(cell);
        else if (piece == kTheirs) bodies[1].set(cell);
        else if (piece == kFood) food.set(cell);
    }
    void remove(int cell, int piece) {
        if (piece == kMine) bodies[0].reset(cell);
        else if (piece == kTheirs) bodies[1].reset(cell);
        else if (piece == kFood) food.reset(cell);
    }
    void assign(int cell, int piece) {
        food.reset(cell);
        bodies[0].reset(cell);
        bodies[1].reset(cell);
        add(cell, piece);
    }
};

}  // namespace snake::ai
