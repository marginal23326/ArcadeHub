// Everything that only the Moss land looks like.
#include "games/emberdeep/scenery/common.h"

namespace ember::cave {
void mossBackWall(Renderer& r, const World& world, const Cell& c, bool floor, bool ceil, bool side, const Biome& b,
    uint32_t h, uint32_t pick, float cx, float sway, bool flip, Color far, Color near) {
    if (floor && pick < 3) {
        stand(r, Sprite::Fern, {cx, c.top + T + 4.0f}, 150.0f, 118.0f, sway, flip, near, far);
    } else if (floor && pick == 3) {
        stand(r, Sprite::Clump, {cx, c.top + T + 46.0f}, 132.0f, 118.0f, sway * 0.4f, flip, near, far);
    } else if (floor && pick == 4 && world.at(c.x, c.y - 1) == Tile::Air) {
        // A tall pale flower nodding in the dark.
        const Vec2 head{cx + sway, c.top - 34.0f};
        r.light(head, 62.0f, 62.0f, b.bloomB.alpha(0.16f));
        flower(r, {cx, c.top + T}, T + 34.0f, 44.0f, sway, mix(b.sky, b.bloomB, 0.6f),
               mix(b.sky, b.bloomA, 0.8f), near);
    } else if (ceil && pick < 3) {
        hang(r, Sprite::Clump, {cx, c.top - 40.0f}, 124.0f, 100.0f, 0.0f, sway * 0.5f, flip, far, near);
    } else if (side && pick > 11) {
        turn(r, Sprite::Clump, {cx, c.top + T * 0.5f}, 96.0f, 110.0f, unit(h, 16) * 6.0f, near, far);
    }
}

void mossFloor(Renderer& r, const Cell& c, const Breeze& wind, bool roomy) {
    const Biome& b = biome(c.region);
    const float ground = c.top + T + 2.0f;
    const uint32_t h = c.h;
    const float x = c.left + 10.0f + unit(h, 4) * 40.0f;
    const bool flip = h & 0x200000;
    const Color base = b.leafDark;
    if (h % 11 == 0 && roomy) {
        stand(r, Sprite::Reed, {x, ground}, 40.0f, 70.0f + unit(h, 12) * 34.0f, wind.at(x, ground, 16.0f), flip,
              mix(b.leaf, b.leafTip, 0.55f), base);
    } else if (h % 7 == 1) {
        stand(r, Sprite::Fern, {x, ground}, 82.0f, 58.0f, wind.at(x, ground, 8.0f), flip, b.leafTip, base);
    }
    if (h % 10 < 7) {
        const float gx = c.left + unit(h, 16) * T;
        const Color tip = mix(b.leaf, b.leafTip, unit(h, 2));
        stand(r, Sprite::Tuft, {gx, ground}, 60.0f, 26.0f + unit(h, 20) * 20.0f, wind.at(gx, ground, 11.0f), flip,
              tip, base);
    }
    if (h % 6 == 2) {  // a little patch of flowers
        static constexpr uint32_t kPetals[4] = {0xF3ECFF, 0xFF93C0, 0xFFD45E, 0xB9A2FF};
        const Color petal = rgb(kPetals[(h >> 7) & 3]);
        const int count = 2 + static_cast<int>((h >> 9) % 3);
        for (int i = 0; i < count; ++i) {
            const uint32_t k = hash(c.x, c.y, 40 + i);
            const float fx = c.left + 6.0f + i * 16.0f + unit(k, 3) * 10.0f;
            const float tall = 14.0f + unit(k, 11) * 28.0f;
            flower(r, {fx, ground}, tall, 13.0f + unit(k, 19) * 8.0f, wind.at(fx, ground, tall * 0.3f), petal,
                   (h >> 7) % 4 == 2 ? rgb(0xE06A3A) : rgb(0xFFD45E), b.leaf);
        }
    }
    if (h % 13 == 5) {  // glowing mushrooms
        const float mx = c.left + 30.0f;
        const float pulse = 0.8f + 0.2f * std::sin(wind.time * 2.0f + (h & 15));
        r.light({mx, ground - 20.0f}, 64.0f, 46.0f, b.glow.alpha(0.2f * pulse));
        for (int i = 0; i < 3; ++i) {
            const float sx = mx + (i - 1) * 17.0f;
            const float tall = i == 1 ? 28.0f : 14.0f + i * 2.0f;
            const float size = i == 1 ? 30.0f : 19.0f;
            solid(r, {sx - 2.5f, ground - tall}, {sx + 2.5f, ground - tall}, {sx + 3.5f, ground}, {sx - 3.5f, ground},
                  rgb(0xCBEBD8));
            stand(r, Sprite::Cap, {sx, ground - tall + size * 0.2f}, size, size * 0.7f, 0.0f, i == 2, b.glow,
                  mix(b.glow, b.leafDark, 0.35f));
        }
    }
}

void mossCeiling(Renderer& r, const Cell& c, const Breeze& wind, const Biome& b, uint32_t h, float x, float top,
    int room) {
    if (h % 2 == 0) {
        hang(r, Sprite::Clump, {c.left + T * 0.5f, c.top - 22.0f}, 76.0f, 48.0f, 0.0f, wind.at(x, top, 5.0f),
             h & 0x1000, b.leafDark, b.leaf);
    }
    if (h % 3 != 0 && h % 7 != 0) return;
    const int parts = std::min(room, 1 + static_cast<int>((h >> 10) % 4));
    float from = 0.0f, y = top;
    for (int i = 1; i <= parts; ++i) {
        const float to = wind.at(x, y + 52.0f, 5.0f * i) + std::sin(wind.time * 1.1f + x * 0.05f) * 2.0f * i;
        const float shade = static_cast<float>(i) / (parts + 1);
        hang(r, Sprite::Vine, {x, y}, 30.0f, 56.0f, from, to, (h >> i) & 1, mix(b.leaf, b.leafTip, shade * 0.7f),
             mix(b.leaf, b.leafTip, shade));
        from = to;
        y += 55.0f;
    }
    if (h % 5 == 0) {
        const Vec2 bud{x + from, y};
        r.light(bud, 30.0f, 30.0f, b.bloomB.alpha(0.25f));
        turn(r, Sprite::Bell, {bud.x, bud.y + 6.0f}, 17.0f, 20.0f, from * 0.03f, b.bloomB, b.bloomA);
    }
}

void mossWallGrowth(Renderer& r, const Cell& c, const Breeze& wind, float way, const Biome& b, uint32_t h,
    float face, float y) {
    if (h % 3 == 0) {
        for (int i = 0; i < 4; ++i) {
            const uint32_t k = hash(c.x, c.y, 60 + i);
            const float ly = c.top + i * 16.0f + unit(k, 3) * 8.0f;
            const float angle = -way * (0.7f + unit(k, 11)) + wind.at(face, ly, 0.6f);
            turn(r, Sprite::Leaf, {face - way * (2.0f + unit(k, 19) * 10.0f), ly}, 14.0f, 22.0f, angle,
                 mix(b.leaf, b.leafTip, unit(k, 7)), b.leaf);
        }
    } else if (h % 8 == 1) {
        flower(r, {face - way * 4.0f, y + 12.0f}, 12.0f, 14.0f, -way * 12.0f, b.bloomA, rgb(0xFFD45E), b.leaf);
    }
}

void mossCord(Renderer& r, float x, float top, float bottom, bool fromRock, uint32_t h, const Biome& b,
    const Strand& line) {
    line(2.5f, rgb(0x6A5230));
    strip(r, Sprite::Vine, x, top, bottom, 22.0f, 62.0f, false, b.leaf, b.leaf);
    strip(r, Sprite::Vine, x, top, bottom, 22.0f, 62.0f, true, b.leafTip, mix(b.leaf, b.leafTip, 0.4f));
    if (fromRock) {
        hang(r, Sprite::Clump, {x, top - 14.0f}, 38.0f, 32.0f, 0.0f, 0.0f, h & 1, b.leaf, b.leafDark);
    }
    r.ellipse({x, bottom}, 6.0f, 5.0f, rgb(0x6A5230));
}

void mossLandmark(Renderer& r, const Biome& b, Color far, Color body, Color lit, float sway, const Slab& slab,
    const Above& at) {
    // the old tree
    slab(0.0f, 0.0f, 270.0f, 54.0f, 26.0f, far);
    slab(-40.0f, 0.0f, 90.0f, 34.0f, 6.0f, far);
    slab(46.0f, 0.0f, 70.0f, 30.0f, 6.0f, far);
    for (int i = 0; i < 5; ++i) {
        const Vec2 p = at((i - 2) * 72.0f, 270.0f + (i % 2) * 50.0f - std::abs(i - 2) * 22.0f);
        turn(r, Sprite::Clump, {p.x + sway, p.y}, 170.0f, 130.0f, (i - 2) * 0.18f, lit, body);
    }
    for (int i = -1; i <= 1; ++i) {
        hang(r, Sprite::Vine, at(i * 105.0f, 250.0f), 30.0f, 110.0f, 0.0f, sway * 2.0f, i > 0, lit, body);
    }
    r.light(at(0.0f, 130.0f), 60.0f, 70.0f, b.glow.alpha(0.18f));
    r.ellipse(at(0.0f, 126.0f), 14.0f, 26.0f, mix(b.sky, b.glow, 0.4f));
}

void mossScenery(Renderer& r, Vec2 camera, float time, const Biome& b, const Toward& toward, Vec2 mid) {
    grid({camera.x * T * 0.22f, camera.y * T * 0.18f}, 760.0f, 820.0f, 31, [&](Vec2 p, uint32_t h) {
        turn(r, Sprite::Clump, p, 360.0f, 170.0f + unit(h, 19) * 90.0f, (unit(h, 7) - 0.5f) * 0.5f,
             toward(b.haze, 0.7f), toward(b.leafDark, 0.5f));
    });
    grid(mid, 430.0f, 540.0f, 32, [&](Vec2 p, uint32_t h) {
        const Color dim = toward(b.leafDark, 0.95f), lit = toward(b.leaf, 0.55f);
        const float sway = std::sin(time * 0.9f + p.x * 0.01f) * 9.0f;
        switch (h % 4) {
            case 0:  // curtains of vine
                for (int v = 0; v < 3; ++v) {
                    float from = 0.0f;
                    const int parts = 2 + static_cast<int>((h >> (v * 4)) % 3);
                    for (int i = 0; i < parts; ++i) {
                        const float to = sway * (i + 1) / parts;
                        hang(r, Sprite::Vine, {p.x + v * 46.0f, p.y + i * 119.0f}, 46.0f, 121.0f, from, to, v & 1,
                             dim, lit);
                        from = to;
                    }
                }
                break;
            case 1:  // an overgrown ledge
                stand(r, Sprite::Fern, {p.x - 40.0f, p.y + 20.0f}, 190.0f, 150.0f, sway, true, lit, dim);
                stand(r, Sprite::Fern, {p.x + 90.0f, p.y + 20.0f}, 170.0f, 120.0f, sway, false, lit, dim);
                stand(r, Sprite::Rock, {p.x + 20.0f, p.y + 76.0f}, 300.0f, 80.0f, 0.0f, h & 16, dim,
                      toward(b.haze, 0.8f));
                for (int i = 0; i < 2; ++i) {
                    hang(r, Sprite::Roots, {p.x - 30.0f + i * 90.0f, p.y + 62.0f}, 70.0f, 110.0f, 0.0f, sway, i, dim,
                         dim);
                }
                break;
            case 2: {  // great blossoms
                for (int i = 0; i < 2; ++i) {
                    flower(r, {p.x - i * 70.0f, p.y + 230.0f}, 230.0f - i * 90.0f, 92.0f - i * 34.0f,
                           sway * (2.0f - i), toward(b.bloomB, 0.34f), toward(b.bloomA, 0.55f), dim);
                }
                stand(r, Sprite::Clump, {p.x, p.y + 290.0f}, 200.0f, 130.0f, 0.0f, false, lit, dim);
                break;
            }
            default: break;
        }
    });
}

void mossWeather(Renderer& r, float k, float time, const Biome& b, const Drift& place) {
    for (int i = 0; i < 34; ++i) {  // pollen
        const uint32_t h = hash(i, 91);
        Vec2 p = place(h, 0.5f, 14.0f, -9.0f - (i % 5) * 3.0f);
        p.x += std::sin(time * 0.8f + i) * 24.0f;
        const float size = 2.0f + unit(h, 24) * 2.2f;
        r.ellipse(p, size, size, b.leafTip.alpha(0.45f * k));
    }
    for (int i = 0; i < 9; ++i) {  // fireflies
        const uint32_t h = hash(i, 92);
        Vec2 p = place(h, 0.75f, 0.0f, 0.0f);
        p.x += std::sin(time * 0.7f + i * 2.1f) * 70.0f;
        p.y += std::sin(time * 1.1f + i) * 40.0f;
        const float wink = saturate(0.6f + std::sin(time * 2.3f + i * 1.7f));
        r.light(p, 22.0f, 22.0f, rgb(0xD6FF7A).alpha(0.55f * wink * k));
        r.ellipse(p, 3.0f, 3.0f, rgb(0xF4FFC8).alpha(wink * k));
    }
    for (int i = 0; i < 10; ++i) {  // leaves coming down
        const uint32_t h = hash(i, 93);
        Vec2 p = place(h, 0.85f, 22.0f, 48.0f + (i % 4) * 9.0f);
        p.x += std::sin(time * 1.4f + i) * 46.0f;
        turn(r, Sprite::Leaf, p, 11.0f, 18.0f * std::fabs(std::sin(time * 2.0f + i * 0.7f)) + 3.0f,
             time * 0.9f + i + std::sin(time + i), mix(b.leafTip, rgb(0xE8C45A), unit(h, 20)).alpha(0.85f * k),
             b.leaf.alpha(0.85f * k));
    }
}

}  // namespace ember::cave
