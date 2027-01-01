// The living cave: backdrop, rock, everything that grows, drips or burns on it,
// and the dark shapes close to the lens.
//
// Kept cheap for a TV GPU: almost everything is one tinted atlas quad in the
// single batch, sway is just moving two of its corners, light is additive in the
// same draw call, and every placement comes from a hash, so nothing is stored.
#pragma once

#include <algorithm>
#include <cmath>
#include "games/emberdeep/ember_art.h"
#include "games/emberdeep/ember_sprites.h"

namespace ember::cave {

constexpr float T = kTile;
constexpr float W = Renderer::kWidth;
constexpr float H = Renderer::kHeight;

inline uint32_t hash(int x, int y, int salt = 0) {
    uint32_t h = static_cast<uint32_t>(x) * 374761393u + static_cast<uint32_t>(y) * 668265263u +
                 static_cast<uint32_t>(salt) * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}

inline float unit(uint32_t h, int shift) { return static_cast<float>((h >> shift) & 255u) / 255.0f; }

inline float wrap(float v, float span) { return v - std::floor(v / span) * span; }

// Rooted at `base`; `sway` slides the top edge.
inline void stand(Renderer& r, Sprite s, Vec2 base, float w, float h, float sway, bool flip, Color top, Color bottom,
           bool glow = false) {
    const float l = flip ? w * 0.5f : -w * 0.5f;
    const Vec2 c[4] = {{base.x + l + sway, base.y - h}, {base.x - l + sway, base.y - h},
                       {base.x - l, base.y}, {base.x + l, base.y}};
    r.art(sprite(s), c, top, bottom, glow);
}

// Fixed at `from`; the lower edge may be pushed to either side.
inline void hang(Renderer& r, Sprite s, Vec2 from, float w, float h, float swayTop, float swayBottom, bool flip,
          Color top, Color bottom) {
    const float l = flip ? w * 0.5f : -w * 0.5f;
    const Vec2 c[4] = {{from.x + l + swayTop, from.y}, {from.x - l + swayTop, from.y},
                       {from.x - l + swayBottom, from.y + h}, {from.x + l + swayBottom, from.y + h}};
    r.art(sprite(s), c, top, bottom);
}

// Turned about its centre.
inline void turn(Renderer& r, Sprite s, Vec2 at, float w, float h, float angle, Color top, Color bottom,
          bool glow = false) {
    const Vec2 dir = fromAngle(angle);
    const Vec2 x = dir * (w * 0.5f), y = Vec2{-dir.y, dir.x} * (h * 0.5f);
    const Vec2 c[4] = {at - x - y, at + x - y, at + x + y, at - x + y};
    r.art(sprite(s), c, top, bottom, glow);
}

inline void solid(Renderer& r, Vec2 a, Vec2 b, Vec2 c, Vec2 d, Color color) {
    const Vec2 p[4] = {a, b, c, d};
    const Color k[4] = {color, color, color, color};
    r.shadedQuad(p, k);
}

inline void fadeDown(Renderer& r, float x, float y, float w, float h, Color top, Color bottom) {
    const Vec2 p[4] = {{x, y}, {x + w, y}, {x + w, y + h}, {x, y + h}};
    const Color k[4] = {top, top, bottom, bottom};
    r.shadedQuad(p, k);
}

inline void fadeAcross(Renderer& r, float x, float y, float w, float h, Color left, Color right) {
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
inline void flower(Renderer& r, Vec2 base, float tall, float size, float sway, Color petal, Color heart, Color stem) {
    const Vec2 head{base.x + sway, base.y - tall};
    solid(r, {head.x - 1.5f, head.y}, {head.x + 1.5f, head.y}, {base.x + 2.0f, base.y}, {base.x - 2.0f, base.y}, stem);
    turn(r, Sprite::Leaf, {base.x + sway * 0.4f + 6.0f, base.y - tall * 0.34f}, 9.0f, 17.0f, 1.0f, stem, stem);
    turn(r, Sprite::Bloom, head, size, size, sway * 0.05f, petal, petal);
    r.ellipse(head, size * 0.14f, size * 0.14f, heart);
}

struct Cell {
    int x, y, region;
    uint32_t h;
    float left, top;  // world pixels
};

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

// Helpers the per land functions are handed.
struct Strand {  // a straight length of cord
    Renderer& r;
    float x, top, bottom;
    void operator()(float w, Color c) const {
        solid(r, {x - w, top}, {x + w, top}, {x + w, bottom}, {x - w, bottom}, c);
    }
};
struct Slab {  // a tapering block of a landmark; heights are above the floor
    Renderer& r;
    Vec2 foot;
    void operator()(float x, float y0, float y1, float w0, float w1, Color c) const {
        solid(r, {foot.x + x - w1, foot.y - y1}, {foot.x + x + w1, foot.y - y1}, {foot.x + x + w0, foot.y - y0},
              {foot.x + x - w0, foot.y - y0}, c);
    }
};
struct Above {  // a point `y` above a landmark's foot
    Vec2 foot;
    Vec2 operator()(float x, float y) const { return Vec2{foot.x + x, foot.y - y}; }
};
struct Toward {  // fade a far colour into the sky
    Color sky;
    float k;
    Color operator()(Color c, float amount) const { return mix(sky, c, amount * k); }
};
struct Drift {  // where a mote has blown to, wrapping around the screen
    Vec2 camera;
    float time;
    Vec2 operator()(uint32_t h, float depth, float vx, float vy) const {
        return Vec2{wrap(static_cast<float>(h % 1987) - camera.x * T * depth + time * vx, W + 80.0f) - 40.0f,
                    wrap(static_cast<float>((h >> 11) % 1201) - camera.y * T * depth + time * vy, H + 80.0f) - 40.0f};
    }
};

// The wall behind the open air next to rock: dim, so it never reads as ground.
void mossBackWall(Renderer& r, const World& world, const Cell& c, bool floor, bool ceil, bool side, const Biome& b,
    uint32_t h, uint32_t pick, float cx, float sway, bool flip, Color far, Color near);
void crystalBackWall(Renderer& r, const Cell& c, bool floor, bool ceil, const Biome& b, uint32_t h, uint32_t pick,
    float cx, Color far);
void fensBackWall(Renderer& r, const Cell& c, bool floor, bool ceil, const Biome& b, uint32_t h, uint32_t pick,
    float cx, float sway, bool flip, Color far, Color near);
void skyBackWall(Renderer& r, const Cell& c, bool floor, bool ceil, uint32_t pick, float cx, float sway,
    bool flip, Color far, Color near);
void cisternBackWall(Renderer& r, const Cell& c, bool ceil, const Biome& b, uint32_t pick, float cx, float sway,
    bool flip, Color far, Color near);
void forgeBackWall(Renderer& r, const Cell& c, const Breeze& wind, bool ceil, const Biome& b, uint32_t h,
    uint32_t pick, float cx, float sway, Color far, Color near);
void heartBackWall(Renderer& r, const Cell& c, bool floor, bool ceil, uint32_t pick, float cx, float sway, bool flip,
    Color far, Color near);
void backWall(Renderer& r, const World& world, const Cell& c, const Breeze& wind);
void mossFloor(Renderer& r, const Cell& c, const Breeze& wind, bool roomy);
void fensFloor(Renderer& r, const Cell& c, const Breeze& wind, bool roomy);
void skyFloor(Renderer& r, const Cell& c, const Breeze& wind);
void cisternFloor(Renderer& r, const Cell& c, const Breeze& wind);
void crystalFloor(Renderer& r, const Cell& c, const Breeze& wind, bool roomy);
void forgeFloor(Renderer& r, const Cell& c, const Breeze& wind);
void heartFloor(Renderer& r, const Cell& c, const Breeze& wind);
// Vines, roots, chains and drips from the underside of rock.
void mossCeiling(Renderer& r, const Cell& c, const Breeze& wind, const Biome& b, uint32_t h, float x, float top,
    int room);
void crystalCeiling(Renderer& r, const World& world, const Cell& c, const Breeze& wind, const Biome& b, uint32_t h,
    float x, float top);
void fensCeiling(Renderer& r, const Breeze& wind, const Biome& b, uint32_t h, float x, float top, int room);
void skyCeiling(Renderer& r, const Breeze& wind, const Biome& b, uint32_t h, float x, float top, int room);
void cisternCeiling(Renderer& r, const World& world, const Cell& c, const Breeze& wind, const Biome& b, uint32_t h,
    float x, float top);
void forgeCeiling(Renderer& r, const Breeze& wind, const Biome& b, uint32_t h, float x, float top, int room);
void heartCeiling(Renderer& r, const Breeze& wind, const Biome& b, uint32_t h, float x, float top);
void ceiling(Renderer& r, const World& world, const Cell& c, const Breeze& wind);
// Creepers, shelves and cracks on a face; `way` is -1 for rock to the left.
void mossWallGrowth(Renderer& r, const Cell& c, const Breeze& wind, float way, const Biome& b, uint32_t h,
    float face, float y);
void fensWallGrowth(Renderer& r, float way, const Biome& b, uint32_t h, float face, float y);
void skyWallGrowth(Renderer& r, const Cell& c, const Breeze& wind, float way, const Biome& b, uint32_t h, float face);
void cisternWallGrowth(Renderer& r, const Cell& c, float way, const Biome& b, uint32_t h, float face);
void crystalWallGrowth(Renderer& r, float way, const Biome& b, uint32_t h, float face, float y);
void forgeWallGrowth(Renderer& r, const Breeze& wind, float way, const Biome& b, uint32_t h, float face, float y);
void heartWallGrowth(Renderer& r, float way, const Biome& b, uint32_t h, float face, float y);
void wall(Renderer& r, const Cell& c, const Breeze& wind, float way);
// Lava in the forge; elsewhere something sharp that belongs there.
void forgeHazard(Renderer& r, const Cell& c, float time, float foot);
void crystalHazard(Renderer& r, const Cell& c, float foot);
void hazardBed(Renderer& r, const Cell& c, float time);
// A tiled strip from `top` down to `bottom`; the last piece is cut to length.
void strip(Renderer& r, Sprite s, float x, float top, float bottom, float w, float repeat, bool flip,
           Color a, Color b);
// One cord holding up a ledge, made of whatever this depth provides: braided
// vine, beaded silk, iron chain or sinew.
void mossCord(Renderer& r, float x, float top, float bottom, bool fromRock, uint32_t h, const Biome& b,
    const Strand& line);
void crystalCord(Renderer& r, float x, float top, float bottom, bool fromRock, float time, const Biome& b,
    const Strand& line);
void forgeCord(Renderer& r, float x, float top, float bottom, bool fromRock, const Biome& b);
// Nothing floats. A ledge that touches no rock hangs by its ends from the
// ceiling, or from the ledge above, so a ladder reads as one slung structure.
void suspendLedges(Renderer& r, const World& world, int x0, int y0, int x1, int y1, float time);
// Something vast behind a great cavern, to know the place by.
void mossLandmark(Renderer& r, const Biome& b, Color far, Color body, Color lit, float sway, const Slab& slab,
    const Above& at);
void fensLandmark(Renderer& r, float time, const Biome& b, Color far, Color body, const Slab& slab, const Above& at);
void skyLandmark(Renderer& r, float time, const Biome& b, Vec2 foot, Color far, Color body, const Slab& slab,
    const Above& at);
void cisternLandmark(Renderer& r, float time, const Biome& b, Color far, Color body, Color lit, const Slab& slab,
    const Above& at);
void crystalLandmark(Renderer& r, float time, const Biome& b, Color body, Color lit, const Above& at);
void forgeLandmark(Renderer& r, float time, const Biome& b, Vec2 foot, Color far, Color body, Color lit,
    const Slab& slab, const Above& at);
void landmark(Renderer& r, const Site& s, float time);
// The furthest rock, mist, and what each depth of the mountain keeps out there.
void fensScenery(Renderer& r, const Biome& b, const Toward& toward, Vec2 mid);
void skyScenery(Renderer& r, Vec2 camera, float time, const Biome& b, const Toward& toward, Vec2 mid);
void cisternScenery(Renderer& r, Vec2 camera, float time, const Biome& b, const Toward& toward);
void mossScenery(Renderer& r, Vec2 camera, float time, const Biome& b, const Toward& toward, Vec2 mid);
void crystalScenery(Renderer& r, float time, const Biome& b, const Toward& toward, Vec2 mid);
void forgeScenery(Renderer& r, float k, float time, const Biome& b, const Toward& toward, Vec2 mid);
void heartScenery(Renderer& r, float k, float time, const Biome& b, const Toward& toward, Vec2 mid);
// Dust, pollen, rain, sparks and snow.
void mossWeather(Renderer& r, float k, float time, const Biome& b, const Drift& place);
void crystalWeather(Renderer& r, float k, float time, const Biome& b, const Drift& place);
void forgeWeather(Renderer& r, float k, float time, const Biome& b, const Drift& place);
void fensWeather(Renderer& r, float k, float time, const Biome& b, const Drift& place);
void skyWeather(Renderer& r, float k, float time, const Drift& place);
void cisternWeather(Renderer& r, float k, float time, const Biome& b, const Drift& place);
void heartWeather(Renderer& r, float k, float time, const Biome& b, const Drift& place);

}  // namespace ember::cave
