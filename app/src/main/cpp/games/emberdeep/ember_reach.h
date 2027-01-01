#pragma once

#include <vector>

#include "games/emberdeep/ember_world.h"

// Proves where the hero can get to, by running, falling and jumping through the
// cave with the game's own numbers and no abilities at all. The tiles it is
// given already have gates standing open.
class Reach {
public:
    static constexpr int kW = World::kWidth, kH = World::kHeight;

    Reach();
    std::vector<Tile> tiles;  // fill before the first explore; afterwards use set()
    const std::atomic<bool>* stop = nullptr;  // set to abandon explore()
    bool stopped() const { return stop && stop->load(std::memory_order_relaxed); }

    void set(int x, int y, Tile tile);  // and forget what depended on it
    void link(int a, int b);            // a gate that an ability passes, both ways
    bool stands(int x, int y) const;    // the hero can rest with feet in this tile

    // Flood from `start`, then backwards to find what can return to it.
    void explore(int start);
    bool reached(int node) const { return forward_[node]; }
    bool returns(int node) const { return back_[node]; }
    const std::vector<int>& visited() const { return order_; }
    const std::vector<int>& next(int node) const { return cache_[node]; }  // of a visited node

private:
    Tile at(int x, int y) const {
        return static_cast<unsigned>(x) >= kW || static_cast<unsigned>(y) >= kH ? Tile::Rock : tiles[y * kW + x];
    }
    static constexpr int kAloft = -2;       // a flight not yet over
    static constexpr float kNever = 1e9f;  // fly to the end, without pausing

    // One press of the buttons, part way through. A copy flies on by itself, so
    // presses that begin alike share their first moments.
    struct Flight {
        float x, y, vy;
        float dropping = 0.0f;  // seconds left of falling through a ledge
        float vx = 0.0f, t = 0.0f;
        float took = 0.0f;  // the last moment the buttons were read
        int step = 0;
        int end = kAloft;  // once over: the node reached, or -1
        bool off = false;  // a jump yet to leave the ground: its first step is its own
    };

    // Tile bounds, inclusive, of everything a node's edges were worked out from.
    struct Box {
        int x0, y0, x1, y1;
        bool holds(int x, int y) const { return x >= x0 && x <= x1 && y >= y0 && y <= y1; }
    };

    void edges(int node, std::vector<int>& out);
    // Flies on until the flight is over or its clock reaches `pause`. Running is
    // held from `after` to `until`.
    void fly(Flight& f, int dir, float after, float until, float pause);
    int settle(float x, float y) const;
    void countCrowd();

    std::vector<std::vector<int>> cache_;
    std::vector<uint8_t> known_, forward_, back_;
    std::vector<std::vector<int>> links_;
    std::vector<int> order_;
    std::vector<int> into_, next_, from_, home_;  // explore()'s edges turned round

    std::vector<Box> read_;        // per node, while it is known
    std::vector<uint8_t> stale_;   // a far tile it read has changed since
    std::vector<uint8_t> listed_;  // already in far_
    std::vector<int> far_;         // nodes that read beyond where set() looks
    // How many tiles other than air lie in the 3 by 5 around each one, the map's
    // outside included. Where there are none, a step of flight can touch nothing.
    std::vector<uint8_t> crowd_;
    // The positions flown through while working out the current node.
    float left_ = 0.0f, right_ = 0.0f, top_ = 0.0f, bottom_ = 0.0f;
};
