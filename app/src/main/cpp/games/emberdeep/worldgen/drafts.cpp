// The columns of wind in the Heights.
#include "games/emberdeep/worldgen/common.h"

// Wind in the Heights. Laid once every way is cut, so that a column always
// runs unbroken from its fan to its top.
void WorldBuilder::placeDrafts() {
    for (const Room& room : w.rooms_) {
        if (room.region != kSky) continue;
        std::vector<Draft> spots;
        for (int cell : room.cells) {
            for (int y = originY(cell) + 1; y < std::min(originY(cell) + kH, kHeight - 2); ++y) {
                for (int x = originX(cell) + 3; x < originX(cell) + kW - 4; ++x) {
                    // Rock under the whole fan, and a good height of open air.
                    if (at(x, y + 1) != Tile::Rock || at(x + 1, y + 1) != Tile::Rock) continue;
                    int tall = 0;
                    while (tall < 16 && at(x, y - tall) == Tile::Air && at(x + 1, y - tall) == Tile::Air) ++tall;
                    if (tall >= 7) {
                        spots.push_back({static_cast<int16_t>(x), static_cast<int16_t>(y - tall + 1),
                                         static_cast<int16_t>(y)});
                    }
                }
            }
        }
        shuffle(spots);
        std::stable_sort(spots.begin(), spots.end(), [](const Draft& a, const Draft& b) {
            return std::min(a.floor - a.top, 11) > std::min(b.floor - b.top, 11);
        });
        const int most = room.cells.size() > 1 ? 2 : 1;
        int placed = 0;
        for (const Draft& d : spots) {
            if (placed >= most) break;
            bool near = false;
            for (const Draft& o : w.drafts_) near |= std::abs(o.x - d.x) < 12 && d.top <= o.floor && o.top <= d.floor;
            if (near) continue;
            fill(d.x, d.top, 2, d.floor - d.top, Tile::Updraft);
            forbid(d.x, d.top, 2, d.floor - d.top + 2);  // no ledge across it, no pit under it
            w.drafts_.push_back(d);
            ++placed;
        }
    }
}
