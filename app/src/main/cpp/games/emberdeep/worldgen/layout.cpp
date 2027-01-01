// Where the lands lie, and which land each tile looks like.
#include "games/emberdeep/worldgen/common.h"

// --- Where the lands lie ------------------------------------------------

bool WorldBuilder::layout() {
    mirrored = rng.chance(0.5f);
    auto flip = [&](int c, int width) { return mirrored ? kCols - width - c : c; };
    const bool lowSwap = rng.chance(0.3f);  // halls and forge trade sides

    // Arenas first, at the far edge of each land.
    const struct { int boss, region, c, r, door; } arenas[4] = {
        {0, kMoss, 10 + rng.below(2), 4 + rng.below(2), -1},  // well clear of home
        {1, kCrystal, 14, 3 + rng.below(3), -1},
        {2, kForge, lowSwap ? 1 : 13, 11 + rng.below(2), lowSwap ? 1 : -1},
        {4, kSky, 6 + rng.below(3), 0, rng.chance(0.5f) ? -1 : 1},
    };
    for (const auto& a : arenas) {
        const int c = flip(a.c, 2), side = mirrored ? -a.door : a.door;
        arenaCell[a.boss] = cellAt(c, a.r);
        for (int j = 0; j < 2; ++j) {
            for (int i = 0; i < 2; ++i) land[cellAt(c + i, a.r + j)] = static_cast<int8_t>(a.region);
        }
        doorSide[a.boss] = side;
        doorCell[a.boss] = cellAt(side < 0 ? c - 1 : c + 2, a.r + 1);
    }
    // The Heart, under the place the hero wakes.
    const int heartC = flip(6 + rng.below(2), 2);
    arenaCell[World::kFinalBoss] = cellAt(heartC, 9);
    for (int j = 0; j < 2; ++j) {
        for (int i = 0; i < 2; ++i) land[cellAt(heartC + i, 9 + j)] = kHeart;
    }
    altarCell = cellAt(heartC, 8);
    startCell = cellAt(heartC + (mirrored ? 1 : 0), 6 + rng.below(2));
    land[altarCell] = land[startCell] = kMoss;
    for (int i = 0; i < World::kBosses; ++i) {
        if (i == World::kFinalBoss) continue;
        if (land[doorCell[i]] >= 0) return false;
        land[doorCell[i]] = static_cast<int8_t>(World::bossRegion(i));
    }

    // Every land grows out from its own middle, by its own habits.
    struct Seed { float c, r, wide, tall; int size; };
    const Seed seeds[6] = {
        {static_cast<float>(column(startCell)), 6.5f, 1.0f, 1.1f, 27},
        {static_cast<float>(flip(2, 1)), 5.5f + rng.below(2), 0.7f, 1.5f, 24},
        {static_cast<float>(flip(5 + rng.below(3), 1)), 2.5f, 1.0f, 1.0f, 24},
        {static_cast<float>(flip(lowSwap ? 11 : 4, 1)), 11.5f, 0.8f, 1.3f, 24},
        {static_cast<float>(flip(12, 1)), 6.0f, 1.5f, 0.7f, 26},
        {static_cast<float>(flip(lowSwap ? 3 : 11, 1)), 11.5f, 0.8f, 1.3f, 22},
    };
    for (int region = 0; region < 6; ++region) {
        const int middle = cellAt(static_cast<int>(seeds[region].c), static_cast<int>(seeds[region].r));
        // Join the middle to what the land already holds.
        if (land[middle] < 0) land[middle] = static_cast<int8_t>(region);
        const int goal = land[middle] == region ? middle : -1;
        for (int cell = 0; cell < kChunks; ++cell) {
            if (land[cell] == region && !isArena(cell) && goal >= 0 && !path(cell, goal, region, true)) return false;
        }
    }
    for (bool grew = true; grew;) {
        grew = false;
        int size[6] = {};
        for (int cell = 0; cell < kChunks; ++cell) {
            if (land[cell] >= 0 && land[cell] < 6) ++size[land[cell]];
        }
        int region = -1;
        float emptiest = 1.0f;
        std::vector<int> frontier[6];
        for (int cell = 0; cell < kChunks; ++cell) {
            if (land[cell] >= 0) continue;
            neighbours(cell, [&](int n) {
                if (land[n] >= 0 && land[n] < 6 && !isArena(n)) frontier[land[n]].push_back(cell);
            });
        }
        for (int i = 0; i < 6; ++i) {
            const float share = static_cast<float>(size[i]) / seeds[i].size;
            if (share < emptiest && !frontier[i].empty()) {
                emptiest = share;
                region = i;
            }
        }
        if (region < 0) break;
        const Seed& s = seeds[region];
        int best = -1;
        float bestScore = 1e9f;
        for (int cell : frontier[region]) {
            const float dx = (column(cell) - s.c) * s.wide, dy = (row(cell) - s.r) * s.tall;
            const float score = std::sqrt(dx * dx + dy * dy) + rng.unit() * 2.2f;
            if (score < bestScore) {
                bestScore = score;
                best = cell;
            }
        }
        land[best] = static_cast<int8_t>(region);
        grew = true;
    }

    // Lands that must touch get a tunnel of their own if they do not.
    static constexpr int kTouch[][2] = {{kMoss, kFens},   {kMoss, kCistern}, {kMoss, kCrystal}, {kMoss, kSky},
                                        {kFens, kSky},    {kFens, kCistern}, {kCrystal, kForge}, {kCistern, kForge}};
    for (const auto& pair : kTouch) {
        if (!pairs(pair[0], pair[1]).empty()) continue;
        std::vector<int> ends[2];
        for (int cell = 0; cell < kChunks; ++cell) {
            for (int k = 0; k < 2; ++k) {
                if (land[cell] == pair[k] && !isArena(cell)) ends[k].push_back(cell);
            }
        }
        bool made = false;
        for (int tries = 0; tries < 24 && !made; ++tries) {
            if (ends[0].empty() || ends[1].empty()) break;
            made = path(ends[1][rng.below(static_cast<int>(ends[1].size()))], 0, pair[0], false);
        }
        if (!made && (pair[0] == kMoss || pair[1] == kCrystal)) return false;
    }
    return true;
}

// Claims unclaimed cells from `from` until it arrives: at the cell `to` when
// `exact`, else beside any cell of `region`. They join the land of `from`.
bool WorldBuilder::path(int from, int to, int region, bool exact) {
    std::vector<int> came(kChunks, -1), queue{from};
    came[from] = from;
    const int8_t mine = land[from];
    for (size_t i = 0; i < queue.size(); ++i) {
        const int cell = queue[i];
        bool done = exact && cell == to;
        if (!exact) neighbours(cell, [&](int n) { done |= land[n] == region && !isArena(n); });
        if (done) {
            for (int c = cell; c != from; c = came[c]) {
                if (land[c] < 0) land[c] = mine;
            }
            return true;
        }
        neighbours(cell, [&](int n) {
            const bool passable = land[n] < 0 || (exact && land[n] == mine && !isArena(n));
            if (came[n] < 0 && passable) {
                came[n] = cell;
                queue.push_back(n);
            }
        });
    }
    return false;
}

// Neighbouring cells of two lands, `first` of the pair in land `a`.
std::vector<std::pair<int, int>> WorldBuilder::pairs(int a, int b) const {
    std::vector<std::pair<int, int>> out;
    for (int cell = 0; cell < kChunks; ++cell) {
        if (land[cell] != a || isArena(cell)) continue;
        neighbours(cell, [&](int n) {
            if (land[n] == b && !isArena(n)) out.push_back({cell, n});
        });
    }
    return out;
}

// Which land each tile looks like: its room's own, and a wandering border through the rock.
void WorldBuilder::paintRegions() {
    std::vector<int8_t> near(land, land + kChunks);
    std::vector<int> queue;
    for (int c = 0; c < kChunks; ++c) {
        if (near[c] >= 0) queue.push_back(c);
    }
    for (size_t i = 0; i < queue.size(); ++i) {
        neighbours(queue[i], [&](int n) {
            if (near[n] < 0) {
                near[n] = near[queue[i]];
                queue.push_back(n);
            }
        });
    }
    for (int y = 0; y < kHeight; ++y) {
        for (int x = 0; x < kWidth; ++x) {
            const int i = y * kWidth + x;
            int region;
            if (inside[i]) {
                region = land[World::chunkAt(x, y)];
            } else {
                const float wx = x + 6.0f * noise(x * 0.13f, y * 0.13f, salt + 91) + 2.0f * noise(x * 0.4f, y * 0.4f, salt + 5);
                const float wy = y + 4.0f * noise(x * 0.11f, y * 0.11f, salt + 37);
                region = near[World::chunkAt(std::max(0.0f, wx), std::max(0.0f, wy))];
            }
            w.region_[i] = static_cast<uint8_t>(std::max(0, region));
        }
    }
    for (int i = 0; i < World::kBosses; ++i) {
        const BossRoom& room = w.bosses_[i];
        for (int y = room.y; y < room.y + World::kArenaH; ++y) {
            for (int x = room.x; x < room.x + World::kArenaW; ++x) {
                w.region_[y * kWidth + x] = static_cast<uint8_t>(World::bossRegion(i));
            }
        }
    }
}
