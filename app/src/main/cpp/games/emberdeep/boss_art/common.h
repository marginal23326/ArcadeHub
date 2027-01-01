// Drawing helpers the guardians share. Shapes are inked (a dark copy a little
// larger underneath) and lit from the upper left.
#pragma once

#include <algorithm>
#include <cmath>
#include "games/emberdeep/ember_art.h"

namespace ember::guardians {

constexpr Color kInk = rgb(0x140C18);
constexpr Color kWhite = rgb(0xFFFFFF);
constexpr Color kBone = rgb(0xFFF0D2);
constexpr Color kFire = rgb(0xFF7A45);
constexpr Color kFireHot = rgb(0xFFD36B);
constexpr float kLine = 5.0f;  // ink width

// How a hit or a frost shows on a guardian's colours.
struct Tint {
    bool flash, slow;
    float strength = 0.7f;  // how far a hit bleaches
    Color glare = kWhite;
    Color operator()(uint32_t hex) const {
        const Color c = rgb(hex);
        if (flash) return mix(c, glare, strength);
        return slow ? mix(c, rgb(0x9FE3FF), 0.35f) : c;
    }
};

// A convex polygon with an ink outline.
inline void shape(Renderer& r, const Vec2* points, int count, Color fill) {
    Vec2 middle{}, out[16];
    for (int i = 0; i < count; ++i) middle = middle + points[i] * (1.0f / count);
    for (int i = 0; i < count; ++i) out[i] = points[i] + normalize(points[i] - middle) * kLine;
    r.polygon(out, count, kInk);
    r.polygon(points, count, fill);
}

inline void disc(Renderer& r, Vec2 c, float rx, float ry, Color fill, float angle = 0.0f) {
    r.ellipse(c, rx + kLine, ry + kLine, kInk, angle);
    r.ellipse(c, rx, ry, fill, angle);
}

// A tapering curve from `a` to `c`, bent toward `b`.
inline void tendril(Renderer& r, Vec2 a, Vec2 b, Vec2 c, float from, float to, Color fill) {
    constexpr int kSteps = 9;
    for (const bool ink : {true, false}) {
        Vec2 last = a;
        for (int i = 1; i <= kSteps; ++i) {
            const float t = static_cast<float>(i) / kSteps;
            const Vec2 next = lerp(lerp(a, b, t), lerp(b, c, t), t);
            r.line(last, next, lerp(from, to, t) + (ink ? kLine * 2.0f : 0.0f), ink ? kInk : fill);
            last = next;
        }
    }
}

// A pointed leaf or petal growing from `base`.
inline void petal(Renderer& r, Vec2 base, float angle, float length_, float width, Color fill, Color vein) {
    const Vec2 along = fromAngle(angle), side{-along.y, along.x};
    auto at = [&](float t, float w) { return base + along * (length_ * t) + side * (width * w); };
    const Vec2 p[10] = {at(0.0f, 0.0f),  at(0.14f, 0.6f),  at(0.34f, 0.96f), at(0.55f, 0.95f), at(0.78f, 0.6f),
                        at(1.0f, 0.0f),  at(0.78f, -0.6f), at(0.55f, -0.95f), at(0.34f, -0.96f), at(0.14f, -0.6f)};
    shape(r, p, 10, fill);
    r.line(at(0.1f, 0.0f), at(0.72f, 0.0f), width * 0.14f, vein);
}

// A long crystal, one half lit and one in shadow.
inline void shard(Renderer& r, Vec2 c, float angle, float length_, float width, Color light, Color dark) {
    const Vec2 up = fromAngle(angle - kPi * 0.5f), side{-up.y, up.x};
    const Vec2 tip = c + up * (length_ * 0.5f), foot = c - up * (length_ * 0.5f);
    const Vec2 a = c + up * (length_ * 0.18f) - side * width, b = c + up * (length_ * 0.18f) + side * width;
    const Vec2 whole[4] = {tip, b, foot, a};
    shape(r, whole, 4, dark);
    const Vec2 lit[3] = {tip, foot, a};
    r.polygon(lit, 3, light);
}

// An eye narrowed in anger; `side` is which one, so the pair frowns inward.
inline void glare(Renderer& r, Vec2 c, float size, float side, Vec2 look, Color color) {
    r.glow(c, size * 3.0f, color.alpha(0.45f));
    disc(r, c, size * 1.25f, size * 0.78f, color, -side * 0.38f);
    r.ellipse(c + look * (size * 0.4f), size * 0.22f, size * 0.62f, kInk);
    r.ellipse(c + Vec2{-size * 0.45f, -size * 0.22f}, size * 0.18f, size * 0.18f, kWhite);
}

// An outline that need not be convex, as long as all of it can be seen from
// `middle`. It has no soft edge of its own, so callers ink or stroke around it.
inline void blob(Renderer& r, Vec2 middle, const Vec2* points, int count, Color inner, Color outer) {
    for (int i = 0; i < count; ++i) {
        const Vec2 next = points[(i + 1) % count];
        const Vec2 quad[4] = {middle, points[i], next, next};
        const Color colors[4] = {inner, outer, outer, outer};
        r.shadedQuad(quad, colors);
    }
}

inline void trace(Renderer& r, const Vec2* points, int count, float width, Color color, bool closed = true) {
    for (int i = 0; i + (closed ? 0 : 1) < count; ++i) r.line(points[i], points[(i + 1) % count], width, color);
}

// A curve from `a` to `c` bent toward `b`, thinning as it goes.
inline void curve(Renderer& r, Vec2 a, Vec2 b, Vec2 c, float from, float to, Color fill) {
    constexpr int kSteps = 8;
    Vec2 last = a;
    for (int i = 1; i <= kSteps; ++i) {
        const float t = static_cast<float>(i) / kSteps;
        const Vec2 next = lerp(lerp(a, b, t), lerp(b, c, t), t);
        r.line(last, next, lerp(from, to, t), fill);
        last = next;
    }
}

// A slit of an eye burning from `outer` down to `inner`.
inline void evilEye(Renderer& r, Vec2 outer, Vec2 inner, float open, Vec2 look, Color color, float glow) {
    const Vec2 middle = lerp(outer, inner, 0.5f), along = inner - outer;
    const float size = length(along);
    Vec2 up = normalize(Vec2{along.y, -along.x});
    if (up.y > 0.0f) up = up * -1.0f;
    r.glow(middle, size * 1.5f, color.alpha(glow * open));
    const Vec2 lid[4] = {outer, middle + up * (size * 0.2f * open), inner, middle - up * (size * 0.24f * open)};
    r.polygon(lid, 4, color);
    r.ellipse(middle + look * (size * 0.1f), size * 0.13f, size * 0.13f * open, rgb(0xFFF2D8));
}

// The iron hood: a candle snuffer big enough to put a life out. `c` is the
// boss's middle, so the hood sits above it; `tilt` turns it about its own.
inline void helm(Renderer& r, Vec2 c, float R, float tilt, Tint tint, float cracks, float time,
                 int wounds = 0) {
    const Vec2 pivot = c + Vec2{0.0f, -R * 1.3f};
    const float cs = std::cos(tilt), sn = std::sin(tilt);
    auto at = [&](float x, float y) {
        const Vec2 d{x * R, (y + 1.3f) * R};
        return pivot + Vec2{d.x * cs - d.y * sn, d.x * sn + d.y * cs};
    };
    const Color lit = tint(0x6E5A60), iron = tint(0x392A34), dim = tint(0x150D16), edge = tint(0xB98F62),
                ink = rgb(0x08040A);

    // Great horns, and the chains of the lanterns it has put out.
    for (const float side : {-1.0f, 1.0f}) {
        const Vec2 root = at(side * 0.38f, -1.62f), bend = at(side * 1.38f, -1.62f),
                   tip = at(side * 1.24f, -2.62f);
        if (wounds > 1 && side > 0.0f) {  // this horn is broken short
            const Vec2 stump = lerp(root, bend, 0.5f);
            r.line(root, stump, R * 0.3f + 8.0f, ink);
            r.line(root, stump, R * 0.3f, tint(0x2A1A30));
            const Vec2 split[3] = {stump + Vec2{0.0f, -R * 0.14f}, stump + Vec2{R * 0.2f, -R * 0.08f}, stump + Vec2{0.0f, R * 0.14f}};
            shape(r, split, 3, tint(0x8E7484));
            continue;
        }
        curve(r, root, bend, tip, R * 0.34f + 8.0f, 7.0f, ink);
        curve(r, root, bend, tip, R * 0.34f, 2.0f, tint(0x2A1A30));
        curve(r, root + Vec2{0.0f, -R * 0.08f}, bend + Vec2{-side * R * 0.08f, -R * 0.08f}, tip, R * 0.07f, 2.0f,
              tint(0x8E7484));
        for (int i = 1; i <= 3; ++i) {  // ridges
            const float t = i * 0.17f;
            const Vec2 p = lerp(lerp(root, bend, t), lerp(bend, tip, t), t);
            const Vec2 way = normalize(lerp(bend, tip, t) - lerp(root, bend, t));
            const Vec2 across{-way.y, way.x};
            r.line(p - across * (R * (0.18f - 0.03f * i)), p + across * (R * (0.18f - 0.03f * i)), 4.0f, ink);
        }
        const Vec2 hook = at(side * 1.24f, -1.74f);
        const float swing = std::sin(time * 1.7f + side) * R * 0.09f;
        Vec2 link = hook;
        const bool lost = wounds > 0 && side < 0.0f;  // its lantern torn away
        for (int i = 1; i <= (lost ? 2 : 5); ++i) {
            link = hook + Vec2{swing * i / 5.0f, i * R * 0.12f};
            r.ring(link, R * 0.05f, 3.5f, tint(0x76687A));
        }
        if (lost) continue;
        const Rect lamp{link.x - R * 0.11f, link.y + R * 0.05f, R * 0.22f, R * 0.25f};
        r.roundRect(lamp.inset(-4.0f), 10.0f, ink);
        r.roundRect(lamp, 7.0f, tint(0x5A4A52));
        r.roundRect(lamp.inset(6.0f), 4.0f, ink);
    }

    for (const float side : {-1.0f, 1.0f}) {  // prongs at the lip
        const Vec2 prong[3] = {at(side * 0.62f, -1.02f), at(side * 1.12f, -0.5f), at(side * 0.66f, -0.76f)};
        shape(r, prong, 3, dim);
        r.line(prong[0], prong[1], 3.0f, edge);
    }
    const Vec2 hood[12] = {at(-0.13f, -2.36f), at(0.13f, -2.36f), at(0.34f, -1.86f), at(0.54f, -1.34f),
                           at(0.80f, -0.78f),  at(0.52f, -0.74f), at(0.26f, -0.84f), at(0.0f, -0.72f),
                           at(-0.26f, -0.84f), at(-0.52f, -0.74f), at(-0.80f, -0.78f), at(-0.54f, -1.34f)};
    trace(r, hood, 12, 12.0f, ink);
    // Lit from the left, falling away into shadow on the right.
    const Vec2 left[7] = {at(-0.13f, -2.36f), at(0.0f, -2.36f), at(0.0f, -0.72f), at(-0.26f, -0.84f),
                          at(-0.52f, -0.74f), at(-0.80f, -0.78f), at(-0.54f, -1.34f)};
    const Vec2 right[7] = {at(0.0f, -2.36f), at(0.13f, -2.36f), at(0.54f, -1.34f), at(0.80f, -0.78f),
                           at(0.52f, -0.74f), at(0.26f, -0.84f), at(0.0f, -0.72f)};
    blob(r, at(-0.26f, -1.4f), left, 7, iron, lit);
    blob(r, at(0.24f, -1.4f), right, 7, iron, dim);
    trace(r, hood, 12, 4.0f, tint(0x7A6470));
    r.line(at(-0.15f, -2.3f), at(-0.74f, -0.86f), 5.0f, edge);
    r.line(at(-0.7f, -0.93f), at(0.0f, -0.87f), 7.0f, dim);
    r.line(at(0.0f, -0.87f), at(0.7f, -0.93f), 7.0f, dim);
    for (const float x : {-0.56f, -0.3f, 0.3f, 0.56f}) r.ellipse(at(x, -0.98f), R * 0.035f, R * 0.035f, edge);
    // The spike it hangs by.
    const Vec2 spike[3] = {at(-0.12f, -2.34f), at(0.04f, -2.82f), at(0.12f, -2.34f)};
    shape(r, spike, 3, iron);
    r.line(at(-0.06f, -2.4f), at(0.03f, -2.74f), 3.0f, edge);

    // Old blows.
    const Vec2 scar[4] = {at(0.2f, -2.0f), at(0.1f, -1.76f), at(0.24f, -1.58f), at(0.16f, -1.36f)};
    trace(r, scar, 4, 4.0f, ink, false);
    r.line(at(-0.44f, -1.38f), at(-0.3f, -1.56f), 4.0f, ink);
    if (cracks > 0.0f) {  // the fire it swallowed is breaking out
        const Vec2 rift[6] = {at(-0.36f, -1.28f), at(-0.22f, -1.44f), at(-0.3f, -1.62f),
                              at(-0.12f, -1.8f),  at(-0.16f, -2.0f),  at(-0.04f, -2.16f)};
        const Vec2 fork[4] = {at(0.4f, -1.28f), at(0.34f, -1.46f), at(0.46f, -1.52f), at(0.34f, -1.7f)};
        const Color heat = rgb(0xFF4A32), core = rgb(0xFFD36B);
        const float pulse = 0.75f + 0.25f * std::sin(time * 7.0f);
        r.glow(at(-0.22f, -1.62f), R * 0.5f, heat.alpha(0.55f * pulse * cracks));
        trace(r, rift, 6, 7.0f, heat, false);
        trace(r, rift, 6, 2.5f, core, false);
        trace(r, fork, 4, 5.0f, heat, false);
    }

    // The gash it watches through.
    const Vec2 slit[8] = {at(-0.58f, -1.31f), at(-0.22f, -1.17f), at(0.0f, -1.26f), at(0.22f, -1.17f),
                          at(0.58f, -1.31f),  at(0.44f, -0.99f),  at(0.0f, -1.04f), at(-0.44f, -0.99f)};
    blob(r, at(0.0f, -1.11f), slit, 8, ink, ink);
    trace(r, slit, 8, 4.0f, tint(0x120A10));
}

void bramble(Renderer& r, const Boss& b, Vec2 c, float R, Vec2 look, float time, Tint tint);
void prism(Renderer& r, const Boss& b, Vec2 c, float R, Vec2 look, float floor, float time, Tint tint,
           bool mirage);
void forge(Renderer& r, const Boss& b, Vec2 c, float R, Vec2 look, float time, Tint tint);
void gear(Renderer& r, Vec2 c, float radius, float angle, int teeth, Color fill, Color hub);
void forgeDebris(Renderer& r, Vec2 c, float angle, float size, int piece);
void snuffer(Renderer& r, const Boss& b, Vec2 c, Vec2 hero, float R, float floor, float time, Tint tint);
// A death's-head moth of the storm: eyes in its torn wings, a skull that splits.
void moth(Renderer& r, const Boss& b, Vec2 c, float R, Vec2 look, float time, Tint tint);
void body(Renderer& r, const Boss& b, Vec2 c, Vec2 hero, float floor, float time, Tint tint);
// Jaws and eyes out of the dark, closing on one spot.
void maw(Renderer& r, const Hazard& h, float time);

}  // namespace ember::guardians
