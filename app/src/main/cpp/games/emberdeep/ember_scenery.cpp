// The living cave: backdrop, rock, everything that grows, drips or burns on it,
// and the dark shapes close to the lens.
//
// Kept cheap for a TV GPU: almost everything is one tinted atlas quad in the
// single batch, sway is just moving two of its corners, light is additive in the
// same draw call, and every placement comes from a hash, so nothing is stored.
#include <algorithm>
#include <cmath>

#include "games/emberdeep/ember_art.h"
#include "games/emberdeep/ember_sprites.h"

namespace ember {
namespace {

constexpr float T = kTile;
constexpr float W = Renderer::kWidth;
constexpr float H = Renderer::kHeight;
constexpr Color kInk = rgb(0x1A1420);
constexpr Color kWhite = rgb(0xFFFFFF);

enum Region { kMoss, kCrystal, kForge, kHeart };

uint32_t hash(int x, int y, int salt = 0) {
    uint32_t h = static_cast<uint32_t>(x) * 374761393u + static_cast<uint32_t>(y) * 668265263u +
                 static_cast<uint32_t>(salt) * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}
float unit(uint32_t h, int shift) { return static_cast<float>((h >> shift) & 255u) / 255.0f; }
float wrap(float v, float span) { return v - std::floor(v / span) * span; }

// --- Stamps --------------------------------------------------------------------

// Rooted at `base`; `sway` slides the top edge.
void stand(Renderer& r, Sprite s, Vec2 base, float w, float h, float sway, bool flip, Color top, Color bottom,
           bool glow = false) {
    const float l = flip ? w * 0.5f : -w * 0.5f;
    const Vec2 c[4] = {{base.x + l + sway, base.y - h}, {base.x - l + sway, base.y - h},
                       {base.x - l, base.y}, {base.x + l, base.y}};
    r.art(sprite(s), c, top, bottom, glow);
}
// Fixed at `from`; the lower edge may be pushed to either side.
void hang(Renderer& r, Sprite s, Vec2 from, float w, float h, float swayTop, float swayBottom, bool flip,
          Color top, Color bottom) {
    const float l = flip ? w * 0.5f : -w * 0.5f;
    const Vec2 c[4] = {{from.x + l + swayTop, from.y}, {from.x - l + swayTop, from.y},
                       {from.x - l + swayBottom, from.y + h}, {from.x + l + swayBottom, from.y + h}};
    r.art(sprite(s), c, top, bottom);
}
// Turned about its centre.
void turn(Renderer& r, Sprite s, Vec2 at, float w, float h, float angle, Color top, Color bottom,
          bool glow = false) {
    const Vec2 dir = fromAngle(angle);
    const Vec2 x = dir * (w * 0.5f), y = Vec2{-dir.y, dir.x} * (h * 0.5f);
    const Vec2 c[4] = {at - x - y, at + x - y, at + x + y, at - x + y};
    r.art(sprite(s), c, top, bottom, glow);
}
void solid(Renderer& r, Vec2 a, Vec2 b, Vec2 c, Vec2 d, Color color) {
    const Vec2 p[4] = {a, b, c, d};
    const Color k[4] = {color, color, color, color};
    r.shadedQuad(p, k);
}
void fadeDown(Renderer& r, float x, float y, float w, float h, Color top, Color bottom) {
    const Vec2 p[4] = {{x, y}, {x + w, y}, {x + w, y + h}, {x, y + h}};
    const Color k[4] = {top, top, bottom, bottom};
    r.shadedQuad(p, k);
}
void fadeAcross(Renderer& r, float x, float y, float w, float h, Color left, Color right) {
    const Vec2 p[4] = {{x, y}, {x + w, y}, {x + w, y + h}, {x, y + h}};
    const Color k[4] = {left, right, right, left};
    r.shadedQuad(p, k);
}

// Wind, plus parting around the hero walking through.
struct Breeze {
    float time;
    Vec2 hero;  // feet, world pixels
    float at(float x, float y, float give) const {
        float sway = std::sin(time * 1.7f + x * 0.013f) * 0.09f + std::sin(time * 0.63f + x * 0.004f + y * 0.01f) * 0.07f;
        const float dx = x - hero.x, dy = y - hero.y;
        if (std::fabs(dx) < 56.0f && dy > -50.0f && dy < 70.0f) {
            sway += (dx < 0.0f ? -1.0f : 1.0f) * (1.0f - std::fabs(dx) / 56.0f) * 0.55f;
        }
        return sway * give;
    }
};

// A stem with a flower on it.
void flower(Renderer& r, Vec2 base, float tall, float size, float sway, Color petal, Color heart, Color stem) {
    const Vec2 head{base.x + sway, base.y - tall};
    solid(r, {head.x - 1.5f, head.y}, {head.x + 1.5f, head.y}, {base.x + 2.0f, base.y}, {base.x - 2.0f, base.y}, stem);
    turn(r, Sprite::Leaf, {base.x + sway * 0.4f + 6.0f, base.y - tall * 0.34f}, 9.0f, 17.0f, 1.0f, stem, stem);
    turn(r, Sprite::Bloom, head, size, size, sway * 0.05f, petal, petal);
    r.ellipse(head, size * 0.14f, size * 0.14f, heart);
}

// --- Where the depths meet ------------------------------------------------------

constexpr int kDepthRows = World::kRegionRows * World::kChunkH;

// Smooth 0 to 1 noise along a line.
float noise(float x, int salt) {
    const float i = std::floor(x), f = x - i;
    const int n = static_cast<int>(i);
    return lerp(unit(hash(n, salt), 8), unit(hash(n + 1, salt), 8), f * f * (3.0f - 2.0f * f));
}

struct Strata {
    int above;    // region over the seam
    float below;  // share of the next one down, 0 to 1
};

// Two depths blend along a wandering seam. It stays within the three rows of
// rock between their rooms (two of floor, one of ceiling), so every room keeps
// its own surfaces.
Strata strataAt(float x, float y) {
    const int border = static_cast<int>(std::lround(y / kDepthRows));
    const float off = y - static_cast<float>(border * kDepthRows);
    if (border < 1 || border > World::kRegions || off <= -2.0f || off >= 1.0f) {
        return {World::regionOfTile(std::max(0, static_cast<int>(y))), 0.0f};
    }
    // Stretched, as summed noise seldom reaches its limits by itself.
    const float raw = 0.65f * noise(x * 0.27f, border) + 0.35f * noise(x * 0.71f, border + 8);
    const float wave = saturate((raw - 0.5f) * 1.7f + 0.5f);
    const float seam = border * kDepthRows - 1.45f + 1.9f * wave;
    const float t = saturate((y - seam) / 0.9f + 0.5f);
    return {border - 1, t * t * (3.0f - 2.0f * t)};
}

// --- What grows where ----------------------------------------------------------

struct Cell {
    int x, y, region;
    uint32_t h;
    float left, top;  // world pixels
};

// The wall behind the open air next to rock: dim, so it never reads as ground.
void backWall(Renderer& r, const World& world, const Cell& c, const Breeze& wind) {
    const bool floor = world.at(c.x, c.y + 1) == Tile::Rock;
    const bool ceil = world.at(c.x, c.y - 1) == Tile::Rock;
    const bool side = world.at(c.x - 1, c.y) == Tile::Rock || world.at(c.x + 1, c.y) == Tile::Rock;
    if (!floor && !ceil && !side) return;
    const Biome& b = biome(c.region);
    const uint32_t h = hash(c.x, c.y, 11);
    const uint32_t pick = h % 16;
    const float cx = c.left + unit(h, 8) * T, sway = wind.at(cx, c.top, 6.0f);
    const bool flip = h & 0x100000;
    const Color far = mix(b.sky, b.leafDark, 0.85f), near = mix(b.sky, b.leaf, 0.42f);
    switch (c.region) {
        case kMoss:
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
            break;
        case kCrystal:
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
            break;
        case kForge:
            if (pick < 2) {
                const float beat = 0.34f + 0.1f * std::sin(wind.time * 1.6f + (h & 31));
                turn(r, Sprite::Cracks, {cx, c.top + T * 0.5f}, 92.0f, 92.0f, unit(h, 16) * 6.0f,
                     b.bloomB.alpha(beat), b.bloomB.alpha(beat), true);
            } else if (pick == 2 && ceil) {
                hang(r, Sprite::Chain, {cx, c.top}, 18.0f, 96.0f, 0.0f, sway, false, far, near);
            }
            break;
        default:
            if (pick < 4 && floor) {
                stand(r, Sprite::Tendril, {cx, c.top + T + 4.0f}, 56.0f, 120.0f, sway * 2.0f, flip, near, far);
            } else if (pick < 4 && ceil) {
                turn(r, Sprite::Tendril, {cx + sway, c.top + 50.0f}, 52.0f, 110.0f, kPi, far, near);
            }
            break;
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

// Vines, roots, chains and drips from the underside of rock.
void ceiling(Renderer& r, const World& world, const Cell& c, const Breeze& wind) {
    const Biome& b = biome(c.region);
    const uint32_t h = hash(c.x, c.y, 23);
    const float x = c.left + 12.0f + unit(h, 4) * 36.0f;
    const float top = c.top - 4.0f;
    int room = 1;
    while (room < 5 && world.at(c.x, c.y + room) == Tile::Air) ++room;
    switch (c.region) {
        case kMoss: {
            if (h % 2 == 0) {
                hang(r, Sprite::Clump, {c.left + T * 0.5f, c.top - 22.0f}, 76.0f, 48.0f, 0.0f, wind.at(x, top, 5.0f),
                     h & 0x1000, b.leafDark, b.leaf);
            }
            if (h % 3 != 0 && h % 7 != 0) break;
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
            break;
        }
        case kCrystal: {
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
            break;
        }
        case kForge: {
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
            break;
        }
        default:
            if (h % 2 == 0) {
                const float tall = 34.0f + unit(h, 8) * 50.0f;
                turn(r, Sprite::Tendril, {x + wind.at(x, top + tall, 6.0f), top + tall * 0.46f}, 26.0f, tall, kPi,
                     b.leafDark, b.leafTip);
            }
            break;
    }
}

// Creepers, shelves and cracks on a face; `way` is -1 for rock to the left.
void wall(Renderer& r, const Cell& c, const Breeze& wind, float way) {
    const Biome& b = biome(c.region);
    const uint32_t h = hash(c.x, c.y, 37 + static_cast<int>(way));
    const float face = way < 0.0f ? c.left : c.left + T;
    const float y = c.top + unit(h, 4) * T;
    switch (c.region) {
        case kMoss:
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
            break;
        case kCrystal:
            if (h % 5 == 0) {
                turn(r, Sprite::Crystal, {face - way * 12.0f, y}, 15.0f, 34.0f, -way * 1.25f, b.bloomA, b.leafDark);
            }
            break;
        case kForge:
            if (h % 4 == 0) {
                const float beat = 0.55f + 0.2f * std::sin(wind.time * 2.0f + (h & 31));
                turn(r, Sprite::Cracks, {face + way * 16.0f, y}, 46.0f, 46.0f, unit(h, 16) * 6.0f, b.bloomB.alpha(beat),
                     b.bloomB.alpha(beat), true);
            }
            break;
        default:
            if (h % 4 == 0) {
                turn(r, Sprite::Tendril, {face - way * 10.0f, y}, 20.0f, 50.0f, -way * 1.1f, b.leafTip, b.leafDark);
            }
            break;
    }
}

// Lava in the forge; elsewhere something sharp that belongs there.
void hazardBed(Renderer& r, const Cell& c, float time) {
    const Biome& b = biome(c.region);
    const float foot = c.top + T;
    const bool flip = c.h & 1;
    switch (c.region) {
        case kForge: {
            const float bob = std::sin(time * 2.4f + c.x * 1.9f) * 2.5f;
            fadeDown(r, c.left, c.top + 30.0f, T, 30.0f, rgb(0xF0561C), rgb(0x8A1E10));
            stand(r, Sprite::Lava, {c.left + T * 0.5f, foot - 6.0f}, T + 1.0f, 36.0f + bob, 0.0f, false, rgb(0xFFD25A),
                  rgb(0xE84A16));
            r.light({c.left + T * 0.5f, c.top + 24.0f}, 62.0f, 46.0f, rgb(0xFF6A1F).alpha(0.3f));
            const float t = wrap(time * 0.9f + unit(c.h, 8), 1.0f);
            r.ellipse({c.left + 10.0f + unit(c.h, 16) * 40.0f, c.top + 34.0f - t * 26.0f}, 5.0f * (1.0f - t),
                      5.0f * (1.0f - t), rgb(0xFFE08A));
            break;
        }
        case kCrystal:
            r.light({c.left + T * 0.5f, foot - 16.0f}, 44.0f, 34.0f, rgb(0xFF6FA8).alpha(0.22f));
            for (int i = 0; i < 4; ++i) {
                const float tall = (i % 2 ? 40.0f : 30.0f) + unit(c.h, i * 6) * 7.0f;
                turn(r, Sprite::Crystal, {c.left + 8.0f + i * 15.0f, foot - tall * 0.45f}, 17.0f, tall,
                     (i - 1.5f) * 0.16f, rgb(0xFFF0FA), rgb(0x9A5CC0));
            }
            break;
        default: {
            const bool moss = c.region == kMoss;
            const Color stem = moss ? rgb(0x6B7A2C) : b.leaf, root = moss ? rgb(0x2A3216) : b.leafDark;
            const Color tip = moss ? rgb(0xFF5C74) : rgb(0xFF5CC8);
            r.light({c.left + T * 0.5f, foot - 14.0f}, 44.0f, 34.0f, tip.alpha(0.18f));
            stand(r, Sprite::Bramble, {c.left + T * 0.5f, foot + 2.0f}, T + 14.0f, 48.0f, 0.0f, flip, stem, root);
            stand(r, Sprite::Thorns, {c.left + T * 0.5f, foot + 2.0f}, T + 14.0f, 48.0f, 0.0f, flip, tip, tip);
            break;
        }
    }
}

// A tiled strip from `top` down to `bottom`; the last piece is cut to length.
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

// One cord holding up a ledge, made of whatever this depth provides: braided
// vine, beaded silk, iron chain or sinew.
void cord(Renderer& r, int region, float x, float top, float bottom, bool fromRock, uint32_t h, float time) {
    const Biome& b = biome(region);
    auto line = [&](float w, Color c) {
        solid(r, {x - w, top}, {x + w, top}, {x + w, bottom}, {x - w, bottom}, c);
    };
    switch (region) {
        case kMoss:
            line(2.5f, rgb(0x6A5230));
            strip(r, Sprite::Vine, x, top, bottom, 22.0f, 62.0f, false, b.leaf, b.leaf);
            strip(r, Sprite::Vine, x, top, bottom, 22.0f, 62.0f, true, b.leafTip, mix(b.leaf, b.leafTip, 0.4f));
            if (fromRock) {
                hang(r, Sprite::Clump, {x, top - 14.0f}, 38.0f, 32.0f, 0.0f, 0.0f, h & 1, b.leaf, b.leafDark);
            }
            r.ellipse({x, bottom}, 6.0f, 5.0f, rgb(0x6A5230));
            break;
        case kCrystal: {
            line(1.3f, b.leafTip.alpha(0.6f));
            for (float y = top + 22.0f; y < bottom - 8.0f; y += 34.0f) {
                const float wink = 0.5f + 0.5f * std::sin(time * 2.0f + y * 0.05f + x * 0.03f);
                r.light({x, y}, 9.0f, 9.0f, b.bloomA.alpha(0.3f + 0.4f * wink));
                r.ellipse({x, y}, 3.2f, 3.8f, b.leafTip);
            }
            if (fromRock) turn(r, Sprite::Crystal, {x, top + 7.0f}, 12.0f, 22.0f, kPi, b.bloomA, b.leaf);
            r.ellipse({x, bottom}, 5.0f, 4.0f, b.edge);
            break;
        }
        case kForge:
            strip(r, Sprite::Chain, x, top, bottom, 15.0f, 56.0f, false, rgb(0xA98472), rgb(0x8A6456));
            if (fromRock) {
                r.rect({x - 10.0f, top - 3.0f, 20.0f, 7.0f}, b.edge);
                r.ellipse({x, top + 1.0f}, 2.5f, 2.5f, b.detail);
            }
            r.rect({x - 6.0f, bottom - 4.0f, 12.0f, 9.0f}, b.edge);
            break;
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

// Nothing floats. A ledge that touches no rock hangs by its ends from the
// ceiling, or from the ledge above, so a ladder reads as one slung structure.
void suspendLedges(Renderer& r, const World& world, int x0, int y0, int x1, int y1, float time) {
    constexpr int kLongest = 22;
    auto stone = [&](int x, int y) { return world.at(x, y) == Tile::Rock || world.at(x, y) == Tile::Cracked; };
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
            if (stone(a - 1, y) || stone(z + 1, y)) continue;  // already held by a wall
            int k = y - 1;
            while (k > y - kLongest && world.at(x, k) == Tile::Air) --k;
            const Tile above = world.at(x, k);
            if (above == Tile::Air || above == Tile::Spikes) continue;
            const bool fromRock = above != Tile::Platform;
            const float top = fromRock ? (k + 1) * T - 1.0f : k * T + 13.0f;
            const int region = World::regionOfTile(std::max(0, y));
            for (int end = 0; end < 2; ++end) {
                if (end == 0 ? !first : !last) continue;
                cord(r, region, end == 0 ? x * T + 7.0f : (x + 1) * T - 7.0f, top, y * T + 7.0f, fromRock,
                     hash(x, y, 83 + end), time);
            }
        }
    }
}

// What covers the edges of a rock tile.
void rockTrim(Renderer& r, const Cell& c, bool up, bool down, bool leftOpen, bool rightOpen) {
    const Biome& b = biome(c.region);
    const uint32_t h = c.h;
    const float mid = c.left + T * 0.5f;
    if (leftOpen) fadeAcross(r, c.left, c.top, 9.0f, T, b.edge.alpha(0.55f), b.edge.alpha(0.0f));
    if (rightOpen) fadeAcross(r, c.left + T - 9.0f, c.top, 9.0f, T, b.edge.alpha(0.0f), b.edge.alpha(0.55f));
    if (down) {
        fadeDown(r, c.left, c.top + T - 10.0f, T, 10.0f, b.shadow.alpha(0.0f), b.shadow);
        if (c.region == kMoss && h % 3 != 0) {
            hang(r, Sprite::Moss, {mid, c.top + T - 14.0f}, 80.0f, 34.0f, 0.0f, 0.0f, h & 8, b.leafDark, b.leaf);
        }
    }
    if (up) {
        if (c.region == kMoss) {
            const bool flip = h & 4;
            hang(r, Sprite::Moss, {mid, c.top - 18.0f}, 86.0f, 46.0f, 0.0f, 0.0f, flip,
                 mix(b.edge, b.leafTip, unit(h, 14) * 0.6f), mix(b.leaf, b.leafDark, 0.4f));
        } else {
            solid(r, {c.left, c.top}, {c.left + T, c.top}, {c.left + T, c.top + 6.0f}, {c.left, c.top + 6.0f}, b.edge);
            fadeDown(r, c.left, c.top + 6.0f, T, 12.0f, b.edge.alpha(0.4f), b.edge.alpha(0.0f));
            const float x = c.left + 8.0f + unit(h, 8) * 44.0f;
            if (h % 2 == 0) {
                stand(r, Sprite::Rock, {x, c.top + 11.0f}, 26.0f + unit(h, 16) * 18.0f, 16.0f, 0.0f, h & 16,
                      mix(b.edge, b.detail, 0.3f), b.lit);
            }
            if (c.region == kCrystal && h % 3 != 0) {
                const float gx = c.left + 8.0f + unit(h, 20) * 44.0f;
                turn(r, Sprite::Crystal, {gx, c.top + 4.0f}, 9.0f, 17.0f + unit(h, 3) * 9.0f, (unit(h, 12) - 0.5f) * 1.4f,
                     (h & 64) ? b.detail : b.bloomB, b.edge);
            } else if (c.region == kForge && h % 3 == 0) {
                fadeDown(r, c.left + 6.0f, c.top + 6.0f, 40.0f, 24.0f, b.glow.alpha(0.35f), b.glow.alpha(0.0f));
            }
        }
    }
}

}  // namespace

// --- Tiles ---------------------------------------------------------------------

void drawTiles(Renderer& r, const World& world, Vec2 camera, Vec2 hero, float time, int embers) {
    // The view, and a margin for what overhangs into it.
    constexpr int kCols = static_cast<int>(W / T) + 6, kRows = static_cast<int>(H / T) + 6;
    const int x0 = static_cast<int>(std::floor(camera.x)) - 2;
    const int y0 = static_cast<int>(std::floor(camera.y)) - 2;
    const int x1 = x0 + static_cast<int>(W / T) + 5;
    const int y1 = y0 + static_cast<int>(H / T) + 5;
    const Breeze wind{time, px(hero)};

    // How deep each tile lies in the rock: 0 open or at its face, up to 2.
    bool open[kRows + 6][kCols + 6];
    for (int j = 0; j < kRows + 6; ++j) {
        for (int i = 0; i < kCols + 6; ++i) open[j][i] = world.at(x0 + i - 3, y0 + j - 3) != Tile::Rock;
    }
    uint8_t depth[kRows + 2][kCols + 2];
    for (int j = 0; j < kRows + 2; ++j) {
        for (int i = 0; i < kCols + 2; ++i) {
            const int cx = i + 2, cy = j + 2;  // same tile in `open`
            uint8_t d = 0;
            if (!open[cy][cx]) {
                auto near = [&](int reach) {
                    for (int dy = -reach; dy <= reach; ++dy) {
                        for (int dx = -reach; dx <= reach; ++dx) {
                            if (open[cy + dy][cx + dx]) return true;
                        }
                    }
                    return false;
                };
                d = near(1) ? 0 : near(2) ? 1 : 2;
            }
            depth[j][i] = d;
        }
    }
    auto cellAt = [&](int x, int y) {
        const Strata s = strataAt(x + 0.5f, y + 0.5f);
        return Cell{x, y, s.above + (s.below >= 0.5f), hash(x, y), x * T, y * T};
    };
    auto isOpen = [&](int x, int y) { return world.at(x, y) != Tile::Rock; };

    for (int y = y0; y <= y1; ++y) {
        for (int x = x0; x <= x1; ++x) {
            if (world.at(x, y) == Tile::Air) backWall(r, world, cellAt(x, y), wind);
        }
    }

    // Rock: a colour at every corner, so it sinks smoothly into the dark.
    for (int y = y0; y <= y1; ++y) {
        const int j = y - y0;
        // Rows a seam runs through change colour along their length.
        const bool seamed = y > 2 && (y + 2) % kDepthRows <= 2;
        // Sum of the four tiles meeting at the corner left of column i: 0 to 8.
        auto corner = [&](int i, int jj) { return depth[jj][i] + depth[jj][i + 1] + depth[jj + 1][i] + depth[jj + 1][i + 1]; };
        auto tone = [&](float cx, float cy, float sum) {
            auto of = [sum](const Biome& b) {
                return sum <= 4.0f ? mix(b.lit, b.rock, sum / 4.0f) : mix(b.rock, b.deep, (sum - 4.0f) / 4.0f);
            };
            const Strata s = strataAt(cx, cy);
            if (s.below <= 0.0f) return of(biome(s.above));
            if (s.below >= 1.0f) return of(biome(s.above + 1));
            return mix(of(biome(s.above)), of(biome(s.above + 1)), s.below);
        };
        for (int x = x0; x <= x1; ++x) {
            if (isOpen(x, y)) continue;
            const int i = x - x0;
            const int tl = corner(i, j), tr = corner(i + 1, j), bl = corner(i, j + 1), br = corner(i + 1, j + 1);
            int last = x;
            if (!seamed && tl == tr && tl == bl && tl == br) {  // merge flat stretches
                while (last < x1 && !isOpen(last + 1, y) && corner(last - x0 + 2, j) == tl &&
                       corner(last - x0 + 2, j + 1) == tl) {
                    ++last;
                }
            }
            const float wide = static_cast<float>(last + 1 - x);
            // `u` and `v` run 0 to 1 across the stretch.
            auto at = [&](float u, float v) { return Vec2{(x + u * wide) * T, (y + v) * T}; };
            auto shade = [&](float u, float v) {
                return tone(x + u * wide, y + v, lerp(lerp(tl, tr, u), lerp(bl, br, u), v));
            };
            // Half tiles along a seam, so that its edge stays smooth.
            const int cuts = seamed ? 2 : 1;
            const float step = 1.0f / cuts;
            for (int row = 0; row < cuts; ++row) {
                for (int col = 0; col < cuts; ++col) {
                    const float u = col * step, v = row * step;
                    const Vec2 p[4] = {at(u, v), at(u + step, v), at(u + step, v + step), at(u, v + step)};
                    const Color k[4] = {shade(u, v), shade(u + step, v), shade(u + step, v + step), shade(u, v + step)};
                    r.shadedQuad(p, k);
                }
            }
            x = last;
        }
    }

    // Stonework and growth on the faces.
    for (int y = y0; y <= y1; ++y) {
        for (int x = x0; x <= x1; ++x) {
            if (isOpen(x, y)) continue;
            const Cell c = cellAt(x, y);
            const int d = depth[y - y0 + 1][x - x0 + 1];
            const uint32_t h = c.h;
            // Along a seam, stones of each depth lie scattered into the other.
            const Strata s = strataAt(x + 0.5f, y + 0.5f);
            const bool mixed = s.below > 0.0f && s.below < 1.0f;
            if (d < 2 && h % (mixed ? 2 : d == 0 ? 5 : 11) == 0) {
                const Biome& b = biome(mixed ? s.above + (unit(h, 24) < s.below) : c.region);
                const Color face = d == 0 ? mix(b.lit, b.edge, 0.08f) : mix(b.rock, b.lit, 0.6f);
                // Kept inside the tile, so no stone ever seems to hang in the air.
                turn(r, Sprite::Rock, {c.left + 24.0f + unit(h, 6) * 12.0f, c.top + 22.0f + unit(h, 14) * 16.0f},
                     26.0f + unit(h, 22) * 22.0f, 20.0f + unit(h, 3) * 14.0f, (unit(h, 9) - 0.5f) * 0.8f, face,
                     mix(face, b.rock, 0.7f));
            }
            if (d == 0) rockTrim(r, c, isOpen(x, y - 1), isOpen(x, y + 1), isOpen(x - 1, y), isOpen(x + 1, y));
        }
    }

    suspendLedges(r, world, x0, y0, x1, y1, time);

    for (int y = y0; y <= y1; ++y) {
        for (int x = x0; x <= x1; ++x) {
            const Tile tile = world.at(x, y);
            if (tile == Tile::Rock) continue;
            const Cell c = cellAt(x, y);
            const Biome& b = biome(c.region);
            const float left = c.left, top = c.top;
            const uint32_t h = c.h;
            switch (tile) {
                case Tile::Air: {
                    if (world.at(x, y + 1) == Tile::Rock) {
                        const bool roomy = world.at(x, y - 1) == Tile::Air;
                        switch (c.region) {
                            case kMoss: mossFloor(r, c, wind, roomy); break;
                            case kCrystal: crystalFloor(r, c, wind, roomy); break;
                            case kForge: forgeFloor(r, c, wind); break;
                            default: heartFloor(r, c, wind); break;
                        }
                    }
                    if (world.at(x, y - 1) == Tile::Rock) ceiling(r, world, c, wind);
                    if (world.at(x - 1, y) == Tile::Rock) wall(r, c, wind, -1.0f);
                    if (world.at(x + 1, y) == Tile::Rock) wall(r, c, wind, 1.0f);
                    break;
                }
                case Tile::Spikes: hazardBed(r, c, time); break;
                case Tile::Platform: {
                    const bool first = world.at(x - 1, y) != Tile::Platform;
                    const bool last = world.at(x + 1, y) != Tile::Platform;
                    const float a = left + (first ? 3.0f : 0.0f), z = left + T - (last ? 3.0f : 0.0f);
                    const Color body = c.region == kMoss ? rgb(0x4A3A24) : c.region == kForge ? rgb(0x4B3A38) : b.lit;
                    fadeDown(r, a, top, z - a, 17.0f, mix(body, b.edge, 0.3f), mix(body, kInk, 0.55f));
                    if (first) r.ellipse({a, top + 8.5f}, 5.0f, 8.5f, mix(body, kInk, 0.2f));
                    if (last) r.ellipse({z, top + 8.5f}, 5.0f, 8.5f, mix(body, kInk, 0.2f));
                    if (c.region == kMoss) {
                        hang(r, Sprite::Moss, {left + T * 0.5f, top - 13.0f}, 76.0f, 34.0f, 0.0f, 0.0f, h & 4, b.edge, b.leaf);
                        if (h % 3 == 0) {
                            const float vx = left + 10.0f + unit(h, 9) * 40.0f;
                            hang(r, Sprite::Vine, {vx, top + 12.0f}, 22.0f, 30.0f + unit(h, 17) * 22.0f, 0.0f,
                                 wind.at(vx, top + 40.0f, 8.0f), h & 16, b.leaf, b.leafTip);
                        } else if (h % 5 == 1) {
                            flower(r, {left + 30.0f, top}, 9.0f, 13.0f, wind.at(left, top, 3.0f), b.bloomA, rgb(0xFFD45E), b.leaf);
                        }
                    } else {
                        solid(r, {a, top}, {z, top}, {z, top + 5.0f}, {a, top + 5.0f}, b.edge);
                        if (c.region == kForge) {
                            r.ellipse({left + 16.0f, top + 11.0f}, 3.0f, 3.0f, b.edge);
                            r.ellipse({left + 44.0f, top + 11.0f}, 3.0f, 3.0f, b.edge);
                            if (h % 3 == 0) hang(r, Sprite::Chain, {left + 30.0f, top + 15.0f}, 12.0f, 34.0f, 0.0f,
                                                 wind.at(left, top, 4.0f), false, b.leaf, b.lit);
                        } else if (h % 3 != 2) {
                            const float vx = left + 12.0f + unit(h, 9) * 36.0f;
                            const Sprite drip = c.region == kCrystal ? Sprite::Crystal : Sprite::Tendril;
                            turn(r, drip, {vx, top + 25.0f}, 12.0f, 24.0f, kPi, b.leaf, b.leafTip);
                        }
                    }
                    break;
                }
                case Tile::Cracked: {
                    r.rect({left + 1.0f, top + 1.0f, T - 2.0f, T - 2.0f}, mix(b.lit, b.detail, 0.14f));
                    turn(r, Sprite::Cracks, {left + T * 0.5f, top + T * 0.5f}, 74.0f, 74.0f, unit(h, 8) * 6.0f,
                         kInk.alpha(0.9f), kInk.alpha(0.9f));
                    solid(r, {left, top}, {left + T, top}, {left + T, top + 4.0f}, {left, top + 4.0f}, b.edge);
                    break;
                }
                case Tile::Veil: {
                    const float pulse = 0.5f + 0.5f * std::sin(time * 3.0f + y * 0.9f);
                    r.rect({left + 8.0f, top, T - 16.0f, T}, rgb(0x9B7CFF).alpha(0.18f + 0.12f * pulse));
                    r.light({left + T * 0.5f, top + T * 0.5f}, 44.0f, 52.0f, rgb(0x9B7CFF).alpha(0.3f));
                    for (int i = 0; i < 2; ++i) {
                        const float phase = time * 4.0f + y * 1.7f + i * 2.4f;
                        const float cx = left + 30.0f;
                        r.line({cx + std::sin(phase) * 16.0f, top}, {cx + std::sin(phase + 1.7f) * 16.0f, top + T}, 5.0f,
                               rgb(0xCBB8FF).alpha(0.75f));
                    }
                    if (y % 2 == 0) {  // dash this way, away from where the hero stands
                        const float way = hero.x < x + 0.5f ? 1.0f : -1.0f;
                        const Color arrow = rgb(0xFFFFFF).alpha(0.8f);
                        for (float shift : {-11.0f, 7.0f}) {
                            const float mx = left + T * 0.5f + way * shift;
                            r.line({mx, top + 18.0f}, {mx + way * 10.0f, top + 30.0f}, 6.0f, arrow);
                            r.line({mx + way * 10.0f, top + 30.0f}, {mx, top + 42.0f}, 6.0f, arrow);
                        }
                    }
                    break;
                }
                case Tile::Door: {
                    r.rect({left, top, T, T}, kInk);
                    for (int i = 0; i < 3; ++i) r.rect({left + 8.0f + i * 18.0f, top, 9.0f, T}, rgb(0x8C7A5A));
                    r.rect({left, top + 26.0f, T, 8.0f}, rgb(0xC2A86F));
                    break;
                }
                case Tile::Seal: {
                    r.rect({left, top, T, T}, rgb(0x2A1B3D));
                    r.rect({left + 4.0f, top + 4.0f, T - 8.0f, 8.0f}, rgb(0xB45CE0));
                    break;
                }
                default: break;
            }
        }
    }
    // Three sockets on the seal, lit by the embers held.
    for (int y = y0; y <= y1; ++y) {
        for (int x = x0 - 3; x <= x1; ++x) {
            if (world.at(x, y) != Tile::Seal || world.at(x - 1, y) == Tile::Seal) continue;
            for (int i = 0; i < World::kRegions; ++i) {
                const Vec2 at{x * T + 60.0f + i * 60.0f, y * T + 34.0f};
                r.ellipse(at, 14.0f, 14.0f, kInk);
                if (i < embers) {
                    r.glow(at, 40.0f, rgb(0xFF7A45).alpha(0.7f));
                    r.ellipse(at, 9.0f, 9.0f, rgb(0xFFD36B));
                }
            }
        }
    }
}

// Short grass in front of the hero's feet. Too low to hide anything.
void drawUndergrowth(Renderer& r, const World& world, Vec2 camera, Vec2 hero, float time) {
    const int x0 = static_cast<int>(std::floor(camera.x)) - 1, y0 = static_cast<int>(std::floor(camera.y)) - 1;
    const Breeze wind{time, px(hero)};
    for (int y = y0; y <= y0 + static_cast<int>(H / T) + 2; ++y) {
        const int region = World::regionOfTile(std::max(0, y));
        if (region == kForge) continue;
        const Biome& b = biome(region);
        for (int x = x0; x <= x0 + static_cast<int>(W / T) + 2; ++x) {
            if (world.at(x, y) != Tile::Air || world.at(x, y + 1) != Tile::Rock) continue;
            const uint32_t h = hash(x, y, 71);
            if (h % (region == kMoss ? 2 : 5) != 0) continue;
            const float gx = x * T + unit(h, 8) * T, ground = (y + 1) * T + 5.0f;
            stand(r, Sprite::Tuft, {gx, ground}, 46.0f, 14.0f + unit(h, 16) * 9.0f, wind.at(gx, ground, 9.0f), h & 512,
                  mix(b.leaf, b.leafTip, unit(h, 24) * 0.6f), b.leafDark);
        }
    }
}

// --- Backdrop ------------------------------------------------------------------

namespace {

int regionOf(const Biome& b) { return static_cast<int>(&b - &biome(0)); }

// Calls `draw` for every cell of a drifting grid that could show.
template <class Draw>
void grid(Vec2 shift, float spanX, float spanY, int salt, Draw draw) {
    const int i0 = static_cast<int>(std::floor(shift.x / spanX)) - 1;
    const int j0 = static_cast<int>(std::floor(shift.y / spanY)) - 1;
    for (int j = j0; j * spanY - shift.y < H + spanY * 0.5f; ++j) {
        for (int i = i0; i * spanX - shift.x < W + spanX * 0.5f; ++i) {
            const uint32_t h = hash(i, j, salt);
            draw(Vec2{i * spanX - shift.x + unit(h, 3) * spanX * 0.5f, j * spanY - shift.y + unit(h, 11) * spanY * 0.4f}, h);
        }
    }
}

// The furthest rock, mist, and what each depth of the mountain keeps out there.
void scenery(Renderer& r, int region, Vec2 camera, Color sky, float k, float time) {
    const Biome& b = biome(region);
    auto toward = [&](Color c, float amount) { return mix(sky, c, amount * k); };

    // Pillars far off.
    const float shift = camera.x * T * 0.16f;
    constexpr float kSpan = 470.0f;
    const int first = static_cast<int>(std::floor(shift / kSpan)) - 1;
    for (int i = first; i * kSpan - shift < W + 200.0f; ++i) {
        const uint32_t h = hash(i, 5);
        const float x = i * kSpan - shift + unit(h, 3) * 220.0f;
        const float w = 80.0f + unit(h, 11) * 120.0f;
        const float y = -80.0f - unit(h, 19) * 240.0f - wrap(camera.y * T * 0.05f, 80.0f);
        stand(r, Sprite::Column, {x, H + 40.0f}, w, H + 40.0f - y, (unit(h, 7) - 0.5f) * 90.0f, h & 1,
              toward(b.haze, 0.9f), toward(mix(b.haze, b.mist, 0.8f), 1.0f));
    }

    const Vec2 mid{camera.x * T * 0.34f, camera.y * T * 0.28f};
    switch (region) {
        case kMoss:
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
            break;
        case kCrystal:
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
            break;
        case kForge: {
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
            break;
        }
        default:
            grid(mid, 420.0f, 480.0f, 61, [&](Vec2 p, uint32_t h) {
                const float beat = std::max(0.0f, std::sin(time * 3.6f - p.x * 0.003f));
                const Color flesh = toward(b.leaf, 0.55f + 0.2f * beat), dim = toward(b.leafDark, 0.9f);
                if (h % 4 == 0) r.light(p, 150.0f, 150.0f, b.bloomB.alpha((0.06f + 0.08f * beat) * k));
                const bool down = h & 2;
                turn(r, Sprite::Tendril, {p.x, p.y}, 130.0f, 330.0f, (down ? kPi : 0.0f) + (unit(h, 20) - 0.5f) * 0.5f, flesh, dim);
                turn(r, Sprite::Cracks, {p.x + 100.0f, p.y + 60.0f}, 190.0f, 190.0f, unit(h, 5) * 6.0f, dim, dim);
            });
            break;
    }
}

// Dust, pollen, rain, sparks and snow.
void weather(Renderer& r, int region, Vec2 camera, float k, float time) {
    const Biome& b = biome(region);
    auto place = [&](uint32_t h, float depth, float vx, float vy) {
        return Vec2{wrap(static_cast<float>(h % 1987) - camera.x * T * depth + time * vx, W + 80.0f) - 40.0f,
                    wrap(static_cast<float>((h >> 11) % 1201) - camera.y * T * depth + time * vy, H + 80.0f) - 40.0f};
    };
    switch (region) {
        case kMoss:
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
            break;
        case kCrystal: {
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
            break;
        }
        case kForge:
            for (int i = 0; i < 46; ++i) {  // sparks going up
                const uint32_t h = hash(i, 96);
                Vec2 p = place(h, 0.6f, 12.0f, -50.0f - (i % 7) * 18.0f);
                p.x += std::sin(time * 2.0f + i) * 18.0f;
                const float wink = 0.6f + 0.4f * std::sin(time * 9.0f + i);
                const float size = 2.0f + unit(h, 24) * 3.0f;
                r.light(p, size * 3.0f, size * 3.0f, b.bloomB.alpha(wink * k));
                r.ellipse(p, size * 0.6f, size * 0.6f, b.bloomA.alpha(wink * k));
            }
            break;
        default:
            for (int i = 0; i < 60; ++i) {  // cold ash
                const uint32_t h = hash(i, 97);
                Vec2 p = place(h, 0.55f, -10.0f, 34.0f + (i % 5) * 12.0f);
                p.x += std::sin(time * 0.9f + i) * 30.0f;
                const float size = 1.6f + unit(h, 24) * 2.6f;
                r.ellipse(p, size, size, (i % 6 == 0 ? b.bloomB : b.detail).alpha(0.5f * k));
            }
            break;
    }
}

}  // namespace

void drawBackdrop(Renderer& r, Vec2 camera, const Biome& from, const Biome& to, float blend, float time) {
    Color sky = mix(from.sky, to.sky, blend);
    const bool arriving = blend >= 0.5f;
    const int region = regionOf(arriving ? to : from);
    // Scenery fades out and back in across a change of depth.
    const float k = saturate(std::fabs(blend - 0.5f) * 2.0f);
    if (region == kHeart) sky = mix(sky, rgb(0x34103A), std::max(0.0f, std::sin(time * 3.6f)) * 0.3f);
    r.fillScreen(sky);

    // Mist pooling low down.
    const Color mist = mix(from.mist, to.mist, blend);
    fadeDown(r, -40.0f, 780.0f, W + 80.0f, 310.0f, mist.alpha(0.0f), mist);

    scenery(r, region, camera, sky, k, time);

    if (region == kMoss || region == kCrystal) {  // light leaking from above
        const float shift = camera.x * T * 0.25f;
        const Color beam = biome(region).beam;
        for (int i = 0; i < 2; ++i) {
            const float x = wrap(i * 1140.0f - shift + unit(hash(i, 3), 3) * 300.0f, 2280.0f) - 200.0f;
            const float sway = std::sin(time * 0.35f + i * 2.0f) * 30.0f;
            const float alpha = (0.14f + 0.05f * std::sin(time * 0.8f + i)) * k;
            const Vec2 c[4] = {{x, -30.0f}, {x + 150.0f, -30.0f}, {x - 130.0f + sway, 840.0f}, {x - 380.0f + sway, 840.0f}};
            r.art(sprite(Sprite::Shaft), c, beam.alpha(alpha), beam.alpha(alpha), true);
        }
    }
    weather(r, region, camera, k, time);
}

// Out of focus shapes close to the eye, and darkness gathering at the edges.
void drawForeground(Renderer& r, Vec2 camera, const Biome& from, const Biome& to, float blend, float time) {
    const bool arriving = blend >= 0.5f;
    const int region = regionOf(arriving ? to : from);
    const float k = saturate(std::fabs(blend - 0.5f) * 2.0f);
    const Biome& b = biome(region);
    const Color black = mix(b.deep, b.leafDark, 0.18f).alpha(k);
    const Color rim = mix(b.deep, b.leafDark, 0.6f).alpha(k);
    const float shift = camera.x * T * 1.3f;

    constexpr float kSpan = 560.0f;
    // The depth showing along the bottom of the screen.
    const int under = World::regionOfTile(std::max(0, static_cast<int>(camera.y + H / T - 0.5f)));
    const int first = static_cast<int>(std::floor(shift / kSpan)) - 1;
    for (int i = first; i * kSpan - shift < W + 300.0f; ++i) {
        const uint32_t h = hash(i, 17);
        const float x = i * kSpan - shift + unit(h, 3) * 240.0f;
        const float sway = std::sin(time * 0.9f + i) * 10.0f;
        const float deep = 80.0f + unit(h, 11) * 60.0f;
        // Above, only loose foliage: anything solid stuck to the screen reads as
        // growing out of whatever ceiling happens to scroll beneath it.
        if (region == kMoss) {
            stand(r, Sprite::Canopy, {x, -30.0f}, 480.0f, -(deep + 20.0f), 0.0f, h & 1, black, black);
            if (h % 2 == 0) hang(r, Sprite::Vine, {x + 90.0f, 20.0f}, 54.0f, 190.0f, 0.0f, sway, h & 4, black, rim);
        }
        // Below, kept short of the action, and never over another depth's rock.
        const float bx = x + 260.0f;
        if (h % 3 != 0 && region == under) {
            switch (region) {
                case kMoss:
                    stand(r, Sprite::Fern, {bx - 60.0f, H + 18.0f}, 190.0f, deep + 10.0f, sway, true, rim, black);
                    stand(r, Sprite::Tuft, {bx + 40.0f, H + 8.0f}, 200.0f, deep * 0.8f, sway, false, rim, black);
                    break;
                case kForge: stand(r, Sprite::Rock, {bx, H + 36.0f}, 300.0f, deep + 20.0f, 0.0f, h & 1, rim, black); break;
                case kHeart: stand(r, Sprite::Tendril, {bx, H + 20.0f}, 100.0f, deep + 60.0f, sway * 2.0f, h & 1, rim, black); break;
                default: break;
            }
        }
    }

    const Color dark = b.deep.alpha(0.72f), none = b.deep.alpha(0.0f);
    fadeAcross(r, 0.0f, 0.0f, 150.0f, H, dark, none);
    fadeAcross(r, W - 150.0f, 0.0f, 150.0f, H, none, dark);
    fadeDown(r, 0.0f, 0.0f, W, 96.0f, dark, none);
}

}  // namespace ember
