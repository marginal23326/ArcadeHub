// Everything that only the Crystal land looks like.
#include "games/emberdeep/scenery/common.h"

namespace ember::cave {
void crystalBackWall(Renderer& r, const Cell& c, bool floor, bool ceil, const Biome& b, uint32_t h, uint32_t pick,
    float cx, Color far) {
    if (pick < 3 && (floor || ceil)) {
        const float base = floor ? c.top + T + 6.0f : c.top - 6.0f;
        const float way = floor ? -1.0f : 1.0f;
        const Color tone = mix(b.sky, pick == 0 ? b.bloomB : b.leaf, 0.42f);
        r.light({cx, base + way * 34.0f}, 66.0f, 66.0f, tone.alpha(0.22f));
        for (int i = -1; i <= 1; ++i) {
            const float tall = (i == 0 ? 96.0f : 62.0f) + unit(h, i + 9) * 24.0f;
            turn(r, Sprite::Crystal, {cx + i * 20.0f, base + way * tall * 0.4f}, 30.0f, tall,
                 (floor ? 0.0f : kPi) + i * 0.38f, tone, far);
        }
    }
}

void crystalFloor(Renderer& r, const Cell& c, const Breeze& wind, bool roomy) {
    const Biome& b = biome(c.region);
    const float ground = c.top + T + 3.0f;
    const uint32_t h = c.h;
    const float x = c.left + 16.0f + unit(h, 4) * 28.0f;
    const Color tone = (h & 0x40000) ? b.bloomB : b.bloomA;
    if (h % 5 == 0) {
        r.light({x, ground - 22.0f}, 54.0f, 42.0f, tone.alpha(0.2f + 0.06f * std::sin(wind.time * 2.0f + (h & 31))));
        for (int i = -1; i <= 1; ++i) {
            const float tall = (i == 0 ? 48.0f : 26.0f) + unit(h, 9 + i) * (roomy ? 22.0f : 4.0f);
            turn(r, Sprite::Crystal, {x + i * 13.0f, ground - tall * 0.4f}, 20.0f, tall, i * 0.45f, tone,
                 mix(tone, b.rock, 0.7f));
        }
    } else if (h % 9 == 1) {  // pale fungus
        for (int i = 0; i < 2; ++i) {
            const float sx = x + i * 17.0f, tall = 20.0f - i * 8.0f;
            solid(r, {sx - 1.5f, ground - tall}, {sx + 1.5f, ground - tall}, {sx + 2.5f, ground}, {sx - 2.5f, ground},
                  b.leafTip);
            stand(r, Sprite::Cap, {sx, ground - tall + 4.0f}, 22.0f - i * 6.0f, 15.0f - i * 4.0f, 0.0f, i == 1,
                  b.bloomA, b.leaf);
        }
        r.light({x, ground - 18.0f}, 40.0f, 30.0f, b.bloomA.alpha(0.18f));
    } else if (h % 5 == 2) {  // a puddle, catching the light and the drips
        r.ellipse({x, ground - 3.0f}, 26.0f, 3.5f, b.leaf.alpha(0.75f));
        r.ellipse({x - 6.0f, ground - 4.0f}, 9.0f, 1.3f, b.leafTip.alpha(0.8f));
        const float t = wrap(wind.time * 0.8f + unit(h, 12), 1.0f);
        r.ellipse({x + 7.0f, ground - 3.0f}, 3.0f + t * 18.0f, 0.8f + t * 2.0f, b.leafTip.alpha(0.5f * (1.0f - t)));
    } else if (h % 3 == 0) {
        stand(r, Sprite::Tuft, {x, ground}, 40.0f, 20.0f, wind.at(x, ground, 5.0f), false, b.leafTip, b.leafDark);
    }
}

void crystalCeiling(Renderer& r, const World& world, const Cell& c, const Breeze& wind, const Biome& b, uint32_t h,
    float x, float top) {
    if (h % 3 == 0) {
        const float tall = 24.0f + unit(h, 8) * 30.0f;
        const Color tone = (h & 0x800) ? b.bloomA : b.leaf;
        turn(r, Sprite::Crystal, {x, top + tall * 0.42f}, 16.0f, tall, kPi, tone, mix(tone, b.rock, 0.6f));
        turn(r, Sprite::Crystal, {x + 13.0f, top + tall * 0.28f}, 12.0f, tall * 0.6f, kPi - 0.4f, tone,
             b.leafDark);
    }
    if (h % 4 == 1) {  // water seeping through, one drop at a time
        int fall = 1;
        while (fall < 8 && world.at(c.x, c.y + fall) == Tile::Air) ++fall;
        const float t = wrap(wind.time * (0.55f + unit(h, 12) * 0.3f) + unit(h, 20), 1.0f);
        const float ground = c.top + fall * T;
        if (t < 0.8f) {
            const float k = t / 0.8f;
            stand(r, Sprite::Drop, {x, c.top + 12.0f + (ground - c.top - 12.0f) * k * k}, 6.0f, 9.0f + k * 12.0f, 0.0f,
                  false, b.bloomA, b.bloomA);
        } else {
            const float k = (t - 0.8f) * 5.0f;
            r.ellipse({x, ground - 2.0f}, 3.0f + k * 15.0f, 1.0f + k * 2.0f, b.bloomA.alpha(0.7f * (1.0f - k)));
        }
    }
}

void crystalWallGrowth(Renderer& r, float way, const Biome& b, uint32_t h, float face, float y) {
    if (h % 5 == 0) {
        turn(r, Sprite::Crystal, {face - way * 12.0f, y}, 15.0f, 34.0f, -way * 1.25f, b.bloomA, b.leafDark);
    }
}

void crystalHazard(Renderer& r, const Cell& c, float foot) {
    r.light({c.left + T * 0.5f, foot - 16.0f}, 44.0f, 34.0f, rgb(0xFF6FA8).alpha(0.22f));
    for (int i = 0; i < 4; ++i) {
        const float tall = (i % 2 ? 40.0f : 30.0f) + unit(c.h, i * 6) * 7.0f;
        turn(r, Sprite::Crystal, {c.left + 8.0f + i * 15.0f, foot - tall * 0.45f}, 17.0f, tall,
             (i - 1.5f) * 0.16f, rgb(0xFFF0FA), rgb(0x9A5CC0));
    }
}

void crystalCord(Renderer& r, float x, float top, float bottom, bool fromRock, float time, const Biome& b,
    const Strand& line) {
    line(1.3f, b.leafTip.alpha(0.6f));
    for (float y = top + 22.0f; y < bottom - 8.0f; y += 34.0f) {
        const float wink = 0.5f + 0.5f * std::sin(time * 2.0f + y * 0.05f + x * 0.03f);
        r.light({x, y}, 9.0f, 9.0f, b.bloomA.alpha(0.3f + 0.4f * wink));
        r.ellipse({x, y}, 3.2f, 3.8f, b.leafTip);
    }
    if (fromRock) turn(r, Sprite::Crystal, {x, top + 7.0f}, 12.0f, 22.0f, kPi, b.bloomA, b.leaf);
    r.ellipse({x, bottom}, 5.0f, 4.0f, b.edge);
}

void crystalLandmark(Renderer& r, float time, const Biome& b, Color body, Color lit, const Above& at) {
    // the great geode
    r.light(at(0.0f, 130.0f), 240.0f, 180.0f, b.bloomB.alpha(0.2f + 0.05f * std::sin(time * 1.2f)));
    for (int i = -3; i <= 3; ++i) {
        const float tall = 320.0f - std::abs(i) * 55.0f;
        const float a = i * 0.34f;
        turn(r, Sprite::Crystal, at(std::sin(a) * tall * 0.45f, std::cos(a) * tall * 0.45f), 80.0f - std::abs(i) * 8.0f,
             tall, a, mix(b.sky, (i & 1) ? b.bloomB : b.bloomA, 0.45f), body);
    }
    turn(r, Sprite::Rock, at(0.0f, 14.0f), 340.0f, 80.0f, 0.0f, lit, body);
}

void crystalScenery(Renderer& r, float time, const Biome& b, const Toward& toward, Vec2 mid) {
    grid(mid, 430.0f, 500.0f, 41, [&](Vec2 p, uint32_t h) {
        if (h % 4 == 3) return;
        const Color tone = toward((h & 8) ? b.bloomB : b.bloomA, 0.24f), dim = toward(b.leafDark, 0.9f);
        const bool down = h % 4 == 2;
        r.light(p, 150.0f, 150.0f, tone.alpha(0.3f + 0.08f * std::sin(time * 1.3f + (h & 31))));
        for (int i = -2; i <= 2; ++i) {
            const float tall = 190.0f - std::abs(i) * 50.0f + unit(h, i + 8) * 50.0f;
            turn(r, Sprite::Crystal, {p.x + i * 34.0f, p.y + (down ? tall * 0.4f : -tall * 0.4f)}, 56.0f, tall,
                 (down ? kPi - i * 0.3f : i * 0.3f), tone, dim);
        }
        turn(r, Sprite::Rock, {p.x, p.y}, 230.0f, 70.0f, down ? kPi : 0.0f, dim, toward(b.haze, 0.8f));
    });
}

void crystalWeather(Renderer& r, float k, float time, const Biome& b, const Drift& place) {
    for (int i = 0; i < 70; ++i) {  // the rain that seeps this far down
        const uint32_t h = hash(i, 94);
        const float depth = i % 3 == 0 ? 0.9f : 0.5f;
        const Vec2 p = place(h, depth, -90.0f * depth, 1100.0f * depth);
        stand(r, Sprite::Drop, p, 4.0f, 30.0f + 34.0f * depth, 6.0f, false, b.bloomA.alpha(0.05f * k),
              b.bloomA.alpha(0.42f * depth * k));
    }
    for (int i = 0; i < 16; ++i) {  // glints
        const uint32_t h = hash(i, 95);
        const float wink = std::max(0.0f, std::sin(time * 1.6f + i * 2.3f));
        r.light(place(h, 0.45f, 0.0f, 0.0f), 4.0f + 9.0f * wink, 4.0f + 9.0f * wink, b.bloomA.alpha(wink * k));
    }
}

}  // namespace ember::cave
