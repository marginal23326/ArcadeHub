// Grass and ferns drawn over the hero.
#include "games/emberdeep/scenery/common.h"

namespace ember {

using namespace cave;

// Short grass in front of the hero's feet. Too low to hide anything.
void drawUndergrowth(Renderer& r, const World& world, Vec2 camera, Vec2 hero, float time) {
    const int x0 = static_cast<int>(std::floor(camera.x)) - 1, y0 = static_cast<int>(std::floor(camera.y)) - 1;
    const Breeze wind{time, px(hero)};
    for (int y = y0; y <= y0 + static_cast<int>(H / T) + 2; ++y) {
        for (int x = x0; x <= x0 + static_cast<int>(W / T) + 2; ++x) {
            if (world.at(x, y) != Tile::Air || world.at(x, y + 1) != Tile::Rock) continue;
            if (world.at(x, y - 1) == Tile::Updraft) continue;  // a fan stands here
            const int region = world.region(x, y);
            if (region == kForge || region == kCistern) continue;
            const Biome& b = biome(region);
            const uint32_t h = hash(x, y, 71);
            if (h % (region == kMoss ? 2 : 5) != 0) continue;
            const float gx = x * T + unit(h, 8) * T, ground = (y + 1) * T + 5.0f;
            stand(r, Sprite::Tuft, {gx, ground}, 46.0f, 14.0f + unit(h, 16) * 9.0f, wind.at(gx, ground, 9.0f), h & 512,
                  mix(b.leaf, b.leafTip, unit(h, 24) * 0.6f), b.leafDark);
        }
    }
    // Water lies over whoever is in it.
    const Color deep = rgb(0x1C7A8C).alpha(0.42f), skin = rgb(0xB8F4FF);
    for (int y = y0; y <= y0 + static_cast<int>(H / T) + 2; ++y) {
        const int end = x0 + static_cast<int>(W / T) + 2;
        for (int x = x0; x <= end; ++x) {
            if (world.at(x, y) != Tile::Water) continue;
            const bool surface = world.at(x, y - 1) != Tile::Water;
            int last = x;
            while (last < end && world.at(last + 1, y) == Tile::Water &&
                   (world.at(last + 1, y - 1) != Tile::Water) == surface) {
                ++last;
            }
            const float top = y * T + (surface ? 9.0f : 0.0f);
            r.rect({x * T, top, (last + 1 - x) * T, (y + 1) * T - top}, deep);
            for (int i = x; surface && i <= last; ++i) {
                const float a = std::sin(time * 2.2f + i * 1.9f) * 2.5f, c = std::sin(time * 2.2f + (i + 1) * 1.9f) * 2.5f;
                solid(r, {i * T, top + a - 2.0f}, {(i + 1) * T, top + c - 2.0f}, {(i + 1) * T, top + c + 2.0f},
                      {i * T, top + a + 2.0f}, skin.alpha(0.6f));
            }
            x = last;
        }
    }
}

}  // namespace ember
