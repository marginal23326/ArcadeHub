// Cutting the ways between rooms: corridors, ladders, shafts and the Heart.
#include "games/emberdeep/worldgen/common.h"

// --- Cutting the ways ---------------------------------------------------------

void WorldBuilder::ladder(int x, int top) {
    struct Step { int8_t column, width; };
    struct Shape { Step high; int8_t middleRow; Step middle, low; };
    static constexpr Shape kShapes[] = {
        {{6, 3}, 2, {7, 3}, {5, 4}}, {{7, 3}, 2, {6, 3}, {7, 4}}, {{6, 4}, 3, {6, 3}, {7, 3}},
        {{6, 4}, 3, {7, 3}, {6, 3}}, {{7, 3}, 3, {6, 4}, {5, 5}}, {{6, 3}, 2, {6, 4}, {7, 4}},
    };
    const Shape& s = kShapes[rng.below(6)];
    fill(x + s.high.column, top, s.high.width, 1, Tile::Platform);
    fill(x + s.middle.column, top + s.middleRow, s.middle.width, 1, Tile::Platform);
    fill(x + s.low.column, top + 5, s.low.width, 1, Tile::Platform);
}

// A floor to walk on. Across open room it is only a ledge, so that it can
// never cut a tall cave into halves.
void WorldBuilder::bridge(int x, int y) {
    if (at(x, y) == Tile::Air) put(x, y, Tile::Platform);
}

// Level floor and headroom from `x` toward `dir` until the room is found.
void WorldBuilder::reachIn(int x, int fr, int dir) {
    for (int i = 0; i < 11; ++i, x += dir) {
        const bool open = i > 1 && at(x, fr - 1) == Tile::Air && at(x, fr - 2) == Tile::Air;
        if (open) break;
        fill(x, fr - 3, 1, 3, Tile::Air);
        bridge(x, fr);
        lock(x, fr - 3, 1, 4);
    }
}

void WorldBuilder::cut(const Join& j) {
    if (row(j.a) == row(j.b)) cutAcross(j);
    else cutDown(j);
}

void WorldBuilder::cutAcross(const Join& j) {
    // Doorways sit at different heights, so floors never line up across the mountain.
    // Beside a shaft they stay level with its landing, which would otherwise undercut them.
    bool level = j.door >= 0 || j.way == Way::Wall || j.a == altarCell || j.b == altarCell;
    level |= j.a == startCell || j.b == startCell;  // its flat ground is laid later
    for (const Join& k : joins) {
        if (row(k.a) != row(k.b)) level |= k.a == j.a || k.a == j.b || k.b == j.a || k.b == j.b;
    }
    const int bx = originX(j.b), fr = originY(j.a) + kFloor - (level ? 0 : rng.below(3));
    fill(bx - 4, fr - 3, 8, 3, Tile::Air);
    fill(bx - 4, fr, 8, 1, Tile::Rock);
    lock(bx - 4, fr - 3, 8, 4);
    reachIn(bx - 5, fr, -1);
    reachIn(bx + 4, fr, 1);
    // Some doorways within a land are broad, ragged mouths rather than tunnels.
    if (j.way == Way::Open && j.door < 0 && land[j.a] == land[j.b] && rng.chance(0.65f)) {
        const int tall = 4 + rng.below(4);
        for (int x = bx - 6; x < bx + 6; ++x) {
            const int high = tall - static_cast<int>(std::abs(x - bx + 0.5f) * 0.4f + 1.4f * noise(x * 0.4f, fr * 0.3f, salt + 3));
            // A mouth may not break up into another room: the floor between
            // them is all that keeps a locked land from the one above it.
            const int cell = x < bx ? j.a : j.b, over = cell - kCols;
            const bool floored = row(cell) > 0 && w.roomOf_[over] != w.roomOf_[cell] &&
                                 (w.roomOf_[over] >= 0 || isArena(over));
            const int roof = floored ? originY(cell) : 1;
            for (int y = std::max(roof, fr - std::max(3, std::min(high, 7))); y < fr; ++y) {
                put(x, y, Tile::Air);
                inside[node(x, y)] = 1;
            }
        }
    }
    doorways.push_back({bx, fr, j.way == Way::Wall});
    const int left = node(bx - 4, fr - 1), right = node(bx + 3, fr - 1);
    mustReach.push_back(left);
    mustReach.push_back(right);

    std::vector<int> column3;
    for (int k = 3; k >= 1; --k) column3.push_back(node(bx - 1, fr - k));
    if (j.door >= 0) {
        BossRoom& room = w.bosses_[j.door];
        room.side = doorSide[j.door];
        const int wallX = room.side < 0 ? room.x : room.x + World::kArenaW - 1;
        for (int k = 3; k >= 1; --k) room.door.push_back(node(wallX, fr - k));
        room.sealedX = room.side < 0 ? wallX + 3 : wallX - 3;
        fill(room.side < 0 ? wallX : wallX - 3, fr - 3, 4, 3, Tile::Air);
        return;
    }
    switch (j.way) {
        case Way::Veil:
            for (int index : column3) w.tiles_[index] = Tile::Veil;
            break;
        case Way::Plug: {
            Crack crack{{}, Tile::Air};
            for (int index : column3) {
                crack.tiles.push_back(index);
                crack.tiles.push_back(index + 1);
            }
            for (int index : crack.tiles) w.tiles_[index] = Tile::Cracked;
            w.cracks_.push_back(crack);
            break;
        }
        case Way::Wall:  // five tiles of stone: two jumps, or claws
            fill(bx - 4, fr - 8, 8, 5, Tile::Air);
            fill(bx - 1, fr - 5, 2, 5, Tile::Rock);
            forbid(bx - 5, fr - 9, 10, 10);
            abilityLinks.push_back({left, right});
            break;
        case Way::Lever: {
            // The lever waits on the side farther from home.
            pendingLevers.push_back({column3, left, right});
            for (int index : column3) w.tiles_[index] = Tile::Gate;
            break;
        }
        default: break;
    }
}

// One doorway's level approach can run far enough to dig up another's floor
// or wall it up, so every threshold is laid again once all are cut.
void WorldBuilder::relayDoorways() {
    for (const Doorway& d : doorways) {
        for (int x = d.bx - 4; x < d.bx + 4; ++x) {
            put(x, d.fr, Tile::Rock);
            if (d.wall && (x == d.bx - 1 || x == d.bx)) continue;
            for (int y = d.fr - 3; y < d.fr; ++y) {
                if (at(x, y) == Tile::Rock) put(x, y, Tile::Air);
            }
        }
    }
}

void WorldBuilder::cutDown(const Join& j) {
    const int ox = originX(j.a), fr = originY(j.a) + kFloor, top = originY(j.b);
    // A landing above and a floor below.
    fill(ox + 3, fr - 3, 10, 3, Tile::Air);
    fill(ox + 3, fr, 10, 1, Tile::Rock);
    fill(ox + 2, fr + 1, 12, top + 1 - fr, Tile::Rock);
    fill(ox + 4, top + 3, 8, 5, Tile::Air);
    fill(ox + 4, top + kFloor, 8, 1, Tile::Rock);
    fill(ox + 6, fr, 4, top + 4 - fr, Tile::Air);
    lock(ox + 2, fr - 3, 12, 4);
    lock(ox + 5, fr, 6, top + 3 - fr);
    lock(ox + 3, top + kFloor, 10, 2);  // no thorns at the foot of a climb
    lock(ox + 4, top + 5, 3, 3);        // and no tank walls built where it lands
    if (j.way == Way::Wall) forbid(ox + 2, fr + 1, 12, top + kFloor - fr - 1);
    const int high = node(ox + 4, fr - 1), low = node(ox + 5, top + 7);
    mustReach.push_back(high);
    mustReach.push_back(low);
    if (j.way == Way::Wall) abilityLinks.push_back({low, high});
}

// What gets the hero up a shaft.
void WorldBuilder::climb(const Join& j) {
    const int ox = originX(j.a), fr = originY(j.a) + kFloor, top = originY(j.b);
    fill(ox + 6, fr, 4, top + 4 - fr, Tile::Air);
    fill(ox + 6, fr, 4, 1, Tile::Platform);
    // Worn walls: a shaft is never a clean pipe.
    // The double jump gate keeps smooth walls, so no notch serves as a ledge.
    for (int y = fr + 1; j.way != Way::Wall && y < top + 3; ++y) {
        const int left = noise(y * 0.45f, ox * 0.7f, salt + 41) * 2.6f, right = noise(y * 0.45f, ox * 0.7f, salt + 43) * 2.6f;
        for (int k = 1; k <= std::max(0, left); ++k) put(ox + 6 - k, y, Tile::Air);
        for (int k = 1; k <= std::max(0, right); ++k) put(ox + 9 + k, y, Tile::Air);
    }
    Way way = j.way;
    // No puffball where another shaft drops away underneath.
    for (const Join& k : joins) {
        if (way == Way::Bounce && k.a == j.b && row(k.b) != row(k.a)) way = Way::Open;
    }
    switch (way) {
        case Way::Wall:  // rungs five apart
            fill(ox + 6, top + 3, 4, 1, Tile::Platform);
            break;
        case Way::Bounce:
            fill(ox + 6, top + 1, 4, 1, Tile::Platform);
            fill(ox + 7, top + kFloor, 2, 1, Tile::Bounce);
            break;
        case Way::Plug: {
            ladder(ox, top);
            Crack crack{{}, Tile::Platform};
            for (int i = 6; i < 10; ++i) crack.tiles.push_back(node(ox + i, fr));
            for (int index : crack.tiles) w.tiles_[index] = Tile::Cracked;
            w.cracks_.push_back(crack);
            break;
        }
        default: ladder(ox, top); break;
    }
}

void WorldBuilder::cutHeart() {
    const BossRoom& arena = w.bosses_[World::kFinalBoss];
    const int ox = originX(altarCell), fr = originY(altarCell) + kFloor;
    fill(ox + 2, fr - 4, 12, 4, Tile::Air);
    fill(ox + 2, fr, 12, 1, Tile::Rock);
    fill(ox + 6, fr, 4, arena.y + 1 - fr, Tile::Air);
    ladder(ox, arena.y);
    for (int i = 6; i < 10; ++i) {
        w.seal_.push_back(node(ox + i, fr));
        w.tiles_[w.seal_.back()] = Tile::Seal;
    }
    BossRoom& room = w.bosses_[World::kFinalBoss];
    for (int i = 0; i < 4; ++i) room.door.push_back(node(ox + 6 + i, arena.y));
    room.side = 0;
    lock(ox + 2, fr - 4, 12, 6);
    mustReach.push_back(node(ox + 4, fr - 1));
}
