// Growing the rooms and cutting them and the arenas out of the rock.
#include "games/emberdeep/worldgen/common.h"

// --- Rooms --------------------------------------------------------------

void WorldBuilder::makeRooms() {
    std::vector<int> order;
    for (int cell = 0; cell < kChunks; ++cell) {
        if (land[cell] >= 0 && !isArena(cell)) order.push_back(cell);
    }
    shuffle(order);
    for (int seed : order) {
        if (w.roomOf_[seed] >= 0) continue;
        const int region = land[seed];
        // Chance of growing sideways, and the most cells a room may take.
        static constexpr float kSideways[6] = {0.6f, 0.85f, 0.5f, 0.65f, 0.2f, 0.75f};
        static constexpr int kMost[6] = {4, 4, 6, 5, 3, 4};
        const int want = 1 + rng.below(kMost[region]);
        Room room;
        room.region = static_cast<uint8_t>(region);
        const int16_t id = static_cast<int16_t>(w.rooms_.size());
        room.cells.push_back(seed);
        w.roomOf_[seed] = id;
        for (int tries = 0; tries < 16 && static_cast<int>(room.cells.size()) < want; ++tries) {
            const int from = room.cells[rng.below(static_cast<int>(room.cells.size()))];
            const bool sideways = rng.chance(kSideways[region]);
            const int way = rng.chance(0.5f) ? 1 : -1;
            const int c = column(from) + (sideways ? way : 0), r = row(from) + (sideways ? 0 : way);
            if (!onGrid(c, r)) continue;
            const int next = cellAt(c, r);
            // The Heart's altar and the start keep a room to themselves.
            if (land[next] != region || w.roomOf_[next] >= 0 || isArena(next) || next == altarCell) continue;
            if (from == altarCell) continue;
            room.cells.push_back(next);
            w.roomOf_[next] = id;
        }
        room.x0 = kWidth;
        room.y0 = kHeight;
        for (int cell : room.cells) {
            room.x0 = std::min(room.x0, originX(cell));
            room.y0 = std::min(room.y0, originY(cell));
            room.x1 = std::max(room.x1, originX(cell) + kW);
            room.y1 = std::max(room.y1, originY(cell) + kH);
        }
        w.rooms_.push_back(room);
    }
}

// --- Cutting the rooms ------------------------------------------------------

void WorldBuilder::carveRoom(int index) {
    const Room& room = w.rooms_[index];
    auto has = [&](int c, int r) { return onGrid(c, r) && w.roomOf_[cellAt(c, r)] == index; };
    const int bx0 = room.x0 - 6, by0 = room.y0 - 3;
    const int width = room.x1 - room.x0 + 12, height = room.y1 - room.y0 + 6;
    std::vector<uint8_t> mask(width * height, 0);
    auto mark = [&](int x, int y) {
        if (x >= 2 && y >= 1 && x < kWidth - 2 && y < kHeight - 2) mask[(y - by0) * width + x - bx0] = 1;
    };
    auto empty = [&](int c, int r) {
        return onGrid(c, r) && w.roomOf_[cellAt(c, r)] < 0 && !isArena(cellAt(c, r));
    };
    // A bulge stops short of any room cut before this one. Two rooms may
    // bulge into the same solid cell, and would otherwise break through.
    auto bulge = [&](int x, int y) {
        for (int j = std::max(0, y - 2); j <= std::min(kHeight - 1, y + 2); ++j) {
            for (int i = std::max(0, x - 2); i <= std::min(kWidth - 1, x + 2); ++i) {
                if (inside[j * kWidth + i]) return;
            }
        }
        mark(x, y);
    };
    for (int cell : room.cells) {
        const int c = column(cell), r = row(cell);
        for (int j = 0; j < kH; ++j) {
            for (int i = 0; i < kW; ++i) {
                const int dx = i == 0 ? -1 : i == kW - 1 ? 1 : 0;
                const int dy = j == 0 ? -1 : j == kH - 1 ? 1 : 0;
                bool in = (!dx || has(c + dx, r)) && (!dy || has(c, r + dy)) && (!dx || !dy || has(c + dx, r + dy));
                const int x = originX(cell) + i, y = originY(cell) + j;
                if (in) mark(x, y);
            }
        }
        // Domes, hollows and alcoves pushed out into solid rock. The limits
        // keep two rooms from ever meeting that way.
        const int ox = originX(cell), oy = originY(cell);
        for (int i = 3; i <= 12; ++i) {
            const int up = static_cast<int>(3.9f * noise((ox + i) * 0.13f, oy * 0.3f, salt + 51));
            const int down = static_cast<int>(3.6f * noise((ox + i) * 0.17f, oy * 0.3f, salt + 63));
            if (empty(c, r - 1)) {
                for (int k = -1; k <= up; ++k) bulge(ox + i, oy - k);
            }
            if (empty(c, r + 1) && down > 0) {
                for (int k = -1; k < down; ++k) bulge(ox + i, oy + kH + k);
            }
        }
        for (int j = 4; j <= 7; ++j) {
            for (int side : {-1, 1}) {
                if (!empty(c + side, r)) continue;
                const int out = static_cast<int>(6.5f * noise((oy + j) * 0.21f, (ox + side) * 0.3f, salt + 75));
                for (int k = -1; k < out; ++k) bulge(side < 0 ? ox - k - 1 : ox + kW + k, oy + j);
            }
        }
    }
    // Hills underfoot and rock hanging overhead, levelled off near doorways.
    std::vector<int> floorUp(width, 0), roofDown(width, 0);
    for (int x = 0; x < width; ++x) {
        const int wx = bx0 + x;
        int flat = 99;
        for (const Join& j : joins) {
            for (int cell : {j.a, j.b}) {
                if (w.roomOf_[cell] != index) continue;
                const int door = row(j.a) == row(j.b) ? originX(j.b) : originX(j.a) + 8;
                flat = std::min(flat, 1 + std::max(0, std::abs(wx - door) - 3));
            }
        }
        static constexpr float kHill[6] = {4.6f, 4.0f, 3.0f, 1.2f, 4.4f, 2.4f};
        const float hill = noise(wx * 0.10f, room.y0 * 0.7f, salt + 13) + 0.3f * noise(wx * 0.31f, room.y0, salt + 17);
        floorUp[x] = std::min(flat, std::max(0, static_cast<int>(kHill[room.region] * hill + 0.5f)));
        const float roof = noise(wx * 0.14f, room.y1 * 0.7f, salt + 29);
        roofDown[x] = std::max(0, static_cast<int>(3.6f * roof));
    }
    // Distance from the edge of the room, so that noise bites the edges only.
    std::vector<int> dist(width * height, 99), queue;
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            if (!mask[y * width + x]) continue;
            bool edge = false;
            for (int dy = -1; dy <= 1; ++dy) {
                for (int dx = -1; dx <= 1; ++dx) {
                    const int i = x + dx, j = y + dy;
                    edge |= i < 0 || j < 0 || i >= width || j >= height || !mask[j * width + i];
                }
            }
            if (edge) {
                dist[y * width + x] = 1;
                queue.push_back(y * width + x);
            }
        }
    }
    for (size_t q = 0; q < queue.size(); ++q) {
        const int x = queue[q] % width, y = queue[q] / width;
        for (int dy = -1; dy <= 1; ++dy) {
            for (int dx = -1; dx <= 1; ++dx) {
                const int i = x + dx, j = y + dy;
                if (i < 0 || j < 0 || i >= width || j >= height || !mask[j * width + i]) continue;
                if (dist[j * width + i] > dist[queue[q]] + 1) {
                    dist[j * width + i] = dist[queue[q]] + 1;
                    queue.push_back(j * width + i);
                }
            }
        }
    }
    // Stretch across and down, and how deep the bite: each land its own rock.
    static constexpr float kShape[6][3] = {{0.20f, 0.24f, 2.3f}, {0.11f, 0.30f, 2.4f}, {0.17f, 0.19f, 3.0f},
                                           {0.10f, 0.10f, 0.5f}, {0.46f, 0.13f, 3.1f}, {0.14f, 0.28f, 1.5f}};
    const float* shape = kShape[room.region];
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            if (!mask[y * width + x]) continue;
            const int wx = bx0 + x, wy = by0 + y;
            inside[wy * kWidth + wx] = 1;
            bool hill = false, roof = false;
            for (int k = 1; k <= floorUp[x]; ++k) hill |= y + k >= height || !mask[(y + k) * width + x];
            for (int k = 1; k <= roofDown[x]; ++k) roof |= y - k < 0 || !mask[(y - k) * width + x];
            if (hill || roof) continue;
            const float n = 0.7f * noise(wx * shape[0], wy * shape[1], salt) +
                            0.3f * noise(wx * shape[0] * 3.1f, wy * shape[1] * 3.1f, salt + 7);
            if (dist[y * width + x] + shape[2] * n * 1.35f > 1.15f) put(wx, wy, Tile::Air);
        }
    }
    // No lone teeth or pinholes.
    for (int y = std::max(1, by0 + 1); y < std::min(kHeight - 1, by0 + height - 1); ++y) {
        for (int x = std::max(1, bx0 + 1); x < std::min(kWidth - 1, bx0 + width - 1); ++x) {
            if (!inside[y * kWidth + x]) continue;
            const int rock = (at(x - 1, y) == Tile::Rock) + (at(x + 1, y) == Tile::Rock) +
                             (at(x, y - 1) == Tile::Rock) + (at(x, y + 1) == Tile::Rock);
            if (at(x, y) == Tile::Rock && rock <= 1) put(x, y, Tile::Air);
            else if (at(x, y) == Tile::Air && rock >= 3) put(x, y, Tile::Rock);
        }
    }
}

void WorldBuilder::carveArena(int index) {
    BossRoom& room = w.bosses_[index];
    room.x = originX(arenaCell[index]);
    room.y = originY(arenaCell[index]);
    fill(room.x + 1, room.y + 1, World::kArenaW - 2, World::kArenaH - 3, Tile::Air);
    // Ledges to fight from. The Matron is met before the hero can jump
    // twice, so hers sit three tiles up and there is none out of reach above.
    const bool early = index == 0 || index == 4;
    const int ledge = room.y + (early ? 15 : 14);
    if (index != World::kFinalBoss) {
        fill(room.x + 4, ledge, 6, 1, Tile::Platform);
        fill(room.x + 22, ledge, 6, 1, Tile::Platform);
    } else {
        fill(room.x + 4, room.y + 14, 6, 1, Tile::Platform);
        fill(room.x + 22, room.y + 14, 6, 1, Tile::Platform);
    }
    if (index == 4) fill(room.x + 13, room.y + 12, 6, 1, Tile::Platform);
    else if (index != 0) fill(room.x + 12, room.y + 10, 8, 1, Tile::Platform);
    // A ragged roof, well out of the way.
    for (int x = room.x + 1; x < room.x + World::kArenaW - 1; ++x) {
        const int drop = static_cast<int>(2.2f * std::fabs(noise(x * 0.35f, 0.0f, salt + index)));
        if (index == World::kFinalBoss && x - room.x > 3 && x - room.x < 13) continue;
        fill(x, room.y + 1, 1, drop, Tile::Rock);
    }
    forbid(room.x, room.y, World::kArenaW, World::kArenaH);
}
