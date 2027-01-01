// Forge Colossus: a furnace that learned to hunger. A horned iron skull over a
// fanged maw with a heart in it, saws for shoulders, mortars on its back, one
// fist a hammer and the other a magnet claw.
#include "games/emberdeep/boss_art/common.h"

namespace ember::guardians {
namespace {

constexpr uint32_t kDark = 0x241720, kIron = 0x44303B, kPlate = 0x6A4C55, kLit = 0x9A7472, kGlint = 0xD3A690;
constexpr uint32_t kTooth = 0xF0DDB8, kSteel = 0xA79AA6;

// A thick jointed member from `a` to `b`, lit along its upper side.
void limb(Renderer& r, Vec2 a, Vec2 b, float from, float to, Color fill, Color edge) {
    const Vec2 way = normalize(b - a);
    Vec2 side{-way.y, way.x};
    if (side.y > 0.0f) side = side * -1.0f;
    const Vec2 p[4] = {a + side * from, b + side * to, b - side * to, a - side * from};
    shape(r, p, 4, fill);
    r.line(a + side * (from * 0.6f), b + side * (to * 0.6f), 5.0f, edge);
}

// A spike with an ink edge.
void spike(Renderer& r, Vec2 root, Vec2 tip, float width, Color fill) {
    const Vec2 way = normalize(tip - root), side{-way.y, way.x};
    const Vec2 p[3] = {root + side * width, tip, root - side * width};
    shape(r, p, 3, fill);
}

// A jagged seam with the fire showing through.
void seam(Renderer& r, const Vec2* p, int count, float heat) {
    trace(r, p, count, 9.0f, kInk, false);
    trace(r, p, count, 5.0f, kFire.alpha(0.5f + 0.5f * heat), false);
    trace(r, p, count, 2.0f, kFireHot.alpha(heat), false);
}

// A small skull adrift in the furnace: whatever it has swallowed.
void soul(Renderer& r, Vec2 c, float s, float open) {
    const Color shade = rgb(0x2A0805).alpha(0.8f);
    r.ellipse(c, s, s * 0.95f, shade);
    r.roundRect({c.x - s * 0.55f, c.y + s * 0.5f, s * 1.1f, s * 0.65f + s * 0.4f * open}, s * 0.25f, shade);
    for (const float side : {-1.0f, 1.0f}) {
        r.ellipse(c + Vec2{side * s * 0.38f, s * 0.05f}, s * 0.27f, s * 0.24f, kFireHot.alpha(0.9f), side * 0.4f);
    }
    r.ellipse(c + Vec2{0.0f, s * 0.85f}, s * 0.3f, s * 0.18f + s * 0.3f * open, kFire.alpha(0.85f));
}

}  // namespace

// A toothed wheel; shared with the saws it throws.
void gear(Renderer& r, Vec2 c, float radius, float angle, int teeth, Color fill, Color hub) {
    for (const bool ink : {true, false}) {
        const float grow = ink ? kLine : 0.0f;
        for (int i = 0; i < teeth; ++i) {  // hooked, like a saw's
            const float a = angle + kTau * i / teeth, w = kPi / teeth;
            const Vec2 p[3] = {c + fromAngle(a - w) * (radius * 0.72f + grow),
                               c + fromAngle(a + w * 0.9f) * (radius * 1.12f + grow * 1.6f),
                               c + fromAngle(a + w * 1.1f) * (radius * 0.72f + grow)};
            r.polygon(p, 3, ink ? kInk : fill);
        }
        r.circle(c, radius * 0.8f + grow, ink ? kInk : fill);
    }
    r.ring(c, radius * 0.6f, 4.0f, kInk);
    for (int i = 0; i < 4; ++i) {
        const float a = angle + kTau * i / 4;
        r.ellipse(c + fromAngle(a) * (radius * 0.42f), radius * 0.14f, radius * 0.14f, kInk);
    }
    r.circle(c, radius * 0.22f, kInk);
    r.circle(c, radius * 0.13f, hub);
}

void forgeDebris(Renderer& r, Vec2 p, float spin, float size, int piece) {
    const Vec2 out = fromAngle(spin), side{-out.y, out.x};
    switch (piece % 5) {
        case 0: gear(r, p, size * 1.1f, spin, 8, rgb(kPlate), kFire); break;
        case 1: spike(r, p - out * size, p + out * (size * 1.4f), size * 0.45f, rgb(kTooth)); break;
        case 2: limb(r, p - out * size, p + out * size, size * 0.35f, size * 0.25f, rgb(kIron), rgb(kGlint)); break;
        default: {
            const Vec2 chunk[4] = {p + out * (size * 1.2f), p + side * (size * 0.8f), p - out * size,
                                   p - side * (size * 0.6f)};
            shape(r, chunk, 4, rgb(piece % 2 ? kPlate : kIron));
            r.line(chunk[0], chunk[2], 4.0f, kFire);
            break;
        }
    }
}

void forge(Renderer& r, const Boss& b, Vec2 c, float R, Vec2 look, float time, Tint tint) {
    const float floor = c.y + R;
    const Color dark = tint(kDark), iron = tint(kIron), plate = tint(kPlate), lit = tint(kLit),
                glint = tint(kGlint), tooth = tint(kTooth), steel = tint(kSteel);
    const bool dying = b.beaten();
    const int wounds = dying ? 2 : b.phase;
    const float jaw = dying ? 1.0f : b.jaw;
    const float heft = b.heft, strike = b.strike, grip = b.grip;
    const bool reeling = b.stagger > 0.0f && !dying;
    // Its heart, which all but stops when it reels.
    const float beat = reeling ? 0.08f : std::pow(0.5f + 0.5f * std::sin(time * (3.2f + 1.6f * wounds)), 3.0f);
    const float bob = std::sin(time * 2.2f) * 0.025f + b.crouch * 0.2f;  // of the upper body, in radii
    const float born = b.state == 0 && !dying ? saturate(1.0f - b.timer / 1.8f) : 1.0f;

    // Parts of the upper body, and of the lower, which stays planted.
    auto at = [&](float x, float y) { return Vec2{c.x + x * R, c.y + (y + bob) * R}; };
    auto low = [&](float x, float y) { return Vec2{c.x + x * R, c.y + y * R}; };
    // It slams itself together out of the dark, piece by piece.
    auto enter = [&](float from, float x, float y) {
        const float t = saturate((born - from) / 0.28f);
        const float left = 1.0f - t * t;
        r.push();
        r.translate(x * R * left, y * R * left);
        r.fade(saturate(t * 2.5f));
    };

    r.light({c.x, floor - 10.0f}, R * 2.6f, R * 0.6f, kFire.alpha((0.28f + 0.14f * beat) * born));
    r.light(at(0.0f, -0.2f), R * 2.2f, R * 1.9f, rgb(0x9A1E14).alpha((0.22f + 0.1f * wounds) * born));

    // Mortar stacks ranked along its back.
    enter(0.35f, 0.0f, -2.5f);
    for (int i = 2; i >= 0; --i) {
        for (const float side : {-1.0f, 1.0f}) {
            const float x = side * (0.44f + 0.27f * i), top = -1.74f + 0.2f * i + 0.14f * b.recoil,
                        lean = side * (0.05f + 0.1f * i);
            const Vec2 pipe[4] = {at(x + lean - 0.1f, top), at(x + lean + 0.1f, top), at(x + 0.13f, -0.7f),
                                  at(x - 0.13f, -0.7f)};
            shape(r, pipe, 4, i % 2 ? dark : iron);
            r.line(at(x + lean - 0.06f, top + 0.05f), at(x - 0.08f, -0.75f), 4.0f, lit);
            r.line(at(x + lean - 0.13f, top + 0.16f), at(x + lean + 0.13f, top + 0.16f), 9.0f, plate);
            const Vec2 mouth = at(x + lean, top);
            disc(r, mouth, R * 0.125f, R * 0.05f, plate);
            r.ellipse(mouth, R * 0.08f, R * 0.03f, kFire);
            if (b.recoil > 0.05f) {
                r.glow(mouth, R * 0.7f, kFireHot.alpha(b.recoil));
                drawFlame(r, mouth, R * 0.55f * b.recoil, time * 3.0f + i, kFire, kFireHot);
            } else if (wounds > 1 || grip > 0.5f) {
                drawFlame(r, mouth, R * 0.16f, time * 1.7f + i + side, kFire, kFireHot);
            }
            for (int k = 0; k < 2; ++k) {
                const float t = std::fmod(time * 0.5f + k * 0.5f + i * 0.21f + side * 0.13f + 1.0f, 1.0f);
                r.ellipse(mouth + Vec2{side * R * 0.25f * t, -R * (0.1f + 0.75f * t)}, 9.0f + 24.0f * t,
                          9.0f + 22.0f * t, rgb(0x5C4650).alpha(0.38f * (1.0f - t)));
            }
        }
    }
    r.pop();

    // Backward-bent legs, hydraulics and talons.
    for (const float side : {-1.0f, 1.0f}) {
        enter(0.0f, side * 2.0f, 0.6f);
        const float squat = std::max(b.crouch, 0.0f);
        const Vec2 hip = low(side * 0.42f, 0.36f + bob), knee = low(side * (1.12f + 0.14f * squat), 0.38f + bob * 0.6f),
                   ankle = low(side * 0.82f, 0.8f);
        r.line(hip + Vec2{-side * R * 0.08f, R * 0.18f}, ankle, 15.0f, kInk);
        r.line(hip + Vec2{-side * R * 0.08f, R * 0.18f}, ankle, 7.0f, steel);
        limb(r, hip, knee, R * 0.2f, R * 0.17f, iron, lit);
        limb(r, knee, ankle, R * 0.16f, R * 0.12f, dark, plate);
        spike(r, knee, knee + Vec2{side * R * 0.42f, -R * 0.24f}, R * 0.12f, plate);
        disc(r, knee, R * 0.15f, R * 0.15f, plate);
        r.circle(knee, R * 0.05f, kFire);
        for (int i = 0; i < 3; ++i) {  // talons
            const float x = side * (0.5f + 0.35f * i);
            const Vec2 toe[3] = {{ankle.x - side * R * 0.08f, ankle.y - R * 0.08f},
                                 {c.x + x * R + side * R * 0.14f, floor - 2.0f},
                                 {ankle.x + side * R * 0.02f, ankle.y + R * 0.14f}};
            shape(r, toe, 3, i == 1 ? lit : plate);
        }
        disc(r, ankle, R * 0.16f, R * 0.13f, iron);
        r.pop();
    }

    // Hips, with chains and hooks swinging from them.
    enter(0.1f, 0.0f, 1.6f);
    const Vec2 hips[6] = {at(-0.62f, 0.3f), at(0.62f, 0.3f), at(0.5f, 0.52f), at(0.2f, 0.72f),
                          at(-0.2f, 0.72f), at(-0.5f, 0.52f)};
    shape(r, hips, 6, dark);
    for (const float x : {-0.52f, -0.24f, 0.24f, 0.52f}) {
        const float swing = std::sin(time * 2.4f + x * 7.0f) * 0.06f + b.crouch * x * 0.2f;
        const int links = std::fabs(x) > 0.4f ? 4 : 3;
        Vec2 p = at(x, 0.5f);
        for (int i = 1; i <= links; ++i) {
            p = at(x + swing * i / links, 0.5f + 0.1f * i);
            p.y = std::min(p.y, floor - 14.0f);
            r.ring(p, R * 0.052f, 7.0f, kInk);
            r.ring(p, R * 0.052f, 3.0f, steel);
        }
        curve(r, p, p + Vec2{0.0f, R * 0.18f}, p + Vec2{(x < 0 ? -1.0f : 1.0f) * R * 0.12f, R * 0.06f}, 8.0f, 2.0f,
              steel);
    }
    r.pop();

    // The boiler of its chest.
    enter(0.18f, 0.0f, -1.8f);
    const Vec2 torso[8] = {at(-0.66f, 0.48f), at(-1.08f, -0.24f), at(-0.94f, -0.88f), at(-0.38f, -1.1f),
                           at(0.38f, -1.1f),  at(0.94f, -0.88f),  at(1.08f, -0.24f),  at(0.66f, 0.48f)};
    shape(r, torso, 8, iron);
    const Vec2 shadow[4] = {at(0.38f, -1.1f), at(0.94f, -0.88f), at(1.08f, -0.24f), at(0.66f, 0.48f)};
    r.polygon(shadow, 4, dark.alpha(0.85f));
    const Vec2 collar[4] = {at(-0.94f, -0.88f), at(-0.38f, -1.1f), at(-0.5f, -0.6f), at(-1.02f, -0.5f)};
    shape(r, collar, 4, plate);
    const Vec2 collarFar[4] = {at(0.38f, -1.1f), at(0.94f, -0.88f), at(1.02f, -0.5f), at(0.5f, -0.6f)};
    shape(r, collarFar, 4, iron);
    r.line(at(-0.92f, -0.86f), at(-0.4f, -1.06f), 5.0f, glint);
    r.line(at(-1.04f, -0.26f), at(-0.66f, 0.42f), 5.0f, glint.alpha(0.6f));
    r.line(at(0.68f, 0.45f), at(1.05f, -0.22f), 7.0f, kFire.alpha(0.55f + 0.3f * beat));
    r.line(at(-0.62f, 0.47f), at(0.62f, 0.47f), 7.0f, kFire.alpha(0.5f + 0.3f * beat));
    for (const float side : {-1.0f, 1.0f}) {
        for (int i = 0; i < 4; ++i) {  // rivets
            r.circle(at(side * (0.96f - 0.09f * i), -0.14f + 0.15f * i), 5.5f, kInk);
            r.circle(at(side * (0.96f - 0.09f * i) - 0.01f, -0.15f + 0.15f * i), 3.0f, glint);
        }
    }
    {  // it cracks further with every wound
        const Vec2 a[4] = {at(-0.98f, -0.3f), at(-0.84f, -0.18f), at(-0.9f, -0.02f), at(-0.76f, 0.12f)};
        const Vec2 d[4] = {at(0.86f, -0.52f), at(0.72f, -0.36f), at(0.86f, -0.22f), at(0.78f, -0.04f)};
        const Vec2 e[4] = {at(-0.62f, -0.94f), at(-0.5f, -0.76f), at(-0.66f, -0.64f), at(-0.56f, -0.44f)};
        const Vec2 f[3] = {at(0.5f, -0.9f), at(0.66f, -0.74f), at(0.58f, -0.62f)};
        const Vec2 g[4] = {at(0.76f, 0.24f), at(0.9f, 0.06f), at(0.82f, -0.04f), at(0.98f, -0.14f)};
        seam(r, a, 4, beat);
        seam(r, d, 4, beat);
        if (wounds > 0) {
            seam(r, e, 4, beat);
            seam(r, f, 3, beat);
        }
        if (wounds > 1) {  // a plate gone, ribs bare over the fire
            const Vec2 hole[5] = {at(-1.02f, -0.44f), at(-0.74f, -0.52f), at(-0.62f, -0.34f), at(-0.74f, -0.16f),
                                  at(-0.98f, -0.14f)};
            shape(r, hole, 5, rgb(0x4A0C08));
            r.glow(at(-0.82f, -0.33f), R * 0.36f, kFire.alpha(0.6f + 0.4f * beat));
            for (int i = 0; i < 3; ++i) {
                curve(r, at(-1.0f, -0.4f + 0.1f * i), at(-0.86f, -0.48f + 0.11f * i), at(-0.68f, -0.36f + 0.09f * i),
                      7.0f, 4.0f, tooth);
            }
            seam(r, g, 4, beat);
        }
    }

    // The maw: upper and lower teeth that mesh when it is shut.
    const float top = -0.2f - 0.15f * jaw, bottom = 0.17f + 0.25f * jaw, middle = (top + bottom) * 0.5f;
    const Vec2 gape[6] = {at(-0.78f, middle - 0.02f), at(-0.56f, top), at(0.56f, top),
                          at(0.78f, middle - 0.02f),  at(0.5f, bottom), at(-0.5f, bottom)};
    trace(r, gape, 6, 16.0f, kInk);
    blob(r, at(0.0f, middle + 0.06f), gape, 6, tint(0xFF8A2E), tint(0x2C0503));
    const Vec2 heart = at(0.0f, middle + 0.01f);
    const float hr = R * (0.08f + 0.075f * jaw + 0.022f * beat);
    r.glow(heart, R * (0.5f + 0.5f * jaw), kFireHot.alpha(0.6f + 0.3f * beat));
    for (int i = 0; i < 5; ++i) {  // the veins that hold it
        const float a = i * kTau / 5 + 0.3f;
        const Vec2 end{heart.x + std::cos(a) * R * 0.46f, heart.y + std::sin(a) * R * (0.14f + 0.14f * jaw)};
        curve(r, heart, lerp(heart, end, 0.5f) + Vec2{0.0f, std::sin(time * 4.0f + i) * R * 0.06f}, end, 9.0f, 3.0f,
              tint(0x7A120A));
    }
    disc(r, heart, hr, hr * 1.08f, tint(0xD8321C));
    r.ellipse(heart, hr * 0.62f, hr * 0.68f, kFireHot);
    r.ellipse(heart + Vec2{-hr * 0.2f, -hr * 0.2f}, hr * 0.25f, hr * 0.28f, kBone);
    if (jaw > 0.25f) {
        const float show = saturate((jaw - 0.25f) * 2.0f);
        for (int i = 0; i < 3; ++i) {
            const float x = (i - 1) * 0.36f + std::sin(time * 1.9f + i * 2.1f) * 0.06f;
            const float y = middle + std::cos(time * 2.7f + i * 1.7f) * 0.07f + (i == 1 ? 0.14f * jaw : -0.02f);
            r.push();
            r.fade(show);
            soul(r, at(x, y), R * 0.085f, 0.5f + 0.5f * std::sin(time * 6.0f + i));
            r.pop();
        }
    }
    for (int i = 0; i < 8; ++i) {  // upper fangs
        const float x = -0.52f + 0.149f * i;
        const float length_ = (i == 1 || i == 6) ? 0.31f : i % 2 ? 0.17f : 0.22f;
        spike(r, at(x, top - 0.01f), at(x + 0.015f, top + length_), R * 0.062f, tooth);
    }
    for (int i = 0; i < 7; ++i) {  // and lower
        const float x = -0.45f + 0.15f * i;
        const float length_ = (i == 1 || i == 5) ? 0.28f : i % 2 ? 0.16f : 0.2f;
        spike(r, at(x, bottom + 0.01f), at(x - 0.012f, bottom - length_), R * 0.06f, tooth);
    }
    for (const float side : {-1.0f, 1.0f}) {  // tusks at the corners
        curve(r, at(side * 0.7f, bottom - 0.04f), at(side * 0.98f, middle), at(side * 0.74f, top - 0.1f), 22.0f, 3.0f,
              kInk);
        curve(r, at(side * 0.7f, bottom - 0.04f), at(side * 0.98f, middle), at(side * 0.74f, top - 0.1f), 13.0f, 1.0f,
              tooth);
    }
    const Vec2 brim[4] = {at(-0.7f, top - 0.11f), at(0.7f, top - 0.11f), at(0.58f, top + 0.02f), at(-0.58f, top + 0.02f)};
    shape(r, brim, 4, plate);
    r.line(brim[0], brim[1], 4.0f, glint);
    const Vec2 chin[6] = {at(-0.64f, bottom - 0.02f), at(0.64f, bottom - 0.02f), at(0.46f, bottom + 0.14f),
                          at(0.16f, bottom + 0.22f),  at(-0.16f, bottom + 0.22f), at(-0.46f, bottom + 0.14f)};
    shape(r, chin, 6, plate);
    r.line(chin[0], chin[1], 4.0f, glint);
    for (const float x : {-0.36f, -0.12f, 0.12f, 0.36f}) r.circle(at(x, bottom + 0.09f), 4.5f, kInk);
    for (int i = 0; i < 4; ++i) {  // slag drooling from it
        const float t = std::fmod(time * (0.7f + 0.13f * i) + i * 0.37f, 1.0f);
        const float x = -0.42f + 0.28f * i;
        Vec2 drop = at(x, bottom + 0.16f);
        const float fall = (floor - 6.0f - drop.y) * t * t;
        r.line(drop, drop + Vec2{0.0f, R * 0.12f * (1.0f - t)}, 6.0f, kFire.alpha(0.9f * (1.0f - t)));
        r.ellipse(drop + Vec2{0.0f, fall}, 5.0f, 8.0f, kFireHot.alpha(0.9f));
    }
    r.pop();

    // The head: a horned iron skull hunched over the maw.
    enter(0.52f, 0.0f, -2.4f);
    const float nod = 0.07f * jaw - 0.05f * std::max(jaw - 0.6f, 0.0f) * 3.0f;
    auto head = [&](float x, float y) { return at(x, y + nod); };
    for (const float side : {-1.0f, 1.0f}) {  // horns, heated at the points
        const bool broken = wounds > 1 && side < 0.0f;
        const Vec2 root = head(side * 0.3f, -1.04f), bend = head(side * 1.26f, -1.02f),
                   tip = head(side * 1.02f, -2.04f);
        const float end = broken ? 0.62f : 1.0f;
        auto along = [&](float t) { return lerp(lerp(root, bend, t), lerp(bend, tip, t), t); };
        for (const bool ink : {true, false}) {
            Vec2 last = root;
            for (int i = 1; i <= 10; ++i) {
                const float t = end * i / 10.0f;
                const Vec2 next = along(t);
                const float wide = R * 0.23f * (1.0f - t) + 5.0f;
                const Color heat = mix(tint(0x35202A), kFire, saturate((t - 0.6f) * 2.6f));
                r.line(last, next, wide + (ink ? 10.0f : 0.0f), ink ? kInk : heat);
                last = next;
            }
        }
        curve(r, root + Vec2{0.0f, -9.0f}, bend + Vec2{-side * R * 0.14f, -8.0f}, along(end * 0.86f), 5.0f, 1.0f, lit);
        for (int i = 1; i <= 3; ++i) {  // growth rings
            const float t = i * 0.15f;
            const Vec2 way = normalize(along(t + 0.05f) - along(t)), across{-way.y, way.x};
            r.line(along(t) - across * (R * (0.12f - 0.015f * i)), along(t) + across * (R * (0.12f - 0.015f * i)), 5.0f,
                   kInk);
        }
        if (!broken) {
            r.glow(tip, R * 0.3f, kFire.alpha(0.55f + 0.3f * beat));
        } else {
            r.glow(along(end), R * 0.28f, kFireHot.alpha(0.8f));
            drawFlame(r, along(end), R * 0.2f, time * 2.0f, kFire, kFireHot);
        }
    }
    const Vec2 skull[8] = {head(-0.25f, -1.3f), head(0.25f, -1.3f), head(0.45f, -1.06f), head(0.36f, -0.72f),
                           head(0.17f, -0.47f), head(-0.17f, -0.47f), head(-0.36f, -0.72f), head(-0.45f, -1.06f)};
    shape(r, skull, 8, plate);
    const Vec2 half[4] = {head(0.02f, -1.3f), head(0.25f, -1.3f), head(0.45f, -1.06f), head(0.36f, -0.72f)};
    r.polygon(half, 4, dark.alpha(0.45f));
    r.line(head(-0.23f, -1.27f), head(-0.42f, -1.06f), 4.0f, glint);
    for (int i = -2; i <= 2; ++i) {  // a crown of spikes
        const float x = i * 0.1f;
        spike(r, head(x, -1.27f), head(x * 1.5f, -1.52f + std::abs(i) * 0.06f), R * 0.045f, i % 2 ? iron : lit);
    }
    const float wake = saturate((born - 0.86f) * 9.0f);
    for (const float side : {-1.0f, 1.0f}) {
        const Vec2 socket[4] = {head(side * 0.4f, -1.08f), head(side * 0.05f, -0.9f), head(side * 0.08f, -0.76f),
                                head(side * 0.33f, -0.82f)};
        shape(r, socket, 4, rgb(0x0C0508));
        const Color eye = reeling ? tint(0x4A140E) : wounds > 1 ? tint(0xFFF1B0) : wounds > 0 ? tint(0xFFA636)
                                                                                         : tint(0xFF4A26);
        if (wake > 0.0f) {
            const Vec2 outer = head(side * 0.35f, -0.99f), inner = head(side * 0.08f, -0.84f);
            evilEye(r, outer, inner, wake, look, eye, 0.65f);
            const float flick = std::sin(time * 9.0f + side * 2.0f) * R * 0.03f;  // trailing fire
            curve(r, outer, outer + Vec2{side * R * 0.16f, -R * 0.04f + flick},
                  outer + Vec2{side * R * 0.34f, -R * 0.2f - flick}, 11.0f * wake, 1.0f, eye.alpha(0.75f));
        }
        const Vec2 brow[4] = {head(side * 0.5f, -1.22f), head(side * 0.02f, -0.98f), head(side * 0.03f, -0.88f),
                              head(side * 0.47f, -1.06f)};
        shape(r, brow, 4, iron);
        r.line(brow[0], brow[1], 4.0f, glint.alpha(side < 0.0f ? 1.0f : 0.5f));
    }
    const Vec2 nose[3] = {head(0.0f, -0.8f), head(0.07f, -0.66f), head(-0.07f, -0.66f)};
    r.polygon(nose, 3, kInk);
    r.line(head(-0.2f, -0.57f), head(0.2f, -0.57f), 11.0f, kInk);
    for (int i = -3; i <= 3; ++i) {  // its own little grin
        const float x = i * 0.056f;
        const Vec2 fang[3] = {head(x - 0.026f, -0.6f), head(x + 0.026f, -0.6f), head(x, -0.51f - (i % 2 ? 0.02f : 0.0f))};
        r.polygon(fang, 3, tooth);
    }
    if (wounds > 0) {  // the face splits, and a third eye opens in the split
        const Vec2 split[5] = {head(0.02f, -1.29f), head(-0.05f, -1.16f), head(0.04f, -1.06f), head(-0.02f, -0.94f),
                               head(0.01f, -0.82f)};
        seam(r, split, 5, beat);
        if (wounds > 1 && wake > 0.0f) {
            const Vec2 third = head(0.0f, -1.11f);
            r.glow(third, R * 0.32f, kFireHot.alpha(0.8f));
            disc(r, third, R * 0.06f, R * 0.1f, kFireHot);
            r.ellipse(third + look * (R * 0.02f), R * 0.018f, R * 0.07f, kInk);
        }
    }
    r.pop();

    // Saws for shoulders. One thrown leaves a spinning spindle until it regrows.
    for (int i = 0; i < 2; ++i) {
        const float side = i ? 1.0f : -1.0f;
        enter(0.64f, side * 2.6f, -0.8f);
        const Vec2 hub = at(side * 1.14f, -0.7f - 0.1f * heft);
        const float grown = b.cog[i];
        disc(r, hub, R * 0.15f, R * 0.15f, dark);
        if (grown > 0.05f) {
            gear(r, hub, R * 0.43f * (0.3f + 0.7f * grown), time * side * (1.6f + 2.0f * wounds), 11,
                 mix(kFire, steel, saturate(grown * 1.4f - 0.4f)), kFire);
        } else {
            r.glow(hub, R * 0.4f, kFire.alpha(0.7f));
            r.circle(hub, R * 0.06f, kFireHot);
        }
        const Vec2 guard[4] = {hub + Vec2{-R * 0.34f, -R * 0.2f}, hub + Vec2{-R * 0.1f, -R * 0.36f},
                               hub + Vec2{R * 0.1f, -R * 0.36f}, hub + Vec2{R * 0.34f, -R * 0.2f}};
        shape(r, guard, 4, plate);
        r.line(guard[0], guard[1], 4.0f, glint);
        spike(r, hub + Vec2{side * R * 0.06f, -R * 0.33f}, hub + Vec2{side * R * 0.34f, -R * 0.74f}, R * 0.09f, lit);
        r.pop();
    }

    // The claw, on the side away from the hammer.
    const float way = b.aim;
    enter(0.72f, -way * 2.8f, 0.4f);
    {
        const float side = -way;
        const Vec2 shoulder = at(side * 1.06f, -0.46f);
        const float lift = std::max(grip, heft * 0.6f);
        const Vec2 hand = lerp(at(side * 1.52f, 0.4f + std::sin(time * 2.2f + 1.0f) * 0.04f), at(side * 1.74f, -0.52f), lift);
        const Vec2 elbow = lerp(shoulder, hand, 0.5f) + Vec2{side * R * 0.34f, R * (0.04f + 0.16f * lift)};
        limb(r, shoulder, elbow, R * 0.15f, R * 0.12f, iron, lit);
        limb(r, elbow, hand, R * 0.13f, R * 0.18f, dark, plate);
        disc(r, elbow, R * 0.13f, R * 0.13f, plate);
        spike(r, elbow, elbow + Vec2{side * R * 0.3f, R * 0.02f}, R * 0.08f, lit);
        const Vec2 reach = normalize(hand - elbow);
        const float facing = std::atan2(reach.y, reach.x);
        const float spread = 0.55f + 0.35f * grip + 0.06f * std::sin(time * 3.1f);
        for (const float k : {-1.0f, 0.0f, 1.0f}) {
            const float a = facing + k * spread;
            const Vec2 knuckle = hand + fromAngle(a) * (R * 0.36f);
            const Vec2 tip = knuckle + fromAngle(a - (k == 0.0f ? 0.2f : k * 1.1f)) * (R * 0.32f);
            tendril(r, hand, knuckle, tip, R * 0.14f, 3.0f, k == 0.0f ? lit : steel);
        }
        disc(r, hand, R * 0.22f, R * 0.22f, plate);
        const Color coil = mix(kFire, rgb(0x8FB6FF), grip);
        r.ring(hand, R * 0.14f, 6.0f, kInk);
        r.circle(hand, R * 0.1f, coil);
        r.glow(hand, R * (0.3f + 0.5f * grip), coil.alpha(0.5f + 0.4f * grip));
        if (grip > 0.4f) {  // arcs crawling over it
            for (int i = 0; i < 4; ++i) {
                Vec2 p = hand;
                const float a = time * 5.0f + i * kTau / 4;
                for (int k = 1; k <= 4; ++k) {
                    const float jitter = std::sin(time * 47.0f + i * 5.0f + k * 3.0f) * 0.5f;
                    const Vec2 next = hand + fromAngle(a + jitter) * (R * 0.14f * k);
                    r.line(p, next, 5.0f - k, rgb(0xDCE8FF).alpha(grip));
                    p = next;
                }
            }
        }
    }
    r.pop();

    // The hammer: up over its head, then down through the floor.
    enter(0.72f, way * 2.8f, 0.4f);
    {
        const Vec2 shoulder = at(way * 1.06f, -0.46f);
        const Vec2 rest = at(way * 1.58f, 0.38f + std::sin(time * 2.2f) * 0.03f);
        const Vec2 driven = low(way * 1.78f, 0.7f), raised = at(way * 0.86f, -1.98f);
        Vec2 hand = lerp(lerp(rest, driven, strike), raised, heft);
        hand.x += way * std::sin(heft * kPi) * R * 0.75f;  // swung round, not through its own head
        if (heft > 0.7f) hand = hand + Vec2{std::sin(time * 61.0f), std::cos(time * 53.0f)} * 3.0f;
        const Vec2 elbow = lerp(shoulder, hand, 0.5f) + Vec2{way * R * 0.42f, R * 0.02f};
        limb(r, shoulder, elbow, R * 0.18f, R * 0.15f, iron, lit);
        limb(r, elbow, hand, R * 0.14f, R * 0.17f, dark, plate);
        disc(r, elbow, R * 0.16f, R * 0.16f, plate);
        r.circle(elbow, R * 0.06f, kFire);
        // The head faces where it is going: down at rest, up when raised.
        const float turn = -way * (kPi * 0.82f * heft);
        const float cs = std::cos(turn), sn = std::sin(turn);
        auto on = [&](float x, float y) {
            return hand + Vec2{(x * cs - y * sn) * R, (x * sn + y * cs) * R};
        };
        const Vec2 block[8] = {on(-0.34f, -0.24f), on(0.34f, -0.24f), on(0.48f, -0.1f), on(0.48f, 0.2f),
                               on(0.4f, 0.31f),    on(-0.4f, 0.31f),  on(-0.48f, 0.2f), on(-0.48f, -0.1f)};
        shape(r, block, 8, iron);
        r.line(on(-0.33f, -0.21f), on(0.33f, -0.21f), 5.0f, glint);
        const Vec2 face[4] = {on(-0.47f, 0.16f), on(0.47f, 0.16f), on(0.4f, 0.31f), on(-0.4f, 0.31f)};
        r.polygon(face, 4, mix(tint(0xC8401F), kFireHot, std::max(heft, strike * beat)));
        r.glow(on(0.0f, 0.26f), R * (0.5f + 0.35f * heft), kFire.alpha(0.5f + 0.4f * heft));
        for (const float x : {-0.3f, 0.3f}) {  // iron bands
            r.line(on(x, -0.24f), on(x, 0.16f), 13.0f, kInk);
            r.line(on(x, -0.24f), on(x, 0.16f), 7.0f, plate);
        }
        soul(r, on(0.0f, -0.03f), R * 0.1f, 0.4f + 0.6f * heft);
        for (const float x : {-1.0f, 1.0f}) spike(r, on(x * 0.47f, 0.02f), on(x * 0.72f, 0.02f), R * 0.09f, lit);
    }
    r.pop();

    // The worse it is broken, the blacker it smokes.
    const int puffs = static_cast<int>(b.wear() * 24.0f) + (reeling ? 10 : 0);
    for (int i = 0; i < puffs; ++i) {
        const float t = std::fmod(time * (0.45f + 0.06f * (i % 4)) + i * 0.377f, 1.0f);
        const float x = (i % 2 ? 1.0f : -1.0f) * (0.44f + 0.27f * (i / 2 % 3));
        const Vec2 p = at(x + std::sin(time + i) * 0.25f * t, -1.7f - 1.5f * t);
        const float size = R * (0.07f + 0.17f * t);
        r.ellipse(p, size, size, rgb(0x12090B).alpha(0.75f * (1.0f - t) * born));
    }

    // Sparks forever leaving it.
    for (int i = 0; i < 14; ++i) {
        const float t = std::fmod(time * (0.4f + 0.05f * (i % 5)) + i * 0.173f, 1.0f);
        const float x = std::sin(i * 12.9f) * 1.3f + std::sin(time * 2.0f + i) * 0.12f;
        const Vec2 p = low(x, 0.6f - 2.6f * t);
        r.ellipse(p, 3.5f, 5.0f, (i % 3 ? kFire : kFireHot).alpha((1.0f - t) * born));
    }

    if (b.pattern == 0 && b.state == 2 && !dying) {  // the magnet at work: scrap and rings closing in
        for (int i = 0; i < 3; ++i) {
            const float t = std::fmod(time * 1.3f + i / 3.0f, 1.0f);
            r.ring(c, R * (3.8f - 2.6f * t), 5.0f, rgb(0x9FB4FF).alpha(0.5f * t));
        }
        for (int i = 0; i < 18; ++i) {
            const float t = std::fmod(time * 0.9f + i * 0.217f, 1.0f);
            const float a = i * 2.39996f + t * 1.6f, reach = R * (4.2f - 3.3f * t * t);
            Vec2 p = c + fromAngle(a) * reach;
            p.y = std::min(p.y, floor - 8.0f);
            r.line(p, p + fromAngle(a - 0.5f) * (R * 0.22f * t), 3.0f, rgb(0x9FB4FF).alpha(0.6f * t));
            if (i % 3 == 0) {
                gear(r, p, 10.0f, time * 8.0f + i, 7, steel, kInk);
            } else {
                spike(r, p, p + fromAngle(time * 7.0f + i) * 24.0f, 7.0f, steel);
            }
        }
    }
    if (born < 1.0f && born > 0.84f) {  // the last piece lands and it wakes
        const float t = (born - 0.84f) / 0.16f;
        r.ring(c, R * 3.4f * easeOutCubic(t), 14.0f * (1.0f - t) + 2.0f, kFireHot.alpha(1.0f - t));
    }
    if (b.roar > 0.0f && !dying) {
        for (int i = 0; i < 3; ++i) {
            const float t = std::fmod((1.3f - b.roar) * 1.7f + i / 3.0f, 1.0f);
            r.ring(at(0.0f, 0.0f), R * (0.8f + 2.8f * t), 12.0f * (1.0f - t) + 2.0f, kFire.alpha(0.7f * (1.0f - t)));
        }
    }
}

}  // namespace ember::guardians
