#include "games/emberdeep/ember_world.h"

#include <cstdlib>

int World::chunkAt(float x, float y) {
    const int c = std::max(0, std::min(static_cast<int>(x) / kChunkW, kCols - 1));
    const int r = std::max(0, std::min(static_cast<int>(y) / kChunkH, kRows - 1));
    return r * kCols + c;
}

// Depth into the rock, for shading. Kept up to date so drawing only reads it.
void World::shade(int x0, int y0, int x1, int y1) {
    auto open = [&](int x, int y) {
        const Tile t = at(x, y);
        return t != Tile::Rock && t != Tile::Fake;
    };
    for (int y = std::max(0, y0); y <= std::min(kHeight - 1, y1); ++y) {
        for (int x = std::max(0, x0); x <= std::min(kWidth - 1, x1); ++x) {
            uint8_t d = 0;
            if (!open(x, y)) {
                d = 2;
                for (int dy = -2; dy <= 2 && d > 0; ++dy) {
                    for (int dx = -2; dx <= 2; ++dx) {
                        if (open(x + dx, y + dy)) {
                            d = std::min<uint8_t>(d, std::abs(dx) <= 1 && std::abs(dy) <= 1 ? 0 : 1);
                        }
                    }
                }
            }
            depth_[y * kWidth + x] = d;
        }
    }
}
