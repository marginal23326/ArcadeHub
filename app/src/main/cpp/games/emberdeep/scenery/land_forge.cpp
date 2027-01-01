// Everything that only the Forge land looks like.
#include "games/emberdeep/scenery/common.h"

namespace ember::cave {
void forgeBackWall(Renderer& r, const Cell& c, const Breeze& wind, bool ceil, const Biome& b, uint32_t h,
    uint32_t pick, float cx, float sway, Color far, Color near) {
    if (pick < 2) {
        const float beat = 0.34f + 0.1f * std::sin(wind.time * 1.6f + (h & 31));
        turn(r, Sprite::Cracks, {cx, c.top + T * 0.5f}, 92.0f, 92.0f, unit(h, 16) * 6.0f,
             b.bloomB.alpha(beat), b.bloomB.alpha(beat), true);
    } else if (pick == 2 && ceil) {
        hang(r, Sprite::Chain, {cx, c.top}, 18.0f, 96.0f, 0.0f, sway, false, far, near);
    }
}

void forgeFloor(Renderer& r, const Cell& c, const Breeze& wind) {
    const Biome& b = biome(c.region);
    const float ground = c.top + T + 2.0f;
    const uint32_t h = c.h;
    const float x = c.left + 14.0f + unit(h, 4) * 32.0f;
    if (h % 4 == 0) {  // cinders
        stand(r, Sprite::Rock, {x, ground + 4.0f}, 30.0f + unit(h, 8) * 22.0f, 20.0f, 0.0f, h & 0x10000, b.leaf, b.rock);
        stand(r, Sprite::Rock, {x + 18.0f, ground + 3.0f}, 18.0f, 12.0f, 0.0f, true, b.lit, b.rock);
    } else if (h % 9 == 1) {  // a flame licking out of the floor
        const float beat = std::sin(wind.time * 9.0f + (h & 63));
        r.light({x, ground - 16.0f}, 58.0f, 48.0f, b.glow.alpha(0.28f + 0.05f * beat));
        stand(r, Sprite::Flame, {x, ground}, 20.0f, 30.0f + beat * 4.0f, wind.at(x, ground, 9.0f) + beat * 2.0f, false,
              b.bloomB, b.bloomA);
        stand(r, Sprite::Flame, {x + 11.0f, ground}, 12.0f, 18.0f - beat * 3.0f, -beat * 3.0f, true, b.bloomB, b.bloomA);
    } else if (h % 7 == 3) {  // a smouldering fissure
        r.light({x, ground}, 40.0f, 12.0f, b.glow.alpha(0.4f + 0.15f * std::sin(wind.time * 2.5f + (h & 15))));
        solid(r, {x - 18.0f, ground - 2.0f}, {x, ground - 4.0f}, {x + 18.0f, ground - 2.0f}, {x, ground + 1.0f},
              b.bloomA.alpha(0.85f));
    }
}

void forgeCeiling(Renderer& r, const Breeze& wind, const Biome& b, uint32_t h, float x, float top, int room) {
    if (h % 6 == 0) {
        const float tall = std::min(room, 1 + static_cast<int>((h >> 10) % 3)) * T * 0.9f;
        const float sway = wind.at(x, top + tall, 6.0f);
        for (float y = 0.0f; y < tall; y += 56.0f) {
            hang(r, Sprite::Chain, {x, top + y}, 16.0f, 58.0f, sway * y / tall, sway * (y + 56.0f) / tall, false,
                 b.leaf, b.lit);
        }
        r.ellipse({x + sway, top + tall + 6.0f}, 9.0f, 9.0f, b.leaf);
    } else if (h % 7 == 2) {  // slag
        const float t = wrap(wind.time * 0.4f + unit(h, 20), 1.0f);
        r.light({x, top + 4.0f}, 24.0f, 18.0f, b.glow.alpha(0.5f));
        stand(r, Sprite::Drop, {x, top + 14.0f + t * 4.0f}, 11.0f, 18.0f + t * 8.0f, 0.0f, false, b.bloomB, b.bloomA);
    } else if (h % 4 == 1) {
        turn(r, Sprite::Rock, {x, top + 8.0f}, 40.0f, 24.0f, kPi, b.rock, b.lit);
    }
}

void forgeWallGrowth(Renderer& r, const Breeze& wind, float way, const Biome& b, uint32_t h, float face, float y) {
    if (h % 4 == 0) {
        const float beat = 0.55f + 0.2f * std::sin(wind.time * 2.0f + (h & 31));
        turn(r, Sprite::Cracks, {face + way * 16.0f, y}, 46.0f, 46.0f, unit(h, 16) * 6.0f, b.bloomB.alpha(beat),
             b.bloomB.alpha(beat), true);
    }
}

void forgeHazard(Renderer& r, const Cell& c, float time, float foot) {
    const float bob = std::sin(time * 2.4f + c.x * 1.9f) * 2.5f;
    fadeDown(r, c.left, c.top + 30.0f, T, 30.0f, rgb(0xF0561C), rgb(0x8A1E10));
    stand(r, Sprite::Lava, {c.left + T * 0.5f, foot - 6.0f}, T + 1.0f, 36.0f + bob, 0.0f, false, rgb(0xFFD25A),
          rgb(0xE84A16));
    r.light({c.left + T * 0.5f, c.top + 24.0f}, 62.0f, 46.0f, rgb(0xFF6A1F).alpha(0.3f));
    const float t = wrap(time * 0.9f + unit(c.h, 8), 1.0f);
    r.ellipse({c.left + 10.0f + unit(c.h, 16) * 40.0f, c.top + 34.0f - t * 26.0f}, 5.0f * (1.0f - t),
              5.0f * (1.0f - t), rgb(0xFFE08A));
}

void forgeCord(Renderer& r, float x, float top, float bottom, bool fromRock, const Biome& b) {
    strip(r, Sprite::Chain, x, top, bottom, 15.0f, 56.0f, false, rgb(0xA98472), rgb(0x8A6456));
    if (fromRock) {
        r.rect({x - 10.0f, top - 3.0f, 20.0f, 7.0f}, b.edge);
        r.ellipse({x, top + 1.0f}, 2.5f, 2.5f, b.detail);
    }
    r.rect({x - 6.0f, bottom - 4.0f, 12.0f, 9.0f}, b.edge);
}

void forgeLandmark(Renderer& r, float time, const Biome& b, Vec2 foot, Color far, Color body, Color lit,
    const Slab& slab, const Above& at) {
    // the cold furnace
    turn(r, Sprite::Gear, at(-120.0f, 200.0f), 220.0f, 220.0f, time * 0.2f, lit, body);
    turn(r, Sprite::Gear, at(135.0f, 250.0f), 150.0f, 150.0f, -time * 0.3f, lit, body);
    slab(0.0f, 0.0f, 190.0f, 130.0f, 100.0f, far);
    slab(40.0f, 185.0f, 320.0f, 34.0f, 26.0f, far);
    const float beat = 0.75f + 0.2f * std::sin(time * 3.0f);
    r.light(at(0.0f, 70.0f), 150.0f, 100.0f, b.glow.alpha(0.3f * beat));
    r.ellipse(at(0.0f, 70.0f), 52.0f, 60.0f, mix(body, b.glow, 0.7f * beat));
    r.rect({foot.x - 52.0f, foot.y - 70.0f, 104.0f, 70.0f}, mix(body, b.glow, 0.6f * beat));
    for (int i = -2; i <= 2; ++i) r.rect({foot.x + i * 22.0f - 4.0f, foot.y - 134.0f, 8.0f, 134.0f}, body);
}

void forgeScenery(Renderer& r, float k, float time, const Biome& b, const Toward& toward, Vec2 mid) {
    grid(mid, 560.0f, 520.0f, 51, [&](Vec2 p, uint32_t h) {
        const Color iron = toward(b.leafDark, 1.0f), rust = toward(b.leaf, 0.6f);
        if (h % 3 == 0) {
            const float size = 210.0f + unit(h, 17) * 130.0f;
            const float way = (h & 4) ? 0.25f : -0.25f;
            turn(r, Sprite::Gear, p, size, size, time * way, rust, iron);
            turn(r, Sprite::Gear, {p.x + size * 0.56f, p.y + size * 0.32f}, size * 0.55f, size * 0.55f,
                 -time * way * 1.8f, rust, iron);
        } else if (h % 3 == 1) {  // a fall of molten rock
            const float w = 34.0f + unit(h, 17) * 30.0f;
            const Color hot = toward(rgb(0xFF6A1F), 0.75f);
            r.light({p.x, p.y + 380.0f}, 190.0f, 120.0f, rgb(0xFF5A1F).alpha(0.22f * k));
            fadeAcross(r, p.x - w, p.y, w, 380.0f, hot.alpha(0.0f), hot);
            fadeAcross(r, p.x, p.y, w, 380.0f, hot, hot.alpha(0.0f));
            for (int i = 0; i < 5; ++i) {
                const float y = p.y + wrap(time * 190.0f + i * 83.0f, 360.0f);
                stand(r, Sprite::Drop, {p.x + (i % 3 - 1) * w * 0.3f, y + 40.0f}, 12.0f, 44.0f, 0.0f, false,
                      toward(b.bloomA, 0.8f), toward(b.bloomA, 0.5f));
            }
            turn(r, Sprite::Rock, {p.x, p.y}, 170.0f, 70.0f, kPi, iron, rust);
            turn(r, Sprite::Rock, {p.x, p.y + 390.0f}, 210.0f, 80.0f, 0.0f, rust, iron);
        } else {
            const float sway = std::sin(time * 0.7f + p.x) * 6.0f;
            for (int c = 0; c < 2; ++c) {
                for (int i = 0; i < 3 + c; ++i) {
                    hang(r, Sprite::Chain, {p.x + c * 90.0f, p.y - 100.0f + i * 110.0f}, 30.0f, 112.0f, sway * i * 0.25f,
                         sway * (i + 1) * 0.25f, false, rust, iron);
                }
            }
        }
    });
}

void forgeWeather(Renderer& r, float k, float time, const Biome& b, const Drift& place) {
    for (int i = 0; i < 46; ++i) {  // sparks going up
        const uint32_t h = hash(i, 96);
        Vec2 p = place(h, 0.6f, 12.0f, -50.0f - (i % 7) * 18.0f);
        p.x += std::sin(time * 2.0f + i) * 18.0f;
        const float wink = 0.6f + 0.4f * std::sin(time * 9.0f + i);
        const float size = 2.0f + unit(h, 24) * 3.0f;
        r.light(p, size * 3.0f, size * 3.0f, b.bloomB.alpha(wink * k));
        r.ellipse(p, size * 0.6f, size * 0.6f, b.bloomA.alpha(wink * k));
    }
}

}  // namespace ember::cave
