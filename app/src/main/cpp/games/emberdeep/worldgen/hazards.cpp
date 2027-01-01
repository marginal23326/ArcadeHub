// Pits of thorns and lava, and basins of water.
#include "games/emberdeep/worldgen/common.h"

// Thorns, lava and water, where there is room to get by.
void WorldBuilder::roughen() {
    for (const Room& room : w.rooms_) {
        if (&room - w.rooms_.data() == w.roomOf_[startCell]) continue;
        const int region = room.region;
        static constexpr int kPits[6] = {3, 4, 1, 6, 5, 6};
        int pits = 0;
        const int most = kPits[region] * static_cast<int>(room.cells.size()) / 2 + 1;
        for (int tries = 0; tries < 160 && pits < most; ++tries) {
            const int cell = room.cells[rng.below(static_cast<int>(room.cells.size()))];
            int x = originX(cell) + 1 + rng.below(kW - 4), y = originY(cell) + 2 + rng.below(kH - 3);
            if (at(x, y) != Tile::Air) continue;
            y += drop(x, y) - 1;
            const bool water = region == kCistern || (region == kFens && tries % 3 == 0);
            const int width = water ? 3 + rng.below(6) : 2 + rng.below(2);
            const int deep = water ? 2 : 1;
            // A firm bank either side; between them the floor may be uneven.
            bool fits = y + deep + 2 < kHeight && floorAt(x - 1, y) && floorAt(x + width, y);
            for (int i = -1; i <= width && fits; ++i) {
                const bool bank = i < 0 || i == width;
                fits = bank || at(x + i, y) == Tile::Air;
                for (int j = 1; j <= deep + 1 && fits; ++j) {
                    const int tx = x + i, ty = y + j, c = tx / kW, r = ty / kH;
                    const Tile t = at(tx, ty);
                    // Another room's rock will do, but never its open air.
                    const bool own = w.roomOf_[cellAt(c, r)] == w.roomOf_[cell];
                    fits = (t == Tile::Rock || (!bank && own && t == Tile::Air)) && !locked[node(tx, ty)] &&
                           !isArena(cellAt(c, r));
                }
            }
            if (!fits) continue;
            fill(x, y + 1, width, deep, water ? Tile::Water : Tile::Spikes);
            fill(x, y + deep + 1, width, 1, Tile::Rock);
            lock(x - 1, y + 1, width + 2, deep + 1);
            ++pits;
        }
    }
}

// Brim full basins on the floor: old stone tanks in the Halls, bog pools in the Fens.
void WorldBuilder::flood() {
    for (const Room& room : w.rooms_) {
        const int id = static_cast<int>(&room - w.rooms_.data());
        if ((room.region != kCistern && room.region != kFens) || id == w.roomOf_[startCell]) continue;
        const int cells = static_cast<int>(room.cells.size());
        const int most = room.region == kCistern ? cells : (cells + 1) / 2;
        int tanks = 0;
        for (int tries = 0; tries < 300 && tanks < most; ++tries) {
            const int cell = room.cells[rng.below(static_cast<int>(room.cells.size()))];
            const int width = 3 + rng.below(5);
            const int x = originX(cell) + 2 + rng.below(kW - 4), top = originY(cell) + 2 + rng.below(kH - 3);
            if (x + width + 2 >= kWidth || at(x, top) != Tile::Air) continue;
            const int y = top + drop(x, top) - 1;  // the floor the tank stands on
            auto free = [&](int tx, int ty) {
                return ty < kHeight - 2 && !locked[node(tx, ty)] && inside[node(tx, ty)];
            };
            bool fits = y > 6;
            for (int i = -1; i <= width && fits; ++i) {
                for (int j = -3; j <= 0 && fits; ++j) fits = at(x + i, y + j) == Tile::Air && (j < -1 || free(x + i, y + j));
                int under = 1;
                while (under < 4 && at(x + i, y + under) == Tile::Air) ++under;
                fits = fits && under < 4 && at(x + i, y + under) == Tile::Rock;  // never over a puffball
            }
            if (!fits) continue;
            for (int i = 0; i < width; ++i) {
                for (int ty = y - 1; at(x + i, ty) == Tile::Air; ++ty) put(x + i, ty, Tile::Water);
            }
            for (int i : {-1, width}) {
                for (int ty = y - 1; ty <= y || at(x + i, ty) == Tile::Air; ++ty) put(x + i, ty, Tile::Rock);
            }
            lock(x - 1, y - 2, width + 2, 4);
            ++tanks;
        }
    }
}
