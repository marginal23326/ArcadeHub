// Everything that only the Heart land looks like.
#include "games/emberdeep/scenery/common.h"

namespace ember::cave {
void heartBackWall(Renderer& r, const Cell& c, bool floor, bool ceil, uint32_t pick, float cx, float sway, bool flip,
    Color far, Color near) {
    if (pick < 4 && floor) {
        stand(r, Sprite::Tendril, {cx, c.top + T + 4.0f}, 56.0f, 120.0f, sway * 2.0f, flip, near, far);
    } else if (pick < 4 && ceil) {
        turn(r, Sprite::Tendril, {cx + sway, c.top + 50.0f}, 52.0f, 110.0f, kPi, far, near);
    }
}

void heartFloor(Renderer& r, const Cell& c, const Breeze& wind) {
    const Biome& b = biome(c.region);
    const float ground = c.top + T + 2.0f;
    const uint32_t h = c.h;
    const float x = c.left + 14.0f + unit(h, 4) * 32.0f;
    if (h % 3 == 0) {
        stand(r, Sprite::Tendril, {x, ground}, 26.0f, 30.0f + unit(h, 8) * 26.0f, wind.at(x, ground, 12.0f),
              h & 0x10000, b.leafTip, b.leafDark);
    } else if (h % 7 == 1) {
        const float beat = std::max(0.0f, std::sin(wind.time * 3.6f));
        r.light({x, ground - 22.0f}, 34.0f, 34.0f, b.bloomB.alpha(0.2f + 0.2f * beat));
        flower(r, {x, ground}, 22.0f, 17.0f + beat * 3.0f, wind.at(x, ground, 6.0f), b.bloomB, b.bloomA, b.leaf);
    } else if (h % 3 == 1) {
        stand(r, Sprite::Tuft, {x, ground}, 42.0f, 22.0f, wind.at(x, ground, 6.0f), false, b.leaf, b.leafDark);
    }
}

void heartCeiling(Renderer& r, const Breeze& wind, const Biome& b, uint32_t h, float x, float top) {
    if (h % 2 == 0) {
        const float tall = 34.0f + unit(h, 8) * 50.0f;
        turn(r, Sprite::Tendril, {x + wind.at(x, top + tall, 6.0f), top + tall * 0.46f}, 26.0f, tall, kPi,
             b.leafDark, b.leafTip);
    }
}

void heartWallGrowth(Renderer& r, float way, const Biome& b, uint32_t h, float face, float y) {
    if (h % 4 == 0) {
        turn(r, Sprite::Tendril, {face - way * 10.0f, y}, 20.0f, 50.0f, -way * 1.1f, b.leafTip, b.leafDark);
    }
}

void heartScenery(Renderer& r, float k, float time, const Biome& b, const Toward& toward, Vec2 mid) {
    grid(mid, 420.0f, 480.0f, 61, [&](Vec2 p, uint32_t h) {
        const float beat = std::max(0.0f, std::sin(time * 3.6f - p.x * 0.003f));
        const Color flesh = toward(b.leaf, 0.55f + 0.2f * beat), dim = toward(b.leafDark, 0.9f);
        if (h % 4 == 0) r.light(p, 150.0f, 150.0f, b.bloomB.alpha((0.06f + 0.08f * beat) * k));
        const bool down = h & 2;
        turn(r, Sprite::Tendril, {p.x, p.y}, 130.0f, 330.0f, (down ? kPi : 0.0f) + (unit(h, 20) - 0.5f) * 0.5f, flesh, dim);
        turn(r, Sprite::Cracks, {p.x + 100.0f, p.y + 60.0f}, 190.0f, 190.0f, unit(h, 5) * 6.0f, dim, dim);
    });
}

void heartWeather(Renderer& r, float k, float time, const Biome& b, const Drift& place) {
    for (int i = 0; i < 60; ++i) {  // cold ash
        const uint32_t h = hash(i, 97);
        Vec2 p = place(h, 0.55f, -10.0f, 34.0f + (i % 5) * 12.0f);
        p.x += std::sin(time * 0.9f + i) * 30.0f;
        const float size = 1.6f + unit(h, 24) * 2.6f;
        r.ellipse(p, size, size, (i % 6 == 0 ? b.bloomB : b.detail).alpha(0.5f * k));
    }
}

}  // namespace ember::cave
