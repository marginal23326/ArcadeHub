// What lives here: spawns, vents and the trials that shut a room.
#include "games/emberdeep/worldgen/common.h"

// Every open tile where a room runs on into another, to shut it for a trial.
std::vector<int> WorldBuilder::exits(int room) const {
    std::vector<int> out;
    for (int cell : w.rooms_[room].cells) {
        const int ox = originX(cell), oy = originY(cell);
        neighbours(cell, [&](int n) {
            if (w.roomOf_[n] == room || (w.roomOf_[n] < 0 && !isArena(n))) return;
            const bool side = row(n) == row(cell);
            for (int k = 0; k < (side ? kH : kW); ++k) {
                const int x = side ? ox + (n > cell ? kW - 1 : 0) : ox + k;
                const int y = side ? oy + k : oy + (n > cell ? kH - 1 : 0);
                if (at(x, y) != Tile::Rock) out.push_back(node(x, y));
            }
        });
    }
    return out;
}

// A trial's doorway shuts to its full height, or one could slip over the top.
void WorldBuilder::sealTrials() {
    for (Trial& t : w.trials_) {
        const std::vector<int> low = t.doors;
        auto has = [&](int i) { return std::find(t.doors.begin(), t.doors.end(), i) != t.doors.end(); };
        for (int tile : low) {
            // Only upright doorways; a hatch is a row of tiles and has no top.
            if (std::find(low.begin(), low.end(), tile - kWidth) == low.end() &&
                std::find(low.begin(), low.end(), tile + kWidth) == low.end()) {
                continue;
            }
            for (int up = tile - kWidth, n = 0; n < 8 && up >= 0 && w.tiles_[up] != Tile::Rock; up -= kWidth, ++n) {
                if (!has(up)) t.doors.push_back(up);
            }
        }
    }
}

// --- What lives here -------------------------------------------------------

void WorldBuilder::populate() {
    // Crawler, hopper, flyer, spitter, charger, wisp, puffcap, leaper, diver, sentry.
    static constexpr int kWeights[6][static_cast<int>(Foe::Count)] = {
        {40, 20, 25, 15, 0, 0, 0, 0, 0, 0},    {12, 20, 14, 10, 0, 0, 44, 0, 0, 0},
        {0, 12, 20, 0, 10, 12, 0, 0, 46, 0},   {18, 10, 10, 16, 0, 12, 10, 24, 0, 0},
        {14, 8, 14, 8, 14, 6, 0, 0, 0, 36},    {10, 12, 14, 16, 22, 16, 0, 0, 0, 10}};
    for (size_t r = 0; r < w.rooms_.size(); ++r) {
        const Room& room = w.rooms_[r];
        if (static_cast<int>(r) == w.roomOf_[startCell] || static_cast<int>(r) == w.roomOf_[altarCell]) continue;
        const int region = room.region;
        const int tier = region == kMoss ? 0 : region == kForge ? 2 : 1;
        for (int cell : room.cells) {
            std::vector<int> floors, water, air;
            for (int y = originY(cell) + 1; y < std::min(originY(cell) + kH, kHeight - 2); ++y) {
                for (int x = originX(cell) + 1; x < originX(cell) + kW - 1; ++x) {
                    const int i = node(x, y);
                    bool near = false;
                    for (const Lantern& l : w.lanterns_) near |= std::abs(l.x - x) < 8 && std::abs(l.y - y) < 4;
                    for (const Site& b : w.waystones_) near |= std::abs(b.x - x) < 8 && std::abs(b.y - y) < 4;
                    for (const Site& m : w.mapmakers_) near |= std::abs(m.x - x) < 6 && std::abs(m.y - y) < 4;
                    for (const Trial& t : w.trials_) near |= std::abs(t.x - x) < 7 && std::abs(t.y - y) < 4;
                    for (const Chest& c : w.chests_) near |= std::abs(c.x - x) < 4 && std::abs(c.y - y) < 3;
                    if (near) continue;
                    if (at(x, y) == Tile::Water && at(x, y - 1) == Tile::Air) water.push_back(i);
                    if (!reached[i]) continue;
                    if (floorAt(x, y)) floors.push_back(i);
                    if (floorAt(x, y) && clear(x - 1, y - 4, x + 1, y - 2)) air.push_back(i - 3 * kWidth);
                }
            }
            const int count = 1 + (tier > 0) + rng.below(2) + (tier > 1 ? rng.below(2) : 0);
            for (int n = 0; n < count && !floors.empty(); ++n) {
                int total = 0;
                for (int weight : kWeights[region]) total += weight;
                int pick = rng.below(total), foe = 0;
                while (pick >= kWeights[region][foe]) pick -= kWeights[region][foe++];
                Foe kind = static_cast<Foe>(foe);
                const bool flies = kind == Foe::Flyer || kind == Foe::Wisp || kind == Foe::Diver;
                if (kind == Foe::Leaper && water.empty()) kind = Foe::Hopper;
                const std::vector<int>& from = kind == Foe::Leaper ? water : flies && !air.empty() ? air : floors;
                const int at_ = from[rng.below(static_cast<int>(from.size()))];
                const bool elite = rng.chance(0.03f + 0.05f * tier);
                w.spawns_[cell].push_back({kind, static_cast<int16_t>(at_ % kWidth),
                                           static_cast<int16_t>(at_ / kWidth), elite});
            }
        }
    }
}

void WorldBuilder::placeVents() {
    const int home = w.roomOf_[startCell];
    for (int cell = 0; cell < kChunks; ++cell) {
        const int room = w.roomOf_[cell];
        if (room < 0 || room == home) continue;
        const int region = w.rooms_[room].region;
        if (region == kSky) continue;  // the wind is enough
        const bool overhead = region == kCrystal || region == kCistern;
        int fitting = 0;
        Vent pick{};
        for (int y = originY(cell) + 1; y < std::min(originY(cell) + kH, kHeight - 2); ++y) {
            for (int x = originX(cell) + 1; x < originX(cell) + kW - 1; ++x) {
                if (at(x, y) != Tile::Air || !inside[node(x, y)]) continue;
                if (overhead) {  // under a ceiling, with a floor three to six tiles down
                    if (at(x, y - 1) != Tile::Rock) continue;
                    const int fall = drop(x, y);
                    if (fall < 3 || fall > 6 || at(x, y + fall) != Tile::Rock) continue;
                } else {  // on open floor, with room to jump over or away
                    bool open = at(x, y - 1) == Tile::Air && at(x, y - 2) == Tile::Air;
                    for (int i = -1; i <= 1; ++i) open &= at(x + i, y) == Tile::Air && at(x + i, y + 1) == Tile::Rock;
                    if (!open) continue;
                }
                bool free = true;
                for (const Pt& p : used) free &= std::abs(p.x - x) > 4 || std::abs(p.y - y) > 3;
                if (!free) continue;
                if (rng.below(++fitting) == 0) {
                    const VentKind kind = overhead ? VentKind::Shard
                                          : region == kForge ? VentKind::Geyser : VentKind::Spore;
                    pick = {static_cast<int16_t>(x), static_cast<int16_t>(y), kind};
                }
            }
        }
        if (fitting > 0 && rng.below(10) < (region == kMoss ? 3 : 6)) w.vents_.push_back(pick);
    }
}
