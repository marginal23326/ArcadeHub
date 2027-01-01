// The chains, vines and threads that hold ledges up.
#include "games/emberdeep/scenery/common.h"

namespace ember::cave {
namespace {

void cord(Renderer& r, int region, float x, float top, float bottom, bool fromRock, uint32_t h, float time) {
    const Biome& b = biome(region);
    const Strand line{r, x, top, bottom};
    switch (region) {
        case kMoss: mossCord(r, x, top, bottom, fromRock, h, b, line); break;
        case kCrystal: crystalCord(r, x, top, bottom, fromRock, time, b, line); break;
        case kForge: forgeCord(r, x, top, bottom, fromRock, b); break;
        default: {
            const float beat = std::max(0.0f, std::sin(time * 3.6f - bottom * 0.004f));
            line(3.0f, b.leaf);
            line(1.0f, mix(b.leafTip, b.bloomB, beat));
            r.ellipse({x, top + 2.0f}, 7.0f, 4.0f, b.leaf);
            r.ellipse({x, bottom}, 6.0f, 5.0f, b.leaf);
            break;
        }
    }
}

}  // namespace

void strip(Renderer& r, Sprite s, float x, float top, float bottom, float w, float repeat, bool flip,
           Color a, Color b) {
    for (float y = top; y < bottom; y += repeat) {
        AtlasArt piece = sprite(s);
        const float tall = std::min(repeat, bottom - y);
        piece.h = static_cast<uint16_t>(piece.h * tall / repeat);
        const float l = flip ? w * 0.5f : -w * 0.5f;
        const Vec2 c[4] = {{x + l, y}, {x - l, y}, {x - l, y + tall}, {x + l, y + tall}};
        r.art(piece, c, a, b);
    }
}

void suspendLedges(Renderer& r, const World& world, int x0, int y0, int x1, int y1, float time) {
    constexpr int kLongest = 22;
    auto held = [&](int x, int y) {
        const Tile t = world.at(x, y);
        return t == Tile::Rock || t == Tile::Cracked || t == Tile::Fake;
    };
    // Ledges below the view can have cords reaching up into it.
    for (int y = y0; y <= y1 + kLongest; ++y) {
        for (int x = x0; x <= x1; ++x) {
            if (world.at(x, y) != Tile::Platform) continue;
            const bool first = world.at(x - 1, y) != Tile::Platform;
            const bool last = world.at(x + 1, y) != Tile::Platform;
            if (!first && !last) continue;
            int a = x, z = x;
            while (world.at(a - 1, y) == Tile::Platform) --a;
            while (world.at(z + 1, y) == Tile::Platform) ++z;
            const int region = world.region(x, y);
            if (region == kSky) continue;  // these drift, trailing their roots
            if (region == kFens) {  // the cap of a great mushroom, on its stalk
                if (!first) continue;
                const float mid = (a + z + 1) * 0.5f * T;
                int foot = y + 1;
                while (foot < y + 10 && world.at((a + z) / 2, foot) == Tile::Air) ++foot;
                const Biome& b = biome(region);
                if (!held((a + z) / 2, foot) || foot <= y + 1) continue;
                const Color pale = mix(b.rock, rgb(0xD8CBE8), 0.45f), dim = mix(b.rock, rgb(0xD8CBE8), 0.2f);
                solid(r, {mid - 11.0f, y * T + 8.0f}, {mid + 11.0f, y * T + 8.0f}, {mid + 22.0f, foot * T + 2.0f},
                      {mid - 22.0f, foot * T + 2.0f}, dim);
                solid(r, {mid - 5.0f, y * T + 8.0f}, {mid + 3.0f, y * T + 8.0f}, {mid + 6.0f, foot * T}, {mid - 10.0f, foot * T}, pale);
                continue;
            }
            if (held(a - 1, y) || held(z + 1, y)) continue;  // already held by a wall
            int k = y - 1;
            while (k > y - kLongest && world.at(x, k) == Tile::Air) --k;
            const Tile above = world.at(x, k);
            if (above == Tile::Air || above == Tile::Spikes) continue;
            const bool fromRock = above != Tile::Platform;
            const float top = fromRock ? (k + 1) * T - 1.0f : k * T + 13.0f;
            for (int end = 0; end < 2; ++end) {
                if (end == 0 ? !first : !last) continue;
                cord(r, region, end == 0 ? x * T + 7.0f : (x + 1) * T - 7.0f, top, y * T + 7.0f, fromRock,
                     hash(x, y, 83 + end), time);
            }
        }
    }
}

}  // namespace ember::cave
