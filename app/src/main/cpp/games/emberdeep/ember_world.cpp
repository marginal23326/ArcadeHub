#include "games/emberdeep/ember_world.h"

#include <algorithm>
#include <cstdlib>

namespace {

constexpr int kW = World::kChunkW;
constexpr int kH = World::kChunkH;
constexpr int kFloor = 8;  // row of a chunk's floor

int column(int chunk) { return chunk % World::kCols; }
int row(int chunk) { return chunk / World::kCols; }
int originX(int chunk) { return column(chunk) * kW; }
int originY(int chunk) { return row(chunk) * kH; }
int chunkIndex(int c, int r) { return r * World::kCols + c; }

}  // namespace

int World::chunkAt(float x, float y) {
    const int c = std::max(0, std::min(static_cast<int>(x) / kW, kCols - 1));
    const int r = std::max(0, std::min(static_cast<int>(y) / kH, kRows - 1));
    return chunkIndex(c, r);
}

void World::fill(int x, int y, int w, int h, Tile tile) {
    for (int j = y; j < y + h; ++j) {
        for (int i = x; i < x + w; ++i) set(i, j, tile);
    }
}

void World::carveChunk(int chunk) { fill(originX(chunk) + 1, originY(chunk) + 1, kW - 2, 7, Tile::Air); }

// Joins two neighbouring chunks. `a` is the left or upper one.
void World::connect(int a, int b, bool open) {
    const int x = originX(a), y = originY(a);
    if (row(a) == row(b)) {
        links_[a] |= kRight;
        links_[b] |= kLeft;
        // A doorway at floor height, or the whole wall gone to make a wider cave.
        fill(x + kW - 1, y + (open ? 1 : 5), 2, open ? 7 : 3, Tile::Air);
        return;
    }
    links_[a] |= kDown;
    links_[b] |= kUp;
    ladders_.push_back(a);
    fill(x + 6, y + kFloor, 4, 3, Tile::Air);
    // The lid of the shaft. The steps below it come from shapeLadders.
    fill(x + 6, y + kFloor, 4, 1, Tile::Platform);
}

void World::buildArena(int index, int columnLeft, int topRow) {
    BossRoom& room = bosses_[index];
    room = BossRoom{};
    room.x = columnLeft * kW;
    room.y = topRow * kH;
    fill(room.x + 1, room.y + 1, kArenaW - 2, kArenaH - 3, Tile::Air);
    // Ledges to fight from. The first guardian is met before the hero can jump
    // twice, so hers sit three tiles up and there is none out of reach above.
    const int ledge = room.y + (index == 0 ? 15 : 14);
    fill(room.x + 4, ledge, 6, 1, Tile::Platform);
    fill(room.x + 22, ledge, 6, 1, Tile::Platform);
    if (index != 0) fill(room.x + 12, room.y + 10, 8, 1, Tile::Platform);
}

void World::addSpawns(int chunk, int region, Rng& rng) {
    const int x = originX(chunk), y = originY(chunk);
    const int count = 1 + (region > 0 ? 1 : 0) + rng.below(2) + (region == 2 ? rng.below(2) : 0);
    for (int i = 0; i < count; ++i) {
        // Weights per region: crawler, hopper, flyer, spitter, charger, wisp.
        static constexpr int kWeights[kRegions][6] = {
            {40, 20, 25, 15, 0, 0}, {20, 18, 25, 20, 17, 0}, {10, 18, 18, 18, 18, 18}};
        int total = 0;
        for (int w : kWeights[region]) total += w;
        int pick = rng.below(total);
        int foe = 0;
        while (pick >= kWeights[region][foe]) pick -= kWeights[region][foe++];

        const Foe kind = static_cast<Foe>(foe);
        const bool airborne = kind == Foe::Flyer || kind == Foe::Wisp;
        int sx = x + 3 + rng.below(10);
        int sy = airborne ? y + 2 + rng.below(3) : y + kFloor - 1;
        // Stand on whatever is there, never inside it or above spikes.
        bool clear = false;
        for (int tries = 0; tries < 8 && !clear; ++tries) {
            clear = at(sx, sy) == Tile::Air && (airborne || at(sx, sy + 1) == Tile::Rock);
            if (!clear) sx = x + 2 + rng.below(12);
        }
        if (!clear) continue;
        const bool elite = rng.chance(0.03f + 0.06f * region);
        spawns_[chunk].push_back({kind, static_cast<int16_t>(sx), static_cast<int16_t>(sy), elite});
    }
}

// Loose platforms, ceiling rock, low pillars and spike pits. None of them can
// block a path: everything is low enough to jump or one way.
void World::decorate(int chunk, Rng& rng) {
    const int x = originX(chunk), y = originY(chunk);
    const bool shaft = links_[chunk] & (kUp | kDown);
    const int region = regionOfRow(row(chunk));

    if (!shaft) {
        if (rng.chance(0.55f)) {
            const int w = 3 + rng.below(3);
            fill(x + 2 + rng.below(12 - w), y + 5, w, 1, Tile::Platform);
        }
        if (rng.chance(0.25f)) fill(x + 3 + rng.below(8), y + 3, 3, 1, Tile::Platform);
        if (rng.chance(0.30f + 0.12f * region)) {
            const int sx = x + (rng.chance(0.5f) ? 4 : 9) + rng.below(2);
            fill(sx, y + kFloor, 2 + rng.below(2), 1, Tile::Spikes);
        } else if (rng.chance(0.4f)) {
            const int height = 1 + rng.below(2);
            fill(x + (rng.chance(0.5f) ? 3 : 11), y + kFloor - height, 2, height, Tile::Rock);
        }
    }
    // Stalactites, clear of the shaft.
    for (int i = 0; i < 4; ++i) {
        const int cx = x + 1 + rng.below(14);
        const int local = cx - x;
        if (shaft && local >= 3 && local <= 11) continue;
        fill(cx, y + 1, 1, 1 + (rng.chance(0.3f) ? 1 : 0), Tile::Rock);
    }
}

World::Gate World::buildRegion(int region, int entryColumn, Rng& rng) {
    const int top = region * kRegionRows;
    const int arenaColumn = rng.chance(0.5f) ? 0 : kCols - 2;
    const int arenaRow = top + 2;
    const bool arenaLeft = arenaColumn == 0;
    const int doorColumn = arenaLeft ? 2 : kCols - 3;

    auto inArena = [&](int chunk) {
        return row(chunk) >= arenaRow && row(chunk) < arenaRow + 2 && column(chunk) >= arenaColumn &&
               column(chunk) < arenaColumn + 2;
    };

    // The way down lies in the bottom row, away from the boss door.
    int exitColumn = 0;
    do { exitColumn = rng.below(kCols); }
    while (inArena(chunkIndex(exitColumn, top + 3)) || exitColumn == doorColumn);
    const int gate = chunkIndex(exitColumn, top + 3);
    const int entry = chunkIndex(entryColumn, top);
    const int doorChunk = chunkIndex(doorColumn, top + 3);

    for (int r = top; r < top + kRegionRows; ++r) {
        for (int c = 0; c < kCols; ++c) {
            if (!inArena(chunkIndex(c, r))) carveChunk(chunkIndex(c, r));
        }
    }

    // Random spanning tree over every chunk but the arena and the gate room.
    int depth[kChunks];
    for (int& d : depth) d = -1;
    depth[entry] = 0;
    struct Edge { int from, to; };
    std::vector<Edge> frontier;
    auto neighbours = [&](int chunk, auto&& visit) {
        const int c = column(chunk), r = row(chunk);
        if (c > 0) visit(chunk - 1);
        if (c < kCols - 1) visit(chunk + 1);
        if (r > top) visit(chunk - kCols);
        if (r < top + kRegionRows - 1) visit(chunk + kCols);
    };
    auto usable = [&](int chunk) { return chunk != gate && !inArena(chunk); };
    auto grow = [&](int chunk) {
        neighbours(chunk, [&](int n) {
            if (usable(n) && depth[n] < 0) frontier.push_back({chunk, n});
        });
    };
    auto join = [&](int a, int b) {
        const bool horizontal = row(a) == row(b);
        const bool open = horizontal && rng.chance(0.45f);
        connect(std::min(a, b), std::max(a, b), open);
    };
    grow(entry);
    while (!frontier.empty()) {
        // Favour sideways steps, so the cave sprawls rather than drops.
        int pick = rng.below(static_cast<int>(frontier.size()));
        if (row(frontier[pick].from) != row(frontier[pick].to) && rng.chance(0.5f)) {
            pick = rng.below(static_cast<int>(frontier.size()));
        }
        const Edge edge = frontier[pick];
        frontier.erase(frontier.begin() + pick);
        if (depth[edge.to] >= 0) continue;
        depth[edge.to] = depth[edge.from] + 1;
        join(edge.from, edge.to);
        grow(edge.to);
    }
    // A few loops, so there is more than one way round.
    for (int r = top; r < top + kRegionRows; ++r) {
        for (int c = 0; c < kCols; ++c) {
            const int a = chunkIndex(c, r);
            if (!usable(a)) continue;
            if (c + 1 < kCols && usable(a + 1) && !(links_[a] & kRight) && rng.chance(0.22f)) join(a, a + 1);
            if (r + 1 < top + kRegionRows && usable(a + kCols) && !(links_[a] & kDown) && rng.chance(0.12f)) {
                join(a, a + kCols);
            }
        }
    }

    // The gate room hangs off one side of the cave.
    int side = rng.chance(0.5f) ? -1 : 1;
    if (exitColumn + side < 0 || exitColumn + side >= kCols || inArena(gate + side)) side = -side;
    connect(std::min(gate, gate + side), std::max(gate, gate + side), false);

    // Boss arena and its door.
    buildArena(region, arenaColumn, arenaRow);
    {
        BossRoom& room = bosses_[region];
        const int wallX = arenaLeft ? room.x + kArenaW - 1 : room.x;
        const int y = (top + 3) * kH + 5;
        room.side = arenaLeft ? 1 : -1;
        fill(arenaLeft ? wallX : wallX - 1, y, 2, 3, Tile::Air);
        for (int j = 0; j < 3; ++j) room.door.push_back((y + j) * kWidth + wallX);
        room.sealedX = arenaLeft ? wallX - 3 : wallX + 3;
        links_[doorChunk] |= arenaLeft ? kLeft : kRight;
    }

    bool used[kChunks] = {};
    used[entry] = used[gate] = used[doorChunk] = true;
    auto lantern = [&](int chunk, int local) {
        lanterns_.push_back({static_cast<int16_t>(originX(chunk) + local),
                             static_cast<int16_t>(originY(chunk) + kFloor - 1)});
    };
    lantern(entry, 3);
    lantern(doorChunk, 3);

    // Keeps the spot a feature stands on free of rock and spikes.
    auto footing = [&](int x, int y) {
        set(x, y, Tile::Air);
        set(x, y - 1, Tile::Air);
        set(x, y + 1, Tile::Rock);
    };
    auto chest = [&](int x, int y, Loot loot) {
        chests_.push_back({static_cast<int16_t>(x), static_cast<int16_t>(y), loot});
    };
    auto isLeaf = [&](int chunk) {
        const uint8_t l = links_[chunk];
        return l == kLeft || l == kRight || l == kUp || l == kDown;
    };

    // A shrine at the far end of the deepest branch still free.
    auto shrine = [&](Loot loot) {
        int best = -1, bestScore = -1;
        for (int c = 0; c < kChunks; ++c) {
            if (depth[c] < 0 || used[c]) continue;
            const int score = depth[c] * 2 + (isLeaf(c) ? 5 : 0);
            if (score > bestScore) { bestScore = score; best = c; }
        }
        used[best] = true;
        const int x = originX(best) + (links_[best] & kDown ? 12 : 8), y = originY(best) + kFloor - 1;
        footing(x, y);
        footing(x - 1, y);
        chest(x, y, loot);
    };
    // The region's movement ability goes deepest, then its power.
    if (region < 2) shrine(region == 0 ? Loot::Slam : Loot::Dash);
    shrine(region == 0 ? Loot::Ward : region == 1 ? Loot::Hush : Loot::Lance);

    // Rooms for secrets and treasure, in random order.
    std::vector<int> rooms;
    for (int c = top * kCols; c < (top + kRegionRows) * kCols; ++c) {
        if (depth[c] >= 0 && !used[c]) rooms.push_back(c);
    }
    for (int i = static_cast<int>(rooms.size()) - 1; i > 0; --i) {
        std::swap(rooms[i], rooms[rng.below(i + 1)]);
    }

    int wings = 2, claws = 1, slam = 2, vigor = 1, open = 4;
    for (int c : rooms) {
        const int x = originX(c), y = originY(c);
        const uint8_t l = links_[c];
        const bool shaft = l & (kUp | kDown);
        const Loot loot = vigor > 0 ? Loot::Vigor : Loot::Perk;
        if (slam > 0 && !shaft && !(l & kLeft)) {
            // An alcove behind a cracked wall.
            fill(x + 1, y + 6, 2, 2, Tile::Air);
            fill(x + 1, y + 5, 3, 1, Tile::Rock);
            fill(x + 3, y + 6, 1, 2, Tile::Cracked);
            fill(x + 1, y + kFloor, 5, 1, Tile::Rock);
            cracks_.push_back({{(y + 6) * kWidth + x + 3, (y + 7) * kWidth + x + 3}, Tile::Air});
            chest(x + 1, y + kFloor - 1, loot);
            --slam;
        } else if (wings > 0 && !(l & kUp)) {
            // A ledge five tiles up: out of reach of a single jump.
            fill(x + 1, y + 3, 4, 1, Tile::Platform);
            fill(x + 1, y + 1, 4, 2, Tile::Air);
            chest(x + 2, y + 2, loot);
            --wings;
        } else if (claws > 0 && row(c) > 0 && !(l & kUp) && !(l & kRight)) {
            // Seven tiles up, beyond even a double jump: climb the wall.
            fill(x + 11, y - 1, 4, 2, Tile::Air);
            fill(x + 11, y + 1, 4, 1, Tile::Platform);
            chest(x + 12, y, loot);
            --claws;
        } else if (open > 0 && (isLeaf(c) || rng.chance(0.3f))) {
            const int cx = x + (shaft ? 12 : 8);
            footing(cx, y + kFloor - 1);
            chest(cx, y + kFloor - 1, loot);
            --open;
        } else {
            decorate(c, rng);
            continue;
        }
        used[c] = true;
        if (loot == Loot::Vigor) --vigor;
    }

    for (int c = top * kCols; c < (top + kRegionRows) * kCols; ++c) {
        if (depth[c] < 0) continue;
        if (c == entry || c == doorChunk) continue;
        addSpawns(c, region, rng);
    }
    for (const Lantern& l : lanterns_) {
        if (regionOfTile(l.y) != region) continue;
        footing(l.x, l.y);
        footing(l.x - 1, l.y);
        footing(l.x + 1, l.y);
    }

    // Rest here before the last descent.
    if (region == kRegions - 1) lantern(gate, side < 0 ? 13 : 2);
    if (region == kRegions - 1) {
        const Lantern& l = lanterns_.back();
        footing(l.x, l.y);
    }
    return {gate, side};
}

// The shaft out of a region and what bars it. Built once the region below has
// been carved, or its ladder would be lost.
void World::buildGate(int region, Gate gate) {
    const int gx = originX(gate.chunk), gy = originY(gate.chunk);
    if (region < kRegions - 1) connect(gate.chunk, gate.chunk + kCols, false);
    links_[gate.chunk] |= kDown;

    std::vector<int> hole;
    for (int i = 6; i < 10; ++i) hole.push_back((gy + kFloor) * kWidth + gx + i);
    if (region == 0) {
        for (int index : hole) tiles_[index] = Tile::Cracked;
        cracks_.push_back({hole, Tile::Platform});
    } else if (region == 1) {
        // The veil stands between the doorway and the shaft.
        fill(gx + (gate.side < 0 ? 4 : 11), gy + 1, 1, 7, Tile::Veil);
    } else {
        for (int index : hole) tiles_[index] = Tile::Seal;
        seal_ = hole;
    }
}

void World::buildHeart(int exitColumn) {
    const int columnLeft = std::max(0, std::min(exitColumn, kCols - 2));
    const int top = kRegions * kRegionRows;
    buildArena(kRegions, columnLeft, top);
    BossRoom& room = bosses_[kRegions];
    room.side = 0;
    // The shaft from above, with a ladder that the fight seals off.
    const int x = exitColumn * kW + 6;
    fill(x, top * kH - 1, 4, 2, Tile::Air);
    links_[chunkIndex(exitColumn, top)] |= kUp;
    for (int i = 0; i < 4; ++i) room.door.push_back((top * kH) * kWidth + x + i);
    room.sealedX = 0;
}

// Three steps under each lid. The shaft is four tiles wide (columns 6 to 9) with
// rock ceiling either side, so every step sits under the opening, hanging out by
// one tile at most, and overlaps the next by at least two: a jump straight up
// from the overlap always lands.
void World::shapeLadders(uint32_t seed) {
    struct Step { int8_t column, width; };
    struct Shape { Step high; int8_t middleRow; Step middle, low; };
    static constexpr Shape kShapes[] = {
        {{6, 3}, 2, {7, 3}, {5, 4}},  // leaning left at the foot
        {{7, 3}, 2, {6, 3}, {7, 4}},  // and its mirror
        {{6, 4}, 3, {6, 3}, {7, 3}},  // tall middle step
        {{6, 4}, 3, {7, 3}, {6, 3}},
        {{7, 3}, 3, {6, 4}, {5, 5}},  // broad foot
        {{6, 3}, 2, {6, 4}, {7, 4}},
    };
    constexpr uint32_t kCount = sizeof(kShapes) / sizeof(kShapes[0]);
    uint32_t previous = kCount;
    for (const int a : ladders_) {
        uint32_t h = seed ^ (static_cast<uint32_t>(a + 1) * 2654435761u);
        h = (h ^ (h >> 15)) * 2246822519u;
        uint32_t pick = (h >> 16) % kCount;
        if (pick == previous) pick = (pick + 1) % kCount;  // never two alike in a row
        previous = pick;
        const Shape& s = kShapes[pick];
        const int x = originX(a), top = originY(a) + kH;
        fill(x + s.high.column, top, s.high.width, 1, Tile::Platform);
        fill(x + s.middle.column, top + s.middleRow, s.middle.width, 1, Tile::Platform);
        fill(x + s.low.column, top + 5, s.low.width, 1, Tile::Platform);
    }
}

void World::placeVents(uint32_t seed) {
    vents_.clear();
    const int home = chunkAt(startX_, startY_ - 0.5f);
    for (int chunk = 0; chunk < kRegions * kRegionRows * kCols; ++chunk) {
        if (!links_[chunk] || chunk == home) continue;
        const int region = regionOfRow(row(chunk));
        const bool overhead = region == 1;
        int best = -1;
        uint32_t lowest = ~0u;
        Vent pick{};
        for (int y = originY(chunk) + 1; y < originY(chunk) + kH; ++y) {
            for (int x = originX(chunk) + 1; x < originX(chunk) + kW - 1; ++x) {
                if (at(x, y) != Tile::Air) continue;
                if (overhead) {  // under a ceiling, with a floor three to six tiles down
                    if (at(x, y - 1) != Tile::Rock) continue;
                    int fall = 1;
                    while (fall < 8 && at(x, y + fall) == Tile::Air) ++fall;
                    if (fall < 3 || fall > 6 || at(x, y + fall) != Tile::Rock) continue;
                } else {  // on open floor, with room to jump over or away
                    bool open = at(x, y - 1) == Tile::Air && at(x, y - 2) == Tile::Air;
                    for (int i = -1; i <= 1; ++i) open &= at(x + i, y) == Tile::Air && at(x + i, y + 1) == Tile::Rock;
                    if (!open) continue;
                }
                bool clear = true;
                for (const Lantern& l : lanterns_) clear &= std::abs(l.x - x) > 5 || std::abs(l.y - y) > 3;
                for (const Chest& c : chests_) clear &= std::abs(c.x - x) > 3 || std::abs(c.y - y) > 3;
                for (int i = 0; i < kRegions; ++i) {
                    const BossRoom& b = bosses_[i];
                    clear &= x < b.x - 3 || x > b.x + kArenaW + 2 || y < b.y || y >= b.y + kArenaH;
                }
                if (!clear) continue;
                uint32_t h = seed ^ (static_cast<uint32_t>(y * kWidth + x) * 2654435761u);
                h = (h ^ (h >> 15)) * 2246822519u;
                h ^= h >> 13;
                if (h < lowest) {
                    lowest = h;
                    best = y * kWidth + x;
                    pick = {static_cast<int16_t>(x), static_cast<int16_t>(y),
                            region == 0 ? VentKind::Spore : overhead ? VentKind::Shard : VentKind::Geyser};
                }
            }
        }
        // Not every room, and fewer near the surface.
        if (best >= 0 && (lowest >> 4) % 10u < 4u + 2u * region) vents_.push_back(pick);
    }
}

void World::generate(uint32_t seed) {
    Rng rng(seed);
    tiles_.assign(static_cast<size_t>(kWidth) * kHeight, Tile::Rock);
    for (auto& s : spawns_) s.clear();
    chests_.clear();
    lanterns_.clear();
    cracks_.clear();
    seal_.clear();
    ladders_.clear();
    for (uint8_t& l : links_) l = 0;

    int column = 1 + rng.below(kCols - 2);
    Gate gates[kRegions];
    for (int region = 0; region < kRegions; ++region) {
        gates[region] = buildRegion(region, column, rng);
        column = gates[region].chunk % kCols;
    }
    buildHeart(column);
    for (int region = 0; region < kRegions; ++region) buildGate(region, gates[region]);

    // The run starts at the first lantern.
    startX_ = lanterns_.front().x + 0.5f;
    startY_ = lanterns_.front().y + 1.0f;
    shapeLadders(seed);
    placeVents(seed);
}
