// Lanterns, chests, sites and secrets.
#include "games/emberdeep/worldgen/common.h"

// --- Features -----------------------------------------------------------------

// A level spot to stand something on, clear of other features.
bool WorldBuilder::findSpot(int room, Pt& out, int apart, float glow) {
    const Room& rm = w.rooms_[room];
    int fitting = 0;
    for (int cell : rm.cells) {
        for (int y = originY(cell) + 2; y < std::min(originY(cell) + kH, kHeight - 2); ++y) {
            for (int x = originX(cell) + 1; x < originX(cell) + kW - 1; ++x) {
                if (!floorAt(x, y) || !floorAt(x - 1, y) || !floorAt(x + 1, y)) continue;
                bool free = true;
                for (const Pt& p : used) free &= std::abs(p.x - x) > apart || std::abs(p.y - y) > 3;
                free &= glow <= 0.0f || farFromLanterns(x, y, glow);
                if (free && rng.below(++fitting) == 0) out = {x, y};
            }
        }
    }
    return fitting > 0;
}

// A screen is wider than it is tall, so height counts for more.
bool WorldBuilder::farFromLanterns(int x, int y, float gap) const {
    for (const Lantern& l : w.lanterns_) {
        const float dx = static_cast<float>(l.x - x), dy = (l.y - y) * 1.5f;
        if (dx * dx + dy * dy < gap * gap) return false;
    }
    return true;
}

// A lantern in the first of `rooms` that has room for one well away from the
// rest. None at all is better than two side by side.
void WorldBuilder::lanternIn(const std::vector<int>& rooms, int apart) {
    Pt p{};
    for (float gap : {kLanternGap, kLanternGap * 0.75f}) {
        for (int room : rooms) {
            if (room == w.roomOf_[altarCell] || !findSpot(room, p, apart, gap)) continue;
            claim(p);
            lantern(p);
            return;
        }
    }
}

void WorldBuilder::claim(Pt p) {
    used.push_back(p);
    lock(p.x - 1, p.y - 2, 3, 4);
    mustReach.push_back(node(p.x, p.y));
}

// Rooms of a land, deepest first or in random order.
std::vector<int> WorldBuilder::roomsOf(int region, bool deep) {
    std::vector<int> out;
    for (size_t i = 0; i < w.rooms_.size(); ++i) {
        if (w.rooms_[i].region == region) out.push_back(static_cast<int>(i));
    }
    shuffle(out);
    if (deep) {
        std::stable_sort(out.begin(), out.end(), [&](int a, int b) { return roomDepth[a] > roomDepth[b]; });
    }
    return out;
}

bool WorldBuilder::feature(int region, bool deep, Pt& out) {
    for (int room : roomsOf(region, deep)) {
        if (room == w.roomOf_[altarCell]) continue;
        if (findSpot(room, out, 8)) {
            claim(out);
            return true;
        }
    }
    return false;
}

void WorldBuilder::chest(Pt p, Loot loot, int extra) {
    w.chests_.push_back({static_cast<int16_t>(p.x), static_cast<int16_t>(p.y), loot, static_cast<uint8_t>(extra)});
}

void WorldBuilder::lantern(Pt p) {
    if (w.lanterns_.size() < 32) w.lanterns_.push_back({static_cast<int16_t>(p.x), static_cast<int16_t>(p.y)});
}

Site WorldBuilder::site(Pt p, int region) {
    return {static_cast<int16_t>(p.x), static_cast<int16_t>(p.y), static_cast<uint8_t>(region)};
}

void WorldBuilder::placeFeatures() {
    Pt p{};
    // Home: the first lantern, flat ground under the start.
    {
        const int x = originX(startCell) + 8, y = originY(startCell) + kFloor - 1;
        fill(x - 4, y - 3, 9, 4, Tile::Air);
        for (int i = x - 4; i <= x + 4; ++i) {  // never over the lid of a shaft
            if (at(i, y + 1) == Tile::Air) put(i, y + 1, Tile::Rock);
        }
        claim({x, y});
        lantern({x, y});
        w.startX_ = x + 0.5f;
        w.startY_ = y + 1.0f;
    }
    // A lantern by every guardian's door.
    for (int i = 0; i < World::kBosses; ++i) {
        if (i != World::kFinalBoss) lanternIn({w.roomOf_[doorCell[i]]}, 3);
    }
    {  // and one at the altar, unless home's is near enough to serve
        const int x = originX(altarCell) + 3, y = originY(altarCell) + kFloor - 1;
        claim({x, y});
        if (farFromLanterns(x, y, kLanternGap * 0.75f)) lantern({x, y});
    }
    relics.clear();
    for (int i = 0; i < static_cast<int>(Relic::Count); ++i) relics.push_back(i);
    shuffle(relics);

    for (int region = 0; region < 6; ++region) {
        // The great bell of the land, in a middling room.
        if (feature(region, false, p)) w.waystones_.push_back(site(p, region));
        lanternIn(roomsOf(region, false), 8);
        if (feature(region, false, p)) w.mapmakers_.push_back(site(p, region));
    }
    // The two moves that open the world swap places from run to run.
    const bool swap = rng.chance(0.5f);
    if (feature(swap ? kFens : kMoss, true, p)) chest(p, Loot::Slam);
    if (feature(swap ? kMoss : kFens, true, p)) chest(p, Loot::Dash);
    std::vector<int> far{kSky, kCistern, kCrystal, kForge};
    shuffle(far);
    for (int i = 0; i < 3; ++i) {
        if (feature(far[i], true, p)) chest(p, static_cast<Loot>(static_cast<int>(Loot::Ward) + i));
    }
    std::vector<int> lands{kMoss, kFens, kSky, kCistern, kCrystal, kForge};
    shuffle(lands);
    for (int i = 0; i < 4; ++i) {
        if (feature(lands[i], true, p)) chest(p, Loot::Vigor);
    }
    for (int i = 0; i < 2; ++i) {
        // A trial wants a floor to fight on.
        const int region = lands[4 + i];
        for (int room : roomsOf(region, false)) {
            const Room& rm = w.rooms_[room];
            if (rm.cells.size() < 2 || room == w.roomOf_[startCell] || room == w.roomOf_[altarCell]) continue;
            if (!findSpot(room, p, 6)) continue;
            claim(p);
            Trial trial{static_cast<int16_t>(p.x), static_cast<int16_t>(p.y), static_cast<uint8_t>(region),
                        static_cast<uint8_t>(relics.back()), room, exits(room)};
            relics.pop_back();
            w.trials_.push_back(trial);
            break;
        }
    }
    for (int region = 0; region < 6; ++region) {
        for (int i = 0; i < 3; ++i) {
            if (feature(region, i == 0, p)) chest(p, Loot::Perk);
        }
    }
    // Great sights, behind everything, in the big rooms.
    for (size_t i = 0; i < w.rooms_.size(); ++i) {
        const Room& rm = w.rooms_[i];
        if (rm.cells.size() < 3) continue;
        int x = 0, y = 0, best = 0;
        for (int cell : rm.cells) {
            for (int k = 3; k < kW - 3; ++k) {
                const int cx = originX(cell) + k;
                int cy = originY(cell) + 2;
                if (at(cx, cy) != Tile::Air) continue;
                cy += drop(cx, cy) - 1;
                int tall = 0;
                while (tall < 14 && at(cx, cy - tall) != Tile::Rock) ++tall;
                const int score = tall * 8 + rng.below(8);
                if (at(cx, cy + 1) == Tile::Rock && tall >= 5 && score > best) {
                    best = score;
                    x = cx;
                    y = cy;
                }
            }
        }
        if (best) w.landmarks_.push_back(site({x, y}, rm.region));
    }
    // Levers, on whichever side lies farther from home.
    for (const Barred& b : pendingLevers) {
        const int x = b.left % kWidth, y = b.left / kWidth, bx = b.right % kWidth;
        const int ra = w.roomOf_[World::chunkAt(x, y)], rb = w.roomOf_[World::chunkAt(bx, y)];
        const bool onRight = ra >= 0 && rb >= 0 && roomDepth[rb] >= roomDepth[ra];
        w.levers_.push_back({static_cast<int16_t>(onRight ? bx - 1 : x + 1), static_cast<int16_t>(y), b.gate});
    }
}

// A pocket of rock beside a floor or high up a wall, with a way in.
bool WorldBuilder::alcove(int region, int kind, Pt& out) {
    std::vector<int> rooms = roomsOf(region, false);
    for (int room : rooms) {
        const Room& rm = w.rooms_[room];
        std::vector<int> cells = rm.cells;
        shuffle(cells);
        for (int cell : cells) {
            for (int tries = 0; tries < 40; ++tries) {
                const int dir = rng.chance(0.5f) ? 1 : -1;
                int x = originX(cell) + 2 + rng.below(kW - 4), y = originY(cell) + 2 + rng.below(kH - 3);
                if (at(x, y) != Tile::Air) continue;
                y += drop(x, y) - 1;
                if (at(x, y + 1) != Tile::Rock) continue;
                for (int k = 0; k < 20 && at(x + dir, y) == Tile::Air; ++k) x += dir;
                // Kinds 0 and 1 are at floor height; 2 is up the wall.
                const int rise = kind == 2 ? 5 + rng.below(2) : 0;
                const int ay = y - rise;
                if (kind == 2) {
                    if (!clear(x, ay - 1, x, y) || !clear(x - dir, ay - 1, x - dir, y)) continue;
                }
                bool solid = ay > 3;
                for (int k = 1; k <= 7 && solid; ++k) {
                    for (int j = -2; j <= 1; ++j) {
                        const int tx = x + dir * k, ty = ay + j;
                        solid &= tx > 1 && tx < kWidth - 2 && at(tx, ty) == Tile::Rock && !locked[ty * kWidth + tx];
                        const int c = tx / kW, r = ty / kH;
                        solid &= onGrid(c, r) && !isArena(cellAt(c, r)) &&
                                 (w.roomOf_[cellAt(c, r)] < 0 || w.roomOf_[cellAt(c, r)] == room);
                    }
                }
                if (!solid) continue;
                bool free = true;
                for (const Pt& p : used) free &= std::abs(p.x - x) > 7 || std::abs(p.y - ay) > 4;
                if (!free) continue;
                for (int k = 1; k <= 5; ++k) fill(x + dir * k, ay - 1, 1, 2, Tile::Air);
                std::vector<int> mouth;
                for (int k = 1; k <= 2; ++k) {
                    mouth.push_back(node(x + dir * k, ay - 1));
                    mouth.push_back(node(x + dir * k, ay));
                }
                if (kind == 0) {
                    for (int index : mouth) w.tiles_[index] = Tile::Fake;
                    w.secrets_.push_back(mouth);
                    const int a = x + dir * 3, b = x + dir * 5;
                    w.pockets_.push_back({static_cast<int16_t>(std::min(a, b)), static_cast<int16_t>(ay - 1),
                                          static_cast<int16_t>(std::max(a, b)), static_cast<int16_t>(ay)});
                } else if (kind == 1) {
                    for (int index : mouth) w.tiles_[index] = Tile::Cracked;
                    w.cracks_.push_back({mouth, Tile::Air});
                }
                for (int k = 0; k <= 7; ++k) lock(x + dir * k, ay - 2, 1, 4);
                out = {x + dir * 4, ay};
                used.push_back(out);
                return true;
            }
        }
    }
    return false;
}

void WorldBuilder::hideSecrets() {
    std::vector<int> lands{kMoss, kFens, kSky, kCistern, kCrystal, kForge};
    shuffle(lands);
    Pt p{};
    int hidden = 0, relicCount = 0, wicks = 0;
    for (int round = 0; round < 4 && (wicks < 10 || relicCount < 3); ++round) {
        for (int region : lands) {
            if (w.chests_.size() >= 56) break;
            if (!alcove(region, hidden % 3, p)) continue;
            if (relicCount < 3 && hidden % 2 == 0 && !relics.empty()) {
                chest(p, Loot::Relic, relics.back());
                relics.pop_back();
                ++relicCount;
            } else if (wicks < 10) {
                chest(p, Loot::Wick);
                ++wicks;
            } else {
                chest(p, Loot::Perk);
            }
            ++hidden;
        }
    }
    // Lost lights that found no hiding place sit out in the open.
    for (int i = 0; wicks < 10 && i < 24 && w.chests_.size() < 60; ++i) {
        if (feature(lands[i % 6], false, p)) {
            chest(p, Loot::Wick);
            ++wicks;
        }
    }
    w.wicks_ = wicks;
}
