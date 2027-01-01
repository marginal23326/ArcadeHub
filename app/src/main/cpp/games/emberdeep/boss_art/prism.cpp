// Prism Warden: a geode split down the middle around one great eye. Crystal
// teeth line the split, long jointed hands hang beside it, faces surface in its
// sides, and below it swings a cocoon with a stolen flame still alight inside.
#include "games/emberdeep/boss_art/common.h"

namespace ember::guardians {
namespace {

constexpr uint32_t kPale = 0xE6E9FF, kLit = 0x8A8CE0, kMid = 0x433C8E, kDeep = 0x261E5C, kShade = 0x120B2E,
                   kVoid = 0x07030F, kViolet = 0xB45CE0, kRose = 0xE24BD0, kAqua = 0x8FF3FF;

// 0 to 1, the same for the same `n`.
float chance(int n) {
    const float v = std::sin(n * 91.7f + 13.1f) * 43758.5453f;
    return v - std::floor(v);
}

// Still, then a sudden jerk: how its fingers and pupil move.
float twitch(float time, int which) {
    const float t = time * 5.0f + which * 7.31f;
    const int beat = static_cast<int>(t);
    const float now = chance(beat * 31 + which), was = chance((beat - 1) * 31 + which);
    return lerp(was, now, saturate((t - beat) * 5.0f)) * 2.0f - 1.0f;
}

// A tapering splinter from `a` to its point at `b`.
void spike(Renderer& r, Vec2 a, Vec2 b, float width, Color light, Color dark, bool ink = true) {
    const Vec2 along = b - a, n = normalize(Vec2{-along.y, along.x});
    const Vec2 belly = a + along * 0.3f;
    const Vec2 whole[4] = {a, belly + n * width, b, belly - n * width};
    if (ink) shape(r, whole, 4, dark);
    else r.polygon(whole, 4, dark);
    r.triangle(a, belly + n * width, b, light);
}

}  // namespace

void prism(Renderer& r, const Boss& b, Vec2 c, float R, Vec2 look, float floor, float time, Tint tint, bool mirage) {
    const float intro = b.state == 0 && !b.beaten() ? saturate(1.0f - b.timer / 1.8f) : 1.0f;
    const float dying = saturate(b.fall / Boss::kBurst);
    const float gape = std::max(b.gape, dying);
    const float splay = b.splay;
    const float wild = b.phase * 0.5f;  // how far gone it is
    const float aside = mirage ? -1.0f : 1.0f;  // a reflection is the wrong way round
    const float assembled = easeOutCubic(saturate(intro / 0.75f));
    const Color pale = tint(kPale), lit = tint(b.phase == 2 ? 0xB274D8 : kLit),
                mid = tint(b.phase == 2 ? 0x5E2878 : kMid), deep = tint(b.phase == 2 ? 0x331248 : kDeep),
                shade = tint(kShade);
    R *= 1.12f;
    c.y += std::sin(time * 1.6f) * 6.0f;
    const float breath = 0.5f + 0.5f * std::sin(time * 2.1f);

    // Everything leans together, and arrives in pieces at the start.
    const float tilt = b.lean * 0.22f + std::sin(time * 0.7f) * 0.025f;
    const float cs = std::cos(tilt), sn = std::sin(tilt);
    auto at = [&](float x, float y) {
        x *= aside * R;
        y *= R;
        return c + Vec2{x * cs - y * sn, x * sn + y * cs};
    };
    auto flung = [&](int piece) { return fromAngle(piece * 2.39996f) * ((1.0f - assembled) * R * 5.5f); };

    // The air around it goes dark, and something is written there.
    r.glow(c, R * 3.6f, rgb(0x05020F).alpha(0.8f * intro));
    r.glow(c, R * 2.3f, tint(b.phase == 2 ? kRose : kViolet).alpha((0.2f + 0.08f * breath) * intro));
    for (int i = 0; i < 3; ++i) {  // a broken halo
        const float turn = time * (i % 2 ? -0.22f : 0.3f) + i * 2.2f;
        r.arc(c, R * (2.25f + 0.17f * i), 3.0f, turn, 1.1f - 0.2f * i, lit.alpha(0.75f * intro), true);
    }
    for (int i = 0; i < 18; ++i) {  // its letters, a few alight at a time
        const float a = i * kTau / 18 - time * 0.12f;
        const Vec2 p = c + fromAngle(a) * (R * 2.42f), out = fromAngle(a), side{-out.y, out.x};
        const float awake = saturate(std::sin(time * 1.3f + i * 2.4f) * 1.6f - 0.4f);
        const Color ink = tint(kAqua).alpha((0.3f + 0.7f * awake) * intro);
        r.line(p - out * (R * 0.09f), p + out * (R * 0.09f), 3.0f, ink);
        r.line(p + out * (R * (chance(i) - 0.5f) * 0.14f), p + side * (R * 0.08f * (i % 2 ? 1.0f : -1.0f)), 3.0f, ink);
    }

    // Chips of itself circling: those behind now, those before at the end.
    auto orbit = [&](bool front) {
        for (int i = 0; i < 9; ++i) {
            const float a = time * (0.55f + 0.25f * wild) + i * kTau / 9;
            const float near = std::sin(a);
            if ((near > 0.0f) != front) continue;
            const Vec2 p = at(std::cos(a) * (2.25f + 0.25f * chance(i)), near * 0.5f + 0.45f + (chance(i + 9) - 0.5f) * 0.4f) +
                           flung(i + 20);
            const float size = R * (0.2f + 0.14f * chance(i + 3)) * (1.0f + near * 0.3f);
            shard(r, p, a * 1.7f + i, size * 1.8f, size * 0.32f, front ? lit : mid, front ? deep : shade);
        }
    };
    if (b.stagger <= 0.0f) orbit(false);

    // The crown: uneven spires, two of them watching.
    static constexpr float kCrown[8][3] = {// angle from upright, length, width
                                           {-1.38f, 0.75f, 0.12f}, {-0.98f, 1.35f, 0.17f}, {-0.6f, 0.9f, 0.13f},
                                           {-0.24f, 1.7f, 0.2f},   {0.18f, 1.1f, 0.15f},   {0.52f, 1.5f, 0.17f},
                                           {0.92f, 0.8f, 0.12f},   {1.3f, 1.15f, 0.13f}};
    for (int i = 0; i < 8; ++i) {
        const float a = kCrown[i][0] * (1.0f + 0.12f * gape) + twitch(time * 0.4f, i) * 0.025f;
        static constexpr int kSnaps[8] = {0, 5, 2, 9, 4, 9, 1, 3};  // the order they break off
        const bool snapped = kSnaps[i] < static_cast<int>(b.wear() * 6.6f);
        const float len = kCrown[i][1] * (1.0f + 0.12f * std::max(splay, 0.0f)) * (snapped ? 0.15f : 1.0f);
        const Vec2 base = at(std::sin(a) * 0.55f, -std::cos(a) * 0.75f - 0.15f);
        const Vec2 tip = at(std::sin(a) * (0.6f + len), -std::cos(a) * (0.8f + len) - 0.15f);
        const Vec2 off = flung(i);
        spike(r, base + off, tip + off, R * kCrown[i][2], i % 3 ? mid : lit, deep);
        r.line(lerp(base, tip, 0.15f) + off, lerp(base, tip, 0.85f) + off, 2.5f, pale.alpha(0.7f));
        if (i == 3 || i == 5) {
            const Vec2 eye = lerp(base, tip, 0.42f) + off;
            const float open = std::fmod(time + i * 1.7f, 5.3f) < 0.16f ? 0.1f : 1.0f;
            r.ellipse(eye, R * 0.085f, R * 0.055f * open, kInk, a * aside);
            r.ellipse(eye, R * 0.065f, R * 0.038f * open, pale, a * aside);
            r.ellipse(eye + look * (R * 0.025f), R * 0.018f, R * 0.035f * open, tint(kRose));
        }
    }

    // Long jointed arms, ending in talons that never quite keep still.
    const float grown = saturate((intro - 0.5f) / 0.4f);
    for (const float s : {-1.0f, 1.0f}) {
        const int which = s * aside > 0.0f ? 1 : 0;
        const float up = std::max(splay, 0.0f), clasp = std::max(-splay, 0.0f);
        const float bob = std::sin(time * 1.5f + s * 1.9f) * 0.12f;
        const float wx = s * (2.05f + 0.3f * up - 0.9f * clasp) + twitch(time * 0.6f, which + 20) * 0.04f;
        const float wy = 0.2f + bob - 1.05f * up + 0.45f * clasp + (b.stagger > 0.0f ? 1.3f : 0.0f);
        const Vec2 shoulder = at(s * 0.82f, -0.3f);
        const Vec2 wrist = lerp(shoulder, at(wx, wy), grown);
        const Vec2 elbow = lerp(shoulder, at(s * (1.85f - 0.3f * clasp), -0.95f - 0.35f * up + bob), grown);
        auto bone = [&](Vec2 from, Vec2 to, float width) {
            const Vec2 a = lerp(from, to, 0.08f), z = lerp(from, to, 0.92f);
            const Vec2 along = z - a, n = normalize(Vec2{-along.y, along.x}) * width;
            const Vec2 piece[6] = {a, a + along * 0.2f + n, a + along * 0.75f + n * 0.55f, z,
                                   a + along * 0.75f - n * 0.55f, a + along * 0.2f - n};
            shape(r, piece, 6, deep);
            r.triangle(a, a + along * 0.2f + n, z, mid);
            r.line(a, z, 2.5f, lit.alpha(0.8f));
        };
        bone(shoulder, elbow, R * 0.17f);
        bone(elbow, wrist, R * 0.14f);
        for (const Vec2 joint : {elbow, wrist}) {  // held by nothing but light
            r.glow(joint, R * 0.34f, tint(kViolet).alpha(0.75f));
            r.ellipse(joint, R * 0.07f, R * 0.07f, pale);
        }
        const float whole = b.talons[which] * grown;
        for (int k = 0; k < 4; ++k) {
            if (b.phase == 2 && which == 1 && (k == 0 || k == 3)) continue;  // a hand half broken away
            const float spread = (k - 1.5f) * (0.42f + 0.22f * up - 0.18f * clasp);
            const float jerk = twitch(time, which * 4 + k) * (0.14f + 0.1f * wild);
            const float a = kPi * 0.5f - s * aside * (0.15f + 0.9f * clasp) + spread + jerk + tilt;
            Vec2 knuckle = wrist + fromAngle(a) * (R * (0.6f - 0.05f * std::fabs(k - 1.5f)));
            const float curl = s * aside * (0.65f + 0.25f * std::sin(time * 2.3f + k + s) - 0.45f * up);
            Vec2 tip = knuckle + fromAngle(a + curl) * (R * 1.05f * whole);
            knuckle.y = std::min(knuckle.y, floor - 10.0f);  // they scrape, not sink
            tip.y = std::min(tip.y, floor - 2.0f);
            r.line(wrist, knuckle, R * 0.13f + 7.0f, kInk);
            r.line(wrist, knuckle, R * 0.13f, mid);
            if (whole > 0.05f) spike(r, knuckle, tip, R * 0.095f, pale, lit);
            r.ellipse(knuckle, R * 0.075f, R * 0.075f, lit);
        }
    }

    // Beneath: vertebrae of crystal, and the cocoon.
    const float sway = std::sin(time * 1.25f) * 0.16f - b.lean * 0.45f;
    for (int i = 0; i < 3; ++i) {
        Vec2 p = at(sway * i * 0.2f, 1.42f + i * 0.17f) + flung(i + 11);
        p.y = std::min(p.y, floor - R * 0.14f);
        const float w = R * (0.2f - 0.04f * i);
        const Vec2 bit[4] = {p + Vec2{-w, -w * 0.2f}, p + Vec2{0.0f, -w * 0.5f}, p + Vec2{w, -w * 0.2f}, p + Vec2{0.0f, w * 0.7f}};
        shape(r, bit, 4, i % 2 ? deep : mid);
    }
    {
        Vec2 p = at(sway, 2.12f) + flung(14);
        const float lowest = floor - R * 0.54f;
        if (p.y > lowest) {  // too low to hang: it is dragged behind
            p.x -= b.lean * (p.y - lowest);
            p.y = lowest;
        }
        // Two beats and a rest. Only the true Warden's heart is warm.
        const float t = std::fmod(time * (1.0f + wild), 1.4f);
        const float beat = mirage ? 0.0f : std::exp(-t * 11.0f) + (t > 0.25f ? std::exp(-(t - 0.25f) * 11.0f) : 0.0f);
        const Color warm = mirage ? tint(0x39407A) : rgb(0xFF9A3C);
        if (!mirage) r.glow(p, R * (0.95f + 0.35f * beat), warm.alpha(0.6f + 0.3f * beat));
        Vec2 husk[6];
        static constexpr float kCocoon[6][2] = {{0.0f, -0.46f}, {0.3f, -0.18f}, {0.25f, 0.24f},
                                                {0.0f, 0.52f},  {-0.25f, 0.24f}, {-0.3f, -0.18f}};
        for (int i = 0; i < 6; ++i) husk[i] = p + Vec2{kCocoon[i][0], kCocoon[i][1]} * R;
        shape(r, husk, 6, mirage ? shade : tint(0x7A3F6C));
        if (!mirage) {
            drawFlame(r, p + Vec2{0.0f, R * 0.2f}, R * (0.24f + 0.04f * beat), time, kFire, kFireHot);
        }
        // Someone small is curled up in there with it.
        const Color body = rgb(0x12061C).alpha(0.88f);
        r.ellipse(p + Vec2{-R * 0.04f, -R * 0.12f}, R * 0.09f, R * 0.09f, body);
        r.line(p + Vec2{0.0f, -R * 0.03f}, p + Vec2{R * 0.1f, R * 0.14f}, R * 0.13f, body);
        r.line(p + Vec2{R * 0.1f, R * 0.14f}, p + Vec2{-R * 0.08f, R * 0.2f}, R * 0.07f, body);
        r.line(p + Vec2{-R * 0.08f, R * 0.2f}, p + Vec2{R * 0.02f, R * 0.31f}, R * 0.05f, body);
        r.triangle(husk[0], husk[5], husk[4], pale.alpha(0.22f));
        trace(r, husk, 6, 2.5f, pale.alpha(0.65f));
    }

    // The hollow between the halves.
    const float open = 0.07f + 0.5f * gape + 0.025f * breath * (1.0f - gape);
    const Vec2 hollow[6] = {at(0.0f, -1.22f),         at(open + 0.3f, -0.62f), at(open + 0.34f, 0.35f),
                            at(0.0f, 1.3f),           at(-open - 0.34f, 0.35f), at(-open - 0.3f, -0.62f)};
    r.polygon(hollow, 6, rgb(kVoid).alpha(assembled));

    // The eye inside it.
    const float wake = saturate((intro - 0.72f) / 0.12f);
    const bool blinking = gape < 0.5f && std::fmod(time + (mirage ? 1.9f : 0.0f), 4.3f) < 0.14f;
    const float lid = b.stagger > 0.0f && !mirage ? 0.4f + 0.12f * std::sin(time * 13.0f)  // dazed
                                                  : wake * (blinking ? 0.06f : 1.0f - 0.55f * std::max(-splay, 0.0f));
    const Vec2 eye = at(0.0f, -0.08f);
    const float wide = R * (0.36f + 0.24f * gape), high = R * (0.56f + 0.14f * gape) * lid;
    r.glow(eye, R * 1.25f, tint(kRose).alpha((0.3f + 0.35f * gape) * wake));
    r.ellipse(eye, wide, high, tint(0xCFC4EE), tilt);
    r.ellipse(eye, wide * 0.86f, high * 0.86f, tint(0xF1ECFF), tilt);
    for (int i = 0; i < 9; ++i) {  // bloodshot, in violet
        const float a = i * kTau / 9 + chance(i);
        const Vec2 rim{std::cos(a) * wide * 0.94f, std::sin(a) * high * 0.94f};
        const Vec2 kink{std::cos(a + 0.35f) * wide * 0.68f, std::sin(a + 0.35f) * high * 0.68f};
        r.line(eye + rim, eye + kink, 2.5f, tint(0xA0409C));
        r.line(eye + kink, eye + kink * 0.7f, 1.8f, tint(0xA0409C).alpha(0.7f));
    }
    // A reflection looks anywhere but at you.
    const Vec2 gaze = mirage ? Vec2{-look.x, -0.6f} : look;
    const Vec2 dart{twitch(time, 40) * R * 0.035f * (1.0f + dying * 4.0f), twitch(time, 41) * R * 0.025f};
    const Vec2 iris = eye + Vec2{gaze.x * wide * 0.28f, gaze.y * high * 0.22f} + dart;
    const float ir = R * 0.3f, squash = std::min(1.0f, high / (ir * 1.1f));
    r.ellipse(iris, ir * 1.08f, ir * 1.08f * squash, kInk);
    r.ellipse(iris, ir, ir * squash, tint(b.phase == 2 || b.state == 2 ? kRose : 0x5A3FD8));
    for (int i = 0; i < 14; ++i) {
        const Vec2 d = fromAngle(i * kTau / 14 + time * 0.4f);
        r.line(iris + Vec2{d.x, d.y * squash} * (ir * 0.4f), iris + Vec2{d.x, d.y * squash} * (ir * 0.92f), 2.5f,
               tint(kAqua).alpha(0.75f));
    }
    const float thin = lerp(1.0f, 0.45f, gape);
    auto pupil = [&](Vec2 p, float size) {
        const float w = R * 0.085f * size * thin, h = R * 0.25f * size * squash;
        r.quad(p + Vec2{0.0f, -h}, p + Vec2{w, 0.0f}, p + Vec2{0.0f, h}, p + Vec2{-w, 0.0f}, rgb(kVoid));
    };
    if (b.phase == 2) {  // badly hurt, there are three of them
        for (int i = 0; i < 3; ++i) {
            const Vec2 d = fromAngle(time * 1.9f + i * kTau / 3) * (ir * 0.5f);
            pupil(iris + Vec2{d.x, d.y * squash}, 0.62f);
        }
    } else {
        pupil(iris, 1.0f);
    }
    r.ellipse(iris + Vec2{-ir * 0.45f, -ir * 0.45f * squash}, ir * 0.16f, ir * 0.16f * squash, kWhite);

    // The two halves of the husk, hinged at the foot.
    static constexpr float kOuter[9][2] = {{0.04f, -1.28f}, {0.3f, -1.6f},  {0.52f, -1.02f}, {1.04f, -0.7f},
                                           {0.86f, -0.24f}, {1.14f, 0.22f}, {0.7f, 0.54f},   {0.68f, 1.08f},
                                           {0.05f, 1.46f}};
    static constexpr float kSeam[10][2] = {{0.04f, -1.28f}, {0.02f, -0.96f}, {0.13f, -0.68f}, {0.0f, -0.42f},
                                           {0.15f, -0.14f}, {0.01f, 0.12f},  {0.14f, 0.4f},   {0.0f, 0.66f},
                                           {0.1f, 0.94f},   {0.05f, 1.46f}};
    for (const float s : {-1.0f, 1.0f}) {
        const float swing = s * gape * 0.17f;
        const Vec2 off = flung(s > 0.0f ? 31 : 34);
        auto half = [&](float x, float y) {
            const float dy = y - 1.45f, co = std::cos(swing), si = std::sin(swing);
            const float sx = s * x;
            return at(sx * co - dy * si + s * open, sx * si + dy * co + 1.45f) + off;
        };
        Vec2 edge[17];
        int n = 0;
        for (const auto& p : kOuter) edge[n++] = half(p[0], p[1]);
        for (int i = 8; i >= 1; --i) edge[n++] = half(kSeam[i][0], kSeam[i][1]);
        const Vec2 hub = half(0.48f, -0.02f);
        trace(r, edge, n, kLine * 2.2f, kInk);
        for (int i = 0; i < n; ++i) {  // facets, lit from the upper left
            const Vec2 p = edge[i], q = edge[(i + 1) % n];
            const Vec2 facing = normalize((p + q) * 0.5f - hub);
            const float light = saturate(0.48f - 0.32f * facing.x - 0.38f * facing.y + (chance(i + (s > 0 ? 50 : 0)) - 0.5f) * 0.35f);
            r.triangle(hub, p, q, light > 0.5f ? mix(mid, lit, (light - 0.5f) * 2.0f) : mix(shade, mid, light * 2.0f));
        }
        for (int i = 0; i < 9; ++i) r.line(hub, edge[i], 2.0f, pale.alpha(i % 2 ? 0.22f : 0.5f));
        trace(r, edge, 9, 3.0f, pale.alpha(0.8f), false);

        // Faces that come up through the stone, and sink again.
        static constexpr float kFaces[3][3] = {{-1.0f, 0.66f, -0.52f}, {1.0f, 0.72f, 0.2f}, {-1.0f, 0.45f, 0.6f}};
        for (int i = 0; i < 3; ++i) {
            if (kFaces[i][0] != s) continue;
            const float seen = saturate(std::sin(time * 0.8f + i * 2.1f) * 1.8f - 0.5f + wild * 0.6f + dying) * intro;
            if (seen <= 0.0f) continue;
            const float x = kFaces[i][1], y = kFaces[i][2], scream = 0.4f + 0.6f * seen;
            r.ellipse(half(x, y), R * 0.15f, R * 0.2f, pale.alpha(0.5f * seen), swing * aside);
            const Color hole = rgb(kShade).alpha(0.9f * seen);
            r.ellipse(half(x - 0.06f, y - 0.05f), R * 0.038f, R * 0.048f, hole);
            r.ellipse(half(x + 0.06f, y - 0.05f), R * 0.038f, R * 0.048f, hole);
            r.ellipse(half(x, y + 0.085f), R * 0.036f, R * 0.08f * scream, hole);
        }
        // Lesser eyes, more of them open the worse it is hurt.
        static constexpr float kEyes[2][3][2] = {{{0.78f, -0.5f}, {0.36f, 0.94f}, {0.34f, -1.02f}},
                                                 {{0.86f, 0.22f}, {0.4f, -0.74f}, {0.5f, 0.52f}}};
        const int awake = 1 + b.phase;
        for (int i = 0; i < awake && intro >= 1.0f; ++i) {
            const Vec2 p = half(kEyes[s > 0][i][0], kEyes[s > 0][i][1]);
            const float shut = std::fmod(time * 0.9f + chance(i * 3 + (s > 0)) * 7.0f, 3.7f) < 0.15f ? 0.1f : 1.0f;
            const float size = R * (0.13f - 0.015f * i);
            r.ellipse(p, size * 1.35f, size * 0.95f, kInk, swing);
            r.ellipse(p, size, size * 0.66f * shut, pale, swing);
            r.ellipse(p + gaze * (size * 0.4f), size * 0.4f, size * 0.55f * shut, tint(kRose));
            r.ellipse(p + gaze * (size * 0.4f), size * 0.12f, size * 0.45f * shut, kInk);
        }
        // Teeth along the split, those of one side fitting between the other's.
        for (int i = s > 0 ? 1 : 2; i < 9; i += 2) {
            const float y0 = (kSeam[i - 1][1] + kSeam[i][1]) * 0.5f, y1 = (kSeam[i][1] + kSeam[i + 1][1]) * 0.5f;
            const float long_ = 0.12f + 0.2f * gape + 0.06f * chance(i);
            const Vec2 root0 = half(kSeam[i][0] + 0.07f, y0), root1 = half(kSeam[i][0] + 0.07f, y1);
            const Vec2 tip = half(kSeam[i][0] - long_, kSeam[i][1] + 0.07f);
            const Vec2 fang[3] = {root0, tip, root1};
            shape(r, fang, 3, tint(0xB7B4D8));
            r.triangle(root0, tip, lerp(root0, root1, 0.5f), pale);
        }
        // Every blow leaves a mark, and they add up.
        for (int i = s > 0.0f ? 0 : 1; i < static_cast<int>(b.wear() * 14.0f); i += 2) {
            static constexpr float kMark[7][2] = {{0.62f, -0.8f}, {0.55f, 0.72f}, {0.85f, 0.0f}, {0.3f, -1.05f},
                                                  {0.62f, 0.36f}, {0.3f, 0.75f}, {0.75f, -0.45f}};
            const float x = kMark[i / 2][0], y = kMark[i / 2][1];
            const Vec2 mark[4] = {half(x, y), half(x - 0.14f, y + 0.08f), half(x - 0.1f, y + 0.22f), half(x - 0.24f, y + 0.3f)};
            trace(r, mark, 4, 7.0f, kInk, false);
            trace(r, mark, 4, 2.5f, kWhite, false);
        }
        // Cracks with the light getting out.
        if (b.phase > 0 || dying > 0.0f) {
            const Vec2 rift[5] = {half(0.16f, -0.5f), half(0.4f, -0.34f), half(0.45f, -0.06f), half(0.72f, 0.06f),
                                  half(0.84f, 0.34f)};
            const int count = b.phase > 1 || dying > 0.0f ? 5 : 3;
            r.glow(rift[2], R * 0.5f, tint(kRose).alpha(0.4f + 0.2f * breath));
            trace(r, rift, count, 6.0f, tint(kRose), false);
            trace(r, rift, count, 2.0f, kWhite, false);
        }
    }

    // Light leaking from the split while it is shut.
    r.light(eye, R * 0.22f, R * 1.35f, tint(kRose).alpha((0.22f + 0.14f * breath) * (1.0f - gape) * wake));
    if (b.stagger <= 0.0f) orbit(true);

    // Dust of glass sifting off it.
    for (int i = 0; i < 12; ++i) {
        const float t = std::fmod(time * (0.35f + 0.2f * chance(i)) + chance(i + 70), 1.0f);
        const Vec2 p = at((chance(i + 5) - 0.5f) * 3.2f, -0.6f + t * 2.6f);
        const float size = 5.0f * (1.0f - t) * intro;
        r.quad(p + Vec2{0.0f, -size * 1.8f}, p + Vec2{size * 0.5f, 0.0f}, p + Vec2{0.0f, size * 1.8f},
               p + Vec2{-size * 0.5f, 0.0f}, (i % 3 ? tint(kLit) : tint(kAqua)).alpha(0.8f * (1.0f - t)));
    }
    if (mirage) {  // a pane of glass, not quite clean
        for (int i = 0; i < 3; ++i) {
            const float y = -1.0f + std::fmod(time * 0.9f + i * 0.9f, 2.6f);
            r.line(at(-1.25f, y), at(1.25f, y - 0.3f), 3.0f, pale.alpha(0.3f));
        }
    }
}

}  // namespace ember::guardians
