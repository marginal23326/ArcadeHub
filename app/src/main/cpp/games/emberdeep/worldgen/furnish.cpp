// What stands inside a room: the shapes that set each land's caves apart.
#include "games/emberdeep/worldgen/common.h"

bool WorldBuilder::clear(int x0, int y0, int x1, int y1) const {
    for (int y = y0; y <= y1; ++y) {
        for (int x = x0; x <= x1; ++x) {
            if (at(x, y) != Tile::Air) return false;
        }
    }
    return true;
}

int WorldBuilder::drop(int x, int y) const {  // air tiles from here down
    int n = 0;
    while (n < 24 && at(x, y + n) == Tile::Air) ++n;
    return n;
}

// What stands inside a room: the thing that makes one land's caves unlike another's.
void WorldBuilder::furnish(int index) {
    const Room& room = w.rooms_[index];
    const int cells = static_cast<int>(room.cells.size());
    auto spot = [&](int& x, int& y) {
        const int cell = room.cells[rng.below(cells)];
        x = originX(cell) + 2 + rng.below(kW - 4);
        y = originY(cell) + 1 + rng.below(kH - 2);
        return at(x, y) == Tile::Air;
    };
    // A ledge a few tiles over a floor, with air all round it.
    auto ledge = [&](int tries, int narrow, int wide, Tile tile) {
        for (int i = 0; i < tries; ++i) {
            int x, y;
            if (!spot(x, y)) continue;
            const int width = narrow + rng.below(wide - narrow + 1);
            if (!clear(x - 1, y - 2, x + width, y + 1) || drop(x + width / 2, y) > 7) continue;
            // Ledges stacked close over one another read as shelving.
            bool crowded = false;
            for (int j = std::max(1, y - 4); j <= std::min(kHeight - 2, y + 4); ++j) {
                for (int k = x - 2; k <= x + width + 1; ++k) crowded |= at(k, j) == Tile::Platform;
            }
            if (crowded) continue;
            fill(x, y, width, 1, tile);
            for (int k = 0; k < width; ++k) loose[node(x + k, y)] = 1;
        }
    };
    // A mass of rock hanging in the open.
    auto island = [&](int tries, float rx, float ry) {
        for (int i = 0; i < tries; ++i) {
            int x, y;
            if (!spot(x, y)) continue;
            const float a = rx * rng.range(0.7f, 1.2f), b = ry * rng.range(0.8f, 1.2f);
            const int ax = static_cast<int>(a + 0.9f), by = static_cast<int>(b + 0.5f);
            if (!clear(x - ax - 2, y - by - 2, x + ax + 2, y + by + 2)) continue;
            for (int j = -by; j <= by; ++j) {
                for (int k = -ax; k <= ax; ++k) {
                    if ((k * k) / (a * a) + (j * j) / (b * b + 0.3f) <= 1.0f) put(x + k, y + j, Tile::Rock);
                }
            }
        }
    };
    // Something rising from the floor, or (`way` -1) hanging from the roof.
    auto spur = [&](int tries, int way, int longest) {
        for (int i = 0; i < tries; ++i) {
            int x, y;
            if (!spot(x, y)) continue;
            while (at(x, y + way) == Tile::Air) y += way;
            const int tall = 1 + rng.below(longest);
            if (!clear(x - 1, way > 0 ? y - tall - 3 : y, x + 2, way > 0 ? y : y + tall + 3)) continue;
            for (int k = 0; k < tall; ++k) {
                put(x, y - way * k, Tile::Rock);
                if (k < tall / 2) put(x + 1, y - way * k, Tile::Rock);
            }
            for (int k = 1; at(x, y + way * k) == Tile::Air && k < 4; ++k) put(x, y + way * k, Tile::Rock);
        }
    };

    switch (room.region) {
        case kMoss:
            ledge(cells * 9, 3, 5, Tile::Platform);
            island(cells * 3, 2.2f, 0.8f);
            spur(cells * 3, 1, 2);
            spur(cells * 3, -1, 2);
            break;
        case kFens:
            ledge(cells * 7, 4, 6, Tile::Platform);  // the caps of great mushrooms
            spur(cells * 4, 1, 2);
            for (int i = 0, placed = 0; i < cells * 20 && placed < cells / 2 + 1; ++i) {
                int x, y;
                if (!spot(x, y)) continue;
                y += drop(x, y) - 1;
                if (!floorAt(x, y) || !floorAt(x + 1, y) || !clear(x - 1, y - 6, x + 2, y - 1)) continue;
                put(x, y + 1, Tile::Bounce);
                put(x + 1, y + 1, Tile::Bounce);
                lock(x - 1, y - 6, 4, 8);
                ++placed;
            }
            break;
        case kSky:
            island(cells * 14, 2.6f, 0.9f);
            ledge(cells * 4, 3, 4, Tile::Platform);
            break;
        case kCistern: {
            // Old pillars with a doorway through the foot of each, and footbridges.
            for (int i = 0; i < cells * 6; ++i) {
                int x, y;
                if (!spot(x, y)) continue;
                while (at(x, y - 1) == Tile::Air) --y;
                const int tall = drop(x, y) - 4;
                if (tall < 1 || tall > 9 || !clear(x - 3, y, x + 4, y + tall)) continue;
                fill(x, y, 2, tall, Tile::Rock);
                fill(x - 1, y, 4, 1, Tile::Rock);
            }
            ledge(cells * 8, 4, 7, Tile::Platform);
            break;
        }
        case kCrystal:
            spur(cells * 7, -1, 4);
            spur(cells * 6, 1, 3);
            ledge(cells * 12, 2, 3, Tile::Platform);
            island(cells * 2, 1.2f, 1.6f);
            break;
        case kForge:
            ledge(cells * 8, 4, 6, Tile::Platform);
            island(cells * 2, 2.0f, 0.6f);
            break;
        default: break;
    }
}
