// Everything that only the Fens land looks like.
#include "games/emberdeep/scenery/common.h"

namespace ember::cave {
namespace {

// A toadstool with a lit cap.
void shroom(Renderer& r, Vec2 foot, float tall, float size, Color cap, Color under, Color stem) {
    solid(r, {foot.x - size * 0.09f, foot.y - tall}, {foot.x + size * 0.09f, foot.y - tall},
          {foot.x + size * 0.15f, foot.y}, {foot.x - size * 0.15f, foot.y}, stem);
    stand(r, Sprite::Cap, {foot.x, foot.y - tall + size * 0.2f}, size, size * 0.7f, 0.0f, false, cap, under);
}

}  // namespace

void fensBackWall(Renderer& r, const Cell& c, bool floor, bool ceil, const Biome& b, uint32_t h, uint32_t pick,
    float cx, float sway, bool flip, Color far, Color near) {
    if (floor && pick < 3) {
        for (int i = 0; i < 2; ++i) {
            const float mx = cx + i * 46.0f - 20.0f, tall = 90.0f - i * 36.0f + unit(h, 16) * 30.0f;
            solid(r, {mx - 6.0f + sway, c.top + T - tall}, {mx + 6.0f + sway, c.top + T - tall}, {mx + 10.0f, c.top + T},
                  {mx - 10.0f, c.top + T}, far);
            stand(r, Sprite::Cap, {mx + sway, c.top + T - tall + 14.0f}, 96.0f - i * 34.0f, 52.0f - i * 16.0f, 0.0f, flip,
                  mix(b.sky, b.bloomB, 0.3f), far);
        }
    } else if (ceil && pick < 4) {
        hang(r, Sprite::Roots, {cx, c.top}, 90.0f, 90.0f, 0.0f, sway, flip, far, near);
    }
}

void fensFloor(Renderer& r, const Cell& c, const Breeze& wind, bool roomy) {
    const Biome& b = biome(c.region);
    const float ground = c.top + T + 2.0f;
    const uint32_t h = c.h;
    const float x = c.left + 14.0f + unit(h, 4) * 32.0f;
    const Color cap = (h & 0x40000) ? b.bloomB : b.glow;
    if (h % 5 == 0) {
        r.light({x, ground - 22.0f}, 54.0f, 44.0f, cap.alpha(0.2f + 0.06f * std::sin(wind.time * 2.0f + (h & 31))));
        shroom(r, {x, ground}, roomy ? 34.0f : 18.0f, 34.0f, cap, mix(cap, b.rock, 0.5f), rgb(0xD8CBE8));
        shroom(r, {x + 17.0f, ground}, 13.0f, 20.0f, cap, mix(cap, b.rock, 0.5f), rgb(0xD8CBE8));
    } else if (h % 3 == 0) {
        stand(r, Sprite::Reed, {x, ground}, 30.0f, 36.0f + unit(h, 12) * 26.0f, wind.at(x, ground, 14.0f), h & 512,
              b.leafTip, b.leafDark);
    }
    if (h % 7 < 4) {
        stand(r, Sprite::Tuft, {c.left + unit(h, 16) * T, ground}, 56.0f, 18.0f + unit(h, 20) * 12.0f,
              wind.at(x, ground, 8.0f), false, b.leaf, b.leafDark);
    }
}

void fensCeiling(Renderer& r, const Breeze& wind, const Biome& b, uint32_t h, float x, float top, int room) {
    if (h % 3 == 0) {  // glowing threads
        const float tall = 18.0f + unit(h, 8) * std::min(room, 3) * 34.0f;
        const float sway = wind.at(x, top + tall, 10.0f);
        solid(r, {x - 1.0f, top}, {x + 1.0f, top}, {x + sway + 1.0f, top + tall}, {x + sway - 1.0f, top + tall},
              b.leafTip.alpha(0.55f));
        r.light({x + sway, top + tall}, 16.0f, 16.0f, b.glow.alpha(0.45f));
        r.ellipse({x + sway, top + tall}, 3.5f, 4.5f, b.glow);
    } else if (h % 5 == 1) {
        turn(r, Sprite::Cap, {x, top + 9.0f}, 38.0f, 24.0f, kPi, b.bloomB, mix(b.bloomB, b.rock, 0.5f));
    }
}

void fensWallGrowth(Renderer& r, float way, const Biome& b, uint32_t h, float face, float y) {
    if (h % 4 == 0) {  // shelf fungus
        stand(r, Sprite::Cap, {face - way * 9.0f, y + 8.0f}, 34.0f, 18.0f, 0.0f, way > 0, b.bloomB, b.leaf);
    } else if (h % 7 == 1) {
        r.light({face - way * 5.0f, y}, 18.0f, 18.0f, b.glow.alpha(0.3f));
        r.ellipse({face - way * 3.0f, y}, 3.0f, 3.0f, b.glow);
    }
}

void fensLandmark(Renderer& r, float time, const Biome& b, Color far, Color body, const Slab& slab, const Above& at) {
    // the eldest mushroom
    r.light(at(0.0f, 250.0f), 230.0f, 140.0f, b.bloomB.alpha(0.16f + 0.04f * std::sin(time)));
    slab(0.0f, 0.0f, 250.0f, 46.0f, 20.0f, mix(far, rgb(0xD8CBE8), 0.2f));
    stand(r, Sprite::Cap, at(0.0f, 210.0f), 380.0f, 170.0f, 0.0f, false, mix(b.sky, b.bloomB, 0.55f), body);
    for (int i = 0; i < 7; ++i) {
        r.ellipse(at((i - 3) * 42.0f, 300.0f - std::abs(i - 3) * 15.0f + (i % 2) * 14.0f), 13.0f, 9.0f,
                  b.glow.alpha(0.55f));
    }
    for (int i = 0; i < 2; ++i) {
        const float x = i ? 120.0f : -105.0f;
        slab(x, 0.0f, 90.0f, 14.0f, 8.0f, far);
        stand(r, Sprite::Cap, at(x, 74.0f), 130.0f, 60.0f, 0.0f, i, mix(b.sky, b.glow, 0.35f), body);
    }
}

void fensScenery(Renderer& r, const Biome& b, const Toward& toward, Vec2 mid) {
    grid(mid, 470.0f, 520.0f, 71, [&](Vec2 p, uint32_t h) {
        if (h % 4 == 3) return;
        const float tall = 150.0f + unit(h, 17) * 190.0f, size = 140.0f + unit(h, 9) * 150.0f;
        const Color stem = toward(b.haze, 0.9f), cap = toward((h & 8) ? b.bloomB : b.glow, 0.3f);
        r.light({p.x, p.y - tall}, size * 0.7f, size * 0.45f, cap.alpha(0.22f));
        solid(r, {p.x - 8.0f, p.y - tall}, {p.x + 8.0f, p.y - tall}, {p.x + 18.0f, p.y + 130.0f},
              {p.x - 18.0f, p.y + 130.0f}, stem);
        stand(r, Sprite::Cap, {p.x, p.y - tall + size * 0.12f}, size, size * 0.5f, 0.0f, h & 1, cap, stem);
    });
}

void fensWeather(Renderer& r, float k, float time, const Biome& b, const Drift& place) {
    for (int i = 0; i < 44; ++i) {  // drifting spores
        const uint32_t h = hash(i, 98);
        Vec2 p = place(h, 0.6f, 9.0f, -16.0f - (i % 5) * 5.0f);
        p.x += std::sin(time * 0.6f + i) * 34.0f;
        const float size = 2.0f + unit(h, 24) * 3.0f, wink = 0.6f + 0.4f * std::sin(time * 1.8f + i);
        if (i % 4 == 0) r.light(p, size * 6.0f, size * 6.0f, b.glow.alpha(0.3f * wink * k));
        r.ellipse(p, size, size, (i % 3 ? b.glow : b.bloomB).alpha(0.7f * wink * k));
    }
}

}  // namespace ember::cave
