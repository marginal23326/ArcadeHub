// Growing the mountain: where the lands lie, how their rooms are cut, how they
// join, what hides in them, and the proof that it can all be walked.
// Shared by the files here: sizes, helpers, small types and the builder class.
#pragma once

#include <algorithm>
#include <climits>
#include <cmath>
#include <cstdlib>
#include <functional>
#include <memory>
#include <queue>

#include "games/emberdeep/ember_reach.h"
#include "games/emberdeep/ember_world.h"

namespace worldgen {

constexpr int kW = World::kChunkW;
constexpr int kH = World::kChunkH;
constexpr int kCols = World::kCols;
constexpr int kRows = World::kRows;
constexpr int kWidth = World::kWidth;
constexpr int kHeight = World::kHeight;
constexpr int kChunks = World::kChunks;
constexpr int kFloor = 8;  // row of a cell's floor
constexpr float kLanternGap = 34.0f;

inline int column(int cell) { return cell % kCols; }
inline int row(int cell) { return cell / kCols; }
inline int originX(int cell) { return column(cell) * kW; }
inline int originY(int cell) { return row(cell) * kH; }
inline int cellAt(int c, int r) { return r * kCols + c; }
inline bool onGrid(int c, int r) { return c >= 0 && c < kCols && r >= 0 && r < kRows; }

inline uint32_t hash(int x, int y, uint32_t salt) {
    uint32_t h = static_cast<uint32_t>(x) * 374761393u + static_cast<uint32_t>(y) * 668265263u + salt * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}
// Smooth noise, -1 to 1.
inline float noise(float x, float y, uint32_t salt) {
    const float ix = std::floor(x), iy = std::floor(y);
    float fx = x - ix, fy = y - iy;
    fx = fx * fx * (3.0f - 2.0f * fx);
    fy = fy * fy * (3.0f - 2.0f * fy);
    auto v = [&](int dx, int dy) {
        return (hash(static_cast<int>(ix) + dx, static_cast<int>(iy) + dy, salt) >> 8) * (2.0f / 16777216.0f) - 1.0f;
    };
    const float top = v(0, 0) + (v(1, 0) - v(0, 0)) * fx, low = v(0, 1) + (v(1, 1) - v(0, 1)) * fx;
    return top + (low - top) * fy;
}

enum class Way : uint8_t { Open, Veil, Plug, Wall, Bounce, Lever };

struct Join {
    int a, b;  // cells; `a` is the left or upper one
    Way way;
    int door = -1;  // boss whose arena this is the way into
};

struct Pt {
    int x, y;
};

}  // namespace worldgen

using namespace worldgen;

class WorldBuilder {
public:
    WorldBuilder(World& world, uint32_t seed, const std::atomic<bool>* stop);
    bool build(bool finish);
    void prepare();

    bool complete = false;  // every part laid, proven or not

private:
    World& w;
    Rng rng;
    uint32_t salt;
    const std::atomic<bool>* stop_;
    int8_t land[kChunks];
    std::vector<Join> joins;
    std::vector<uint8_t> inside, locked;  // carved by a room; not to be tampered with
    std::vector<uint8_t> gated;           // and here not even a ledge may go
    std::vector<uint8_t> loose;           // a ledge that may come down again if no way uses it
    std::vector<int> mustReach;           // nodes the prover has to visit
    std::vector<std::pair<int, int>> abilityLinks;
    int arenaCell[World::kBosses], doorCell[World::kBosses], doorSide[World::kBosses];
    int startCell = 0, altarCell = 0;
    std::vector<int> roomDepth;                // joins from the start
    std::vector<Pt> used;                     // features already placed
    bool mirrored = false;
    struct Doorway { int bx, fr; bool wall; };
    std::vector<Doorway> doorways;
    struct Barred {
        std::vector<int> gate;
        int left, right;
    };
    std::vector<Barred> pendingLevers;
    std::vector<int> relics;
    // The search stair() last made, kept so that only what it marked is cleared.
    std::vector<int> came, trail;
    std::vector<uint8_t> reached;

    Tile at(int x, int y) const { return w.at(x, y); }

    bool stopped() const { return stop_ && stop_->load(std::memory_order_relaxed); }

    void put(int x, int y, Tile t) {
        if (x > 0 && y > 0 && x < kWidth - 1 && y < kHeight - 1) {
            w.tiles_[y * kWidth + x] = t;
            loose[y * kWidth + x] = 0;
        }
    }

    void fill(int x, int y, int width, int height, Tile t) {
        for (int j = y; j < y + height; ++j) {
            for (int i = x; i < x + width; ++i) put(i, j, t);
        }
    }

    void lock(int x, int y, int width, int height) {
        for (int j = std::max(0, y); j < std::min(kHeight, y + height); ++j) {
            for (int i = std::max(0, x); i < std::min(kWidth, x + width); ++i) locked[j * kWidth + i] = 1;
        }
    }

    void forbid(int x, int y, int width, int height) {
        lock(x, y, width, height);
        for (int j = std::max(0, y); j < std::min(kHeight, y + height); ++j) {
            for (int i = std::max(0, x); i < std::min(kWidth, x + width); ++i) gated[j * kWidth + i] = 1;
        }
    }

    bool isArena(int cell) const {
        for (int i = 0; i < World::kBosses; ++i) {
            const int dx = column(cell) - column(arenaCell[i]), dy = row(cell) - row(arenaCell[i]);
            if (dx >= 0 && dx < 2 && dy >= 0 && dy < 2) return true;
        }
        return false;
    }

    template <class Visit>
    void neighbours(int cell, Visit&& visit) const {
        const int c = column(cell), r = row(cell);
        if (c > 0) visit(cell - 1);
        if (c < kCols - 1) visit(cell + 1);
        if (r > 0) visit(cell - kCols);
        if (r < kRows - 1) visit(cell + kCols);
    }

    template <class T>
    void shuffle(std::vector<T>& v) {
        for (int i = static_cast<int>(v.size()) - 1; i > 0; --i) std::swap(v[i], v[rng.below(i + 1)]);
    }

    // Rock underfoot with room to stand.
    bool floorAt(int x, int y) const {
        return at(x, y) == Tile::Air && at(x, y - 1) == Tile::Air && at(x, y + 1) == Tile::Rock;
    }

    int node(int x, int y) const { return y * kWidth + x; }

    // builder.cpp
    void reset();

    // layout.cpp
    bool layout();
    bool path(int from, int to, int region, bool exact);
    std::vector<std::pair<int, int>> pairs(int a, int b) const;
    void paintRegions();

    // rooms.cpp
    void makeRooms();
    void carveRoom(int index);
    void carveArena(int index);

    // furnish.cpp
    bool clear(int x0, int y0, int x1, int y1) const;
    int drop(int x, int y) const;
    void furnish(int index);

    // joins.cpp
    Join join(int a, int b, Way way) const;
    bool planJoins();
    bool joined(int a, int b) const;
    void measure();

    // ways.cpp
    void ladder(int x, int top);
    void bridge(int x, int y);
    void reachIn(int x, int fr, int dir);
    void cut(const Join& j);
    void cutAcross(const Join& j);
    void relayDoorways();
    void cutDown(const Join& j);
    void climb(const Join& j);
    void cutHeart();

    // drafts.cpp
    void placeDrafts();

    // features.cpp
    bool findSpot(int room, Pt& out, int apart = 5, float glow = 0.0f);
    bool farFromLanterns(int x, int y, float gap) const;
    void lanternIn(const std::vector<int>& rooms, int apart);
    void claim(Pt p);
    std::vector<int> roomsOf(int region, bool deep);
    bool feature(int region, bool deep, Pt& out);
    void chest(Pt p, Loot loot, int extra = 0);
    void lantern(Pt p);
    static Site site(Pt p, int region);
    void placeFeatures();
    bool alcove(int region, int kind, Pt& out);
    void hideSecrets();

    // hazards.cpp
    void roughen();
    void flood();

    // proof.cpp
    void stair(Reach& reach, int target, const std::vector<uint8_t>& good, bool trapped, int attempt);
    void mendAll(Reach& reach, int start);
    void prune(Reach& reach, int start);
    bool prove();

    // creatures.cpp
    std::vector<int> exits(int room) const;
    void sealTrials();
    void populate();
    void placeVents();
};
