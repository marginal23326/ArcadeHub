// Everything that only the Sky land looks like.
#include "games/emberdeep/scenery/common.h"

namespace ember::cave {
void skyBackWall(Renderer& r, const Cell& c, bool floor, bool ceil, uint32_t pick, float cx, float sway,
    bool flip, Color far, Color near) {
    if (ceil && pick < 4) {  // only from rock overhead: beside a wall they would float
        hang(r, Sprite::Roots, {cx, c.top - 8.0f}, 110.0f, 130.0f, 0.0f, sway, flip, far, near);
    } else if (floor && pick < 7) {
        stand(r, Sprite::Fern, {cx, c.top + T + 4.0f}, 110.0f, 80.0f, sway * 2.0f, flip, near, far);
    }
}

void skyFloor(Renderer& r, const Cell& c, const Breeze& wind) {
    const Biome& b = biome(c.region);
    const float ground = c.top + T + 2.0f;
    const uint32_t h = c.h;
    const float x = c.left + 10.0f + unit(h, 4) * 40.0f;
    if (h % 10 < 8) {  // long grass, laid over by the wind
        stand(r, Sprite::Tuft, {x, ground}, 58.0f, 24.0f + unit(h, 20) * 18.0f, wind.at(x, ground, 14.0f) + 9.0f,
              h & 512, mix(b.leaf, b.leafTip, unit(h, 2)), b.leafDark);
    }
    if (h % 5 == 1) {
        const float tall = 18.0f + unit(h, 11) * 20.0f;
        flower(r, {x + 12.0f, ground}, tall, 14.0f, wind.at(x, ground, 9.0f) + 6.0f, (h & 64) ? b.bloomA : rgb(0xFFF6E8),
               b.bloomB, b.leaf);
    } else if (h % 11 == 3) {
        stand(r, Sprite::Rock, {x, ground + 4.0f}, 36.0f, 22.0f, 0.0f, h & 8, b.detail, b.rock);
    }
}

void skyCeiling(Renderer& r, const Breeze& wind, const Biome& b, uint32_t h, float x, float top, int room) {
    if (h % 2 == 0) {
        const float tall = 24.0f + unit(h, 8) * std::min(room, 3) * 24.0f;
        hang(r, Sprite::Roots, {x, top - 4.0f}, 52.0f, tall, 0.0f, wind.at(x, top + tall, 8.0f) + 4.0f, h & 4096,
             b.lit, b.detail);
    }
}

void skyWallGrowth(Renderer& r, const Cell& c, const Breeze& wind, float way, const Biome& b, uint32_t h, float face) {
    if (h % 3 == 0) {
        for (int i = 0; i < 3; ++i) {
            const float ly = c.top + 8.0f + i * 19.0f;
            turn(r, Sprite::Leaf, {face - way * 7.0f, ly}, 11.0f, 20.0f, -way * 1.3f + wind.at(face, ly, 1.2f),
                 b.leafTip, b.leaf);
        }
    }
}

void skyLandmark(Renderer& r, float time, const Biome& b, Vec2 foot, Color far, Color body, const Slab& slab,
    const Above& at) {
    // a wind wheel nobody tends
    slab(0.0f, 0.0f, 240.0f, 46.0f, 24.0f, far);
    slab(0.0f, 236.0f, 290.0f, 40.0f, 2.0f, body);
    const Vec2 hub = at(0.0f, 225.0f);
    for (int i = 0; i < 4; ++i) {
        const float a = time * 0.45f + i * kPi * 0.5f;
        const Vec2 d = fromAngle(a), n{-d.y, d.x};
        solid(r, hub + d * 20.0f, hub + d * 165.0f, hub + d * 165.0f + n * 34.0f, hub + d * 40.0f + n * 26.0f,
              mix(b.haze, b.detail, 0.2f).alpha(0.8f));
        r.line(hub, hub + d * 168.0f, 5.0f, body);
    }
    r.ellipse(hub, 14.0f, 14.0f, body);
    r.rect({foot.x - 10.0f, foot.y - 130.0f, 20.0f, 32.0f}, b.bloomA.alpha(0.55f));
}

void skyScenery(Renderer& r, Vec2 camera, float time, const Biome& b, const Toward& toward, Vec2 mid) {
    // A far range, then drifting cloud and broken islands.
    const float range = camera.x * T * 0.08f;
    for (int i = static_cast<int>(range / 420.0f) - 1; i * 420.0f - range < W + 420.0f; ++i) {
        const uint32_t h = hash(i, 72);
        const float x = i * 420.0f - range, peak = H - 260.0f - unit(h, 4) * 300.0f;
        const Vec2 hill[3] = {{x - 380.0f, H + 60.0f}, {x, peak}, {x + 380.0f, H + 60.0f}};
        r.polygon(hill, 3, toward(b.leafDark, 0.34f));
        const Vec2 snow[3] = {{x - 60.0f, peak + 90.0f}, {x, peak}, {x + 60.0f, peak + 90.0f}};
        r.polygon(snow, 3, toward(b.detail, 0.45f));
    }
    grid({camera.x * T * 0.2f + time * 12.0f, camera.y * T * 0.12f}, 620.0f, 380.0f, 73, [&](Vec2 p, uint32_t h) {
        const Color cloud = toward(rgb(0xFFFFFF), 0.28f + unit(h, 21) * 0.2f);
        r.ellipse(p, 130.0f, 30.0f, cloud);
        r.ellipse({p.x - 45.0f, p.y - 18.0f}, 62.0f, 34.0f, cloud);
        r.ellipse({p.x + 35.0f, p.y - 26.0f}, 70.0f, 42.0f, cloud);
    });
    grid(mid, 700.0f, 640.0f, 74, [&](Vec2 p, uint32_t h) {
        if (h % 3 != 0) return;
        turn(r, Sprite::Rock, {p.x, p.y + 40.0f}, 230.0f, 120.0f, kPi, toward(b.leafDark, 0.75f), toward(b.haze, 0.6f));
        stand(r, Sprite::Clump, p, 190.0f, 90.0f, std::sin(time + p.x) * 4.0f, h & 4, toward(b.leaf, 0.6f),
              toward(b.leafDark, 0.7f));
        hang(r, Sprite::Roots, {p.x, p.y + 80.0f}, 90.0f, 120.0f, 0.0f, std::sin(time * 0.8f + p.x) * 9.0f, false,
             toward(b.leafDark, 0.7f), toward(b.leafDark, 0.4f));
    });
}

void skyWeather(Renderer& r, float k, float time, const Drift& place) {
    for (int i = 0; i < 16; ++i) {  // the wind, made visible
        const uint32_t h = hash(i, 99);
        const Vec2 p = place(h, 0.7f, 330.0f + (i % 4) * 90.0f, 0.0f);
        const float len = 40.0f + unit(h, 20) * 70.0f, y = p.y + std::sin(time * 1.3f + i) * 14.0f;
        solid(r, {p.x, y}, {p.x + len, y - 3.0f}, {p.x + len, y - 1.0f}, {p.x, y + 2.0f}, rgb(0xFFFFFF).alpha(0.2f * k));
    }
    for (int i = 0; i < 14; ++i) {  // seed fluff
        const uint32_t h = hash(i, 100);
        Vec2 p = place(h, 0.85f, 90.0f, 14.0f);
        p.y += std::sin(time * 1.7f + i) * 30.0f;
        r.ellipse(p, 3.0f, 3.0f, rgb(0xFFFDF0).alpha(0.85f * k));
    }
}

}  // namespace ember::cave
