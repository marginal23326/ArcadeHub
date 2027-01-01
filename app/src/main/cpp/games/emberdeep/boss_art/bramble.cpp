// Bramble Matron: a thorn mother grown round a beating heart. Her head is a great
// flytrap on a long neck, and a brood of little jaws snaps about her.
#include "games/emberdeep/boss_art/common.h"

namespace ember::guardians {
namespace {

constexpr Color kSap = rgb(0xC8FF4A);
constexpr Color kDanger = rgb(0xFF5C74);

Vec2 bend(Vec2 a, Vec2 b, Vec2 c, float t) { return lerp(lerp(a, b, t), lerp(b, c, t), t); }

void fang(Renderer& r, Vec2 root, Vec2 tip, float half, Color color) {
    const Vec2 d = normalize(tip - root), n{-d.y, d.x};
    const Vec2 p[3] = {root - n * half, tip, root + n * half};
    shape(r, p, 3, color);
}

// A stem with hooked thorns down both sides.
void briar(Renderer& r, Vec2 a, Vec2 m, Vec2 e, float from, float to, int barbs, float reach, Color stem, Color barb) {
    for (int i = 1; i <= barbs; ++i) {
        const float t = static_cast<float>(i) / (barbs + 1);
        const Vec2 p = bend(a, m, e, t), d = normalize(bend(a, m, e, t + 0.05f) - bend(a, m, e, t - 0.05f));
        const Vec2 n = Vec2{-d.y, d.x} * (i % 2 ? 1.0f : -1.0f);
        const float w = lerp(from, to, t) * 0.5f;
        fang(r, p + n * (w - 4.0f), p + n * (w + reach) + d * (reach * 0.5f), reach * 0.3f, barb);
    }
    tendril(r, a, m, e, from, to, stem);
}

// Half an oval, flat side on the mouth line; `way` is -1 for the upper jaw.
void dome(Renderer& r, Vec2 c, float rx, float ry, float way, Color fill, bool inked) {
    Vec2 p[13];
    for (int i = 0; i < 13; ++i) {
        const float a = kPi * i / 12.0f;
        p[i] = c + Vec2{-std::cos(a) * rx, way * std::sin(a) * ry};
    }
    if (inked) shape(r, p, 13, fill);
    else r.polygon(p, 13, fill);
}

// One of the brood: a small flytrap on the end of an arm.
void snapper(Renderer& r, Vec2 at, float aim, float size, float open, Tint tint) {
    r.ellipse(at, size * 0.26f, size * 0.26f, tint(0x8A1C3E));
    for (const float way : {-1.0f, 1.0f}) {
        const Vec2 along = fromAngle(aim + way * open * 0.8f), side = Vec2{-along.y, along.x} * way;
        for (int k = 0; k < 3; ++k) {
            const Vec2 root = at + along * (size * (0.4f + 0.2f * k)) + side * (size * 0.08f);
            fang(r, root, root - side * (size * 0.34f) + along * (size * 0.1f), 4.0f, tint(0xFFF0D2));
        }
        const Vec2 jaw[4] = {at, at + along * (size * 0.45f) + side * (size * 0.4f),
                             at + along * size + side * (size * 0.1f), at + along * (size * 0.55f) - side * (size * 0.03f)};
        shape(r, jaw, 4, tint(way < 0 ? 0x5A9636 : 0x3C6E2A));
    }
    r.glow(at, size * 0.5f, kSap.alpha(0.5f));
    r.ellipse(at, size * 0.09f, size * 0.09f, kSap);
}

}  // namespace

void bramble(Renderer& r, const Boss& b, Vec2 c, float R, Vec2 look, float time, Tint tint) {
    const float floor = c.y + R;
    const bool dying = b.beaten(), intro = !dying && b.state == 0, acting = !dying && b.state == 2;
    const int next = (b.pattern + 1) % 4;
    const float windup = !dying && b.state == 1 ? saturate(1.0f - b.timer / 0.6f) : 0.0f;
    const bool whip = acting && b.pattern == 0, roots = acting && b.pattern == 1, spit = acting && b.pattern == 2,
               devour = acting && b.pattern == 3;
    const float rise = intro ? easeOutCubic(saturate((1.8f - b.timer) / 1.3f)) : 1.0f;
    const float sunk = (1.0f - rise) * R * 2.0f;
    const int stage = b.step % 5;
    const float lunge = b.lunge();
    const float digging = roots ? 1.0f : (next == 1 ? windup : 0.0f);
    const float rearing = whip ? 1.0f : (next == 0 ? windup : 0.0f);
    const float rage = static_cast<float>(b.phase);
    const float wear = b.wear();
    const bool reeling = b.stagger > 0.0f && !dying, roaring = b.roar > 0.0f && !dying;

    // The heart double-beats, faster as she is hurt.
    const float beat = std::fmod(time * (1.0f + 0.45f * rage), 1.0f);
    const float thump = std::exp(-12.0f * beat) + 0.7f * std::exp(-16.0f * std::fabs(beat - 0.28f));

    float gape = 0.2f + 0.09f * std::sin(time * 2.4f);
    if (dying) gape = 0.85f + 0.15f * std::sin(time * 30.0f);
    else if (reeling) gape = 0.55f + 0.06f * std::sin(time * 7.0f);
    else if (roaring) gape = 1.0f;
    else if (intro) gape = b.timer < 0.75f ? 1.0f : 0.04f;
    else if (windup > 0.0f) gape = lerp(gape, next == 1 ? 0.03f : 0.75f, windup);
    else if (whip) gape = 0.85f + 0.12f * std::sin(time * 26.0f);
    else if (roots) gape = 0.05f;
    else if (spit) gape = 0.3f + 0.7f * saturate(b.timer / 0.22f);
    else if (devour) gape = stage == 3 ? 0.0f : stage == 4 ? 0.2f : 1.0f;

    Vec2 home = c + Vec2{std::sin(time * 1.3f) * R * 0.09f, -R * Boss::kNeck + std::sin(time * 2.4f) * R * 0.05f};
    home.y += sunk + R * 0.28f * digging - R * 0.2f * (spit ? 1.0f : 0.0f);
    if ((intro && b.timer < 0.75f) || whip) home.x += std::sin(time * 70.0f) * 4.0f;
    const Vec2 target = px(b.anchor);
    if (reeling) {  // her head topples to the floor and bares the heart
        home = {c.x + (look.x > 0.0f ? R : -R) * 1.2f, floor - R * 0.75f};
    } else if (roaring) {
        home = home + Vec2{std::sin(time * 70.0f) * 6.0f, -R * 0.25f};
    }
    if (devour && stage == 1) {  // coils back before it strikes
        home = home + normalize(home - target) * (R * 0.5f * saturate(1.0f - b.timer / Boss::kLungeAim));
    }
    const Vec2 head = lunge > 0.0f ? lerp(home, target, lunge) : home;

    r.glow(c, R * 2.5f, rgb(0x5BE02A).alpha(0.1f + 0.06f * thump + 0.04f * rage));

    // A thicket arching and writhing behind her.
    for (const float side : {-1.0f, 1.0f}) {
        for (int k = 0; k < 3; ++k) {
            const float sway = std::sin(time * (1.1f + 0.3f * k) + k * 2.0f + side) * R * 0.16f;
            const Vec2 a{c.x + side * R * 0.3f, floor - 10.0f};
            const Vec2 m{c.x + side * R * (0.8f + 0.65f * k) + sway * 0.5f, c.y - R * (2.1f - 0.55f * k) + sunk};
            const Vec2 e{c.x + side * R * (1.55f + 0.35f * k) + sway,
                         std::min(c.y - R * (0.75f - 0.55f * k) + sway * 0.7f + sunk, floor - 6.0f)};
            briar(r, a, m, e, 22.0f, 4.0f, 5, 20.0f, tint(k == 1 ? 0x24401F : 0x1B3019), tint(0x8C7B5A));
        }
    }
    // Roots clawed into the floor, with what is left of earlier visitors.
    for (const float side : {-1.0f, 1.0f}) {
        for (int k = 0; k < 3; ++k) {
            const float reach = R * (0.95f + 0.5f * k) * (0.4f + 0.6f * rise);
            tendril(r, {c.x + side * R * 0.15f, floor - R * 0.35f},
                    {c.x + side * reach * 0.6f, floor - R * (0.55f - 0.14f * k)}, {c.x + side * reach, floor - 3.0f},
                    28.0f - 5.0f * k, 5.0f, tint(k % 2 ? 0x4A3524 : 0x34241A));
        }
    }
    for (const Vec2 at : {Vec2{-1.35f, 0.12f}, Vec2{1.1f, 0.11f}, Vec2{1.75f, 0.09f}}) {
        const Vec2 s{c.x + at.x * R, floor - at.y * R};
        const float tilt = at.x * 0.25f;
        disc(r, s, R * 0.13f, R * 0.11f, tint(0xD8CBA8), tilt);
        for (const float side : {-1.0f, 1.0f}) r.ellipse(s + Vec2{side * R * 0.05f, 0.0f}, R * 0.032f, R * 0.038f, kInk);
        r.line(s + Vec2{-R * 0.05f, R * 0.08f}, s + Vec2{R * 0.05f, R * 0.08f}, 4.0f, kInk);
    }

    // The long neck.
    const Vec2 base{c.x, c.y + R * 0.08f + sunk};
    const Vec2 arch = lerp(base, head, 0.5f) + Vec2{std::sin(time * 1.7f) * R * 0.3f * (1.0f - lunge), -R * 1.1f * lunge};
    briar(r, base, arch, head, R * 0.52f, R * 0.4f, lunge > 0.05f ? 13 : 5, 22.0f, tint(0x33602A), tint(0xD9C9A0));
    curve(r, base, arch, head, R * 0.14f, R * 0.1f, tint(0x6E9E3A));

    // Arms of the brood.
    for (const float side : {-1.0f, 1.0f}) {
        const Vec2 shoulder{c.x + side * R * 0.45f, c.y + R * 0.3f + sunk};
        const float bob = std::sin(time * 2.1f + side * 1.6f) * R * 0.16f;
        Vec2 elbow = shoulder + Vec2{side * R * 0.85f, -R * 0.95f};
        Vec2 hand = shoulder + Vec2{side * R * 1.3f, -R * 0.25f + bob};
        elbow = lerp(elbow, shoulder + Vec2{side * R * 1.5f, -R * 1.5f}, rearing);
        hand = lerp(hand, shoulder + Vec2{side * R * 1.15f, -R * 1.9f}, rearing);
        elbow = lerp(elbow, shoulder + Vec2{side * R * 1.2f, -R * 1.25f}, digging);
        hand = lerp(hand, Vec2{c.x + side * R * 1.85f, floor}, digging);
        if (reeling) {
            elbow = shoulder + Vec2{side * R * 0.9f, -R * 0.2f};
            hand = {c.x + side * R * 1.75f, floor - 12.0f};
        }
        const bool severed = side > 0.0f && b.phase > 1;
        if (severed) hand = lerp(shoulder, hand, 0.55f);
        briar(r, shoulder, elbow, hand, 28.0f, 13.0f, severed ? 3 : 6, 17.0f, tint(0x3A6B2C), tint(0xD9C9A0));
        if (severed) {  // what is left of it spurts
            disc(r, hand, 12.0f, 12.0f, tint(0xC8FF4A));
            for (int i = 0; i < 5; ++i) {
                const float t = std::fmod(time * 1.5f + i * 0.2f, 1.0f);
                r.ellipse(hand + Vec2{side * R * 0.7f * t, R * (1.4f * t * t - 0.5f * t)}, 5.0f, 7.0f, kSap.alpha(1.0f - t));
            }
        } else if (digging < 0.7f) {
            const float snap = std::pow(0.5f + 0.5f * std::sin(time * 4.3f + side * 2.2f), 3.0f);
            snapper(r, hand, std::atan2(look.y, look.x), R * 0.6f, 0.1f + 0.9f * snap, tint);
        }
    }

    // The heart, caged in ribs of black thorn.
    const Vec2 heart{c.x, c.y + R * 0.42f + sunk * 0.5f};
    const float swell = 1.0f + 0.18f * thump;
    r.glow(heart, R * (1.0f + 0.4f * thump), kSap.alpha(0.28f + 0.3f * thump));
    disc(r, heart, R * 0.4f * swell, R * 0.42f * swell, tint(0x6E1032));
    r.ellipse(heart + Vec2{0.0f, R * 0.03f}, R * 0.26f * swell, R * 0.29f * swell, tint(0x9FD12E));
    r.ellipse(heart + Vec2{-R * 0.05f, -R * 0.04f}, R * 0.11f * swell, R * 0.13f * swell, tint(0xF0FFB0));
    for (int i = 0; i < 5; ++i) {
        const Vec2 end = heart + fromAngle(0.5f + i * 1.3f) * (R * 0.4f * swell);
        r.line(heart, end, 3.0f, tint(0x3A0820));
    }
    const float spread = 0.14f * rage + 0.06f * thump + (reeling ? 0.3f : 0.0f);
    for (const float side : {-1.0f, 1.0f}) {
        for (int k = 0; k < 3; ++k) {
            const Vec2 a{c.x + side * R * 0.08f, c.y + R * (0.02f + 0.2f * k) + sunk};
            const Vec2 m{c.x + side * R * (0.95f - 0.08f * k + spread), c.y + R * (0.05f + 0.28f * k) + sunk};
            const Vec2 e{c.x + side * R * (0.25f + spread), std::min(c.y + R * (0.52f + 0.2f * k) + sunk, floor - 4.0f)};
            briar(r, a, m, e, 9.0f, 3.0f, 2, 9.0f, tint(0xA8976E), tint(0xD9C9A0));
        }
    }

    // --- The head ---------------------------------------------------------
    const float W = R, gap = R * 0.85f * gape;
    const Vec2 mouth = head + Vec2{0.0f, R * 0.1f};
    const Vec2 upper = mouth - Vec2{0.0f, gap * 0.45f}, lower = mouth + Vec2{0.0f, gap * 0.55f};

    for (int i = 0; i < 11; ++i) {  // ragged hood of dead petals, shed as she is hurt
        if ((i * 4) % 11 < static_cast<int>(wear * 7.0f)) continue;
        const float a = i * kTau / 11 - kPi * 0.5f + std::sin(time * 1.9f + i * 1.7f) * 0.07f;
        const float len = R * (1.05f + (i % 2) * 0.28f + 0.3f * gape + 0.08f * rage) * (a > 0.4f && a < 2.7f ? 0.75f : 1.0f);
        petal(r, head, a, len, R * 0.22f, tint(i % 2 ? 0x4A0C28 : 0x6C1435), tint(0xB02E52));
    }
    for (const float side : {-1.0f, 1.0f}) {  // a crown of antler thorns
        const Vec2 root = upper + Vec2{side * R * 0.3f, -R * 0.5f};
        const Vec2 mid = upper + Vec2{side * R * 1.1f, -R * 0.75f};
        const Vec2 tip = upper + Vec2{side * R * 0.9f, -R * 1.55f};
        if (b.phase > (side < 0.0f ? 0 : 1)) {  // snapped off
            const Vec2 stump = bend(root, mid, tip, 0.35f);
            tendril(r, root, lerp(root, mid, 0.35f), stump, R * 0.18f, R * 0.13f, tint(0x4A3524));
            for (int k = -1; k <= 1; ++k) {
                fang(r, stump, stump + Vec2{side * R * 0.14f + k * R * 0.09f, -R * (k ? 0.1f : 0.22f)}, 6.0f, tint(0xE8DCC0));
            }
            continue;
        }
        tendril(r, root, mid, tip, R * 0.17f, 4.0f, tint(0x4A3524));
        for (const float t : {0.4f, 0.65f}) {
            const Vec2 p = bend(root, mid, tip, t);
            tendril(r, p, p + Vec2{side * R * 0.34f, -R * 0.08f}, p + Vec2{side * R * 0.36f, -R * 0.38f}, R * 0.08f, 3.0f,
                    tint(0x4A3524));
        }
        fang(r, tip + Vec2{0.0f, R * 0.08f}, tip + Vec2{-side * R * 0.09f, -R * 0.14f}, 5.0f, tint(0xE8DCC0));
    }

    // The gullet.
    disc(r, mouth, W * 0.8f, gap * 0.55f + R * 0.1f, tint(0x26030F));
    r.ellipse(mouth, W * 0.58f, gap * 0.4f + R * 0.05f, tint(0x5C0A26));
    r.ellipse(mouth, W * 0.34f, gap * 0.25f, tint(0x96102F));
    r.glow(mouth, R * 0.7f * gape + 4.0f, rgb(0xFF3B57).alpha(0.55f * gape));
    if (gape > 0.4f) {  // a second ring of teeth further down
        for (int i = 0; i < 12; ++i) {
            const Vec2 d = fromAngle(i * kTau / 12 + time * 0.8f);
            const Vec2 p = mouth + Vec2{d.x * W * 0.46f, d.y * gap * 0.33f};
            fang(r, p, lerp(p, mouth, 0.3f), 4.0f, tint(0xC9A98C));
        }
        const Vec2 tip = lower + Vec2{std::sin(time * 6.0f) * R * 0.45f, R * (0.3f + 0.3f * gape)};
        tendril(r, mouth, lower + Vec2{-std::sin(time * 6.0f) * R * 0.3f, R * 0.1f}, tip, R * 0.17f, 5.0f, tint(0xC22D55));
        for (const float side : {-1.0f, 1.0f}) r.line(tip, tip + Vec2{side * R * 0.14f, R * 0.14f}, 6.0f, tint(0xC22D55));
    }

    dome(r, lower, W * 0.86f, R * 0.5f, 1.0f, tint(0x1B3614), true);
    dome(r, lower, W * 0.68f, R * 0.33f, 1.0f, tint(0x2C4E1C), false);
    r.line(lower + Vec2{-W * 0.84f, 0.0f}, lower + Vec2{W * 0.84f, 0.0f}, R * 0.11f, tint(0x8A1C3E));
    for (int i = 0; i < 9; ++i) {
        const float u = (i - 4) / 4.6f;
        const Vec2 p = lower + Vec2{u * W * 0.86f, 0.0f};
        fang(r, p, p + Vec2{-u * R * 0.08f, -R * (i % 2 ? 0.24f : 0.38f)}, R * 0.055f, tint(0xEADFBF));
    }

    for (int i = 1; i < 10; ++i) {  // a ridge of hooks over the skull
        const float a = kPi * i / 10.0f;
        const Vec2 p = upper + Vec2{-std::cos(a) * W, -std::sin(a) * R * 0.72f};
        const Vec2 out = normalize(Vec2{-std::cos(a), -std::sin(a) * 1.3f});
        fang(r, p - out * 6.0f, p + out * (R * (i % 2 ? 0.34f : 0.2f)) + Vec2{-out.y, out.x} * (std::cos(a) * 12.0f),
             R * 0.09f, tint(i % 2 ? 0x8C7B5A : 0x4A3524));
    }
    dome(r, upper, W * 1.04f, R * 0.74f, -1.0f, tint(0x234218), true);
    dome(r, upper + Vec2{-R * 0.1f, -R * 0.08f}, W * 0.82f, R * 0.54f, -1.0f, tint(0x32591F), false);
    for (const Vec2 sore : {Vec2{-0.5f, -0.58f}, Vec2{0.56f, -0.52f}, Vec2{0.86f, -0.14f}, Vec2{-0.9f, -0.1f}}) {
        r.ellipse(upper + sore * R, R * 0.08f, R * 0.06f, tint(0x5C1030));
    }
    for (int i = -2; i <= 2; ++i) {  // sap veins that light with the heart
        curve(r, upper + Vec2{i * R * 0.07f, -R * 0.7f}, upper + Vec2{i * R * 0.42f, -R * 0.46f},
              upper + Vec2{i * R * 0.44f, -R * 0.08f}, 4.0f, 1.5f, kSap.alpha(0.18f + 0.5f * thump));
    }
    r.line(upper + Vec2{-W * 1.02f, 0.0f}, upper + Vec2{W * 1.02f, 0.0f}, R * 0.13f, tint(0x9E2246));
    for (int i = 0; i < 10; ++i) {
        const float u = (i - 4.5f) / 5.0f;
        const bool great = i == 2 || i == 7;
        const Vec2 p = upper + Vec2{u * W * 1.04f, 0.0f};
        const Vec2 tip = p + Vec2{-u * R * 0.1f, R * (great ? 0.62f : i % 2 ? 0.26f : 0.4f)};
        static constexpr int kKnocked[10] = {4, 2, 9, 0, 9, 9, 1, 9, 3, 9};  // the order they go
        if (kKnocked[i] < static_cast<int>(wear * 6.0f)) {
            fang(r, p, lerp(p, tip, 0.28f), R * 0.06f, tint(0xB8A67C));
            continue;
        }
        fang(r, p, tip, R * (great ? 0.09f : 0.055f), tint(0xFFF0D2));
        if (gape > 0.15f && (i == 1 || i == 4 || i == 8)) {  // strings of drool, and drops of it
            const Vec2 end{tip.x + R * 0.08f, lower.y - R * 0.06f};
            curve(r, tip, lerp(tip, end, 0.5f) + Vec2{std::sin(time * 3.0f + i) * 9.0f, 8.0f}, end, 3.0f, 3.0f, kSap.alpha(0.55f));
            const float fall = std::fmod(time * 0.9f + i * 0.37f, 1.0f);
            r.ellipse({tip.x, tip.y + fall * fall * R * 1.3f}, 4.0f, 6.0f, kSap.alpha(0.8f * (1.0f - fall)));
        }
    }

    for (int i = 0; i < static_cast<int>(wear * 8.0f); ++i) {  // gashes weeping sap
        static constexpr float kGash[8][2] = {{-0.75f, -0.35f}, {0.5f, -0.62f}, {0.02f, -0.6f}, {0.82f, -0.28f},
                                              {-0.45f, -0.64f}, {-0.1f, -0.2f}, {0.3f, -0.12f}, {-0.8f, -0.1f}};
        const Vec2 a = upper + Vec2{kGash[i][0], kGash[i][1]} * R;
        const Vec2 m = a + Vec2{(i % 2 ? -0.1f : 0.1f) * R, R * 0.11f}, z = m + Vec2{(i % 2 ? -0.14f : 0.14f) * R, R * 0.06f};
        curve(r, a, m, z, 13.0f, 6.0f, kInk);
        curve(r, a, m, z, 6.0f, 2.0f, kSap);
        r.line(z, z + Vec2{0.0f, R * (0.1f + 0.08f * std::sin(time * 2.0f + i))}, 3.0f, kSap.alpha(0.8f));
    }

    // Too many eyes, none of them blinking together.
    auto lid = [&](int i) { return reeling ? 0.14f : std::fmod(time + i * 0.83f, 2.6f + 0.3f * i) < 0.12f ? 0.12f : 1.0f; };
    for (const float side : {-1.0f, 1.0f}) {
        const Vec2 outer = upper + Vec2{side * R * 0.68f, -R * 0.46f}, inner = upper + Vec2{side * R * 0.13f, -R * 0.2f};
        const Vec2 mid = lerp(outer, inner, 0.5f);
        r.ellipse(mid, R * 0.35f, R * 0.17f, kInk, side * 0.44f);  // sunken socket
        evilEye(r, outer, inner, lid(0), look, tint(0xFF3B24), 0.32f);
        r.ellipse(mid + look * (R * 0.06f), R * 0.028f, R * 0.085f * lid(0), kInk);
        r.line(outer + Vec2{side * R * 0.08f, -R * 0.14f}, inner + Vec2{-side * R * 0.02f, -R * 0.07f}, R * 0.13f, kInk);
        const Vec2 small[2] = {{side * R * 0.76f, -R * 0.18f}, {side * R * 0.3f, -R * 0.52f}};
        for (int k = 0; k < 2; ++k) {
            const Vec2 e = upper + small[k];
            const float open = lid(1 + k * 2 + (side > 0 ? 1 : 0)), size = R * (0.075f - 0.01f * k);
            r.glow(e, size * 2.6f, rgb(0xFFB020).alpha(0.4f));
            disc(r, e, size, size * 0.65f * open, tint(0xFFC02E), -side * 0.35f);
            r.ellipse(e + look * (size * 0.35f), size * 0.2f, size * 0.55f * open, kInk);
        }
    }
    if ((b.phase > 1 && !reeling) || dying) {  // the last one opens only when she is desperate
        const Vec2 e = upper + Vec2{0.0f, -R * 0.46f};
        r.glow(e, R * 0.5f, kDanger.alpha(0.6f));
        disc(r, e, R * 0.1f, R * 0.19f, tint(0xFF4A5E));
        r.ellipse(e + look * (R * 0.03f), R * 0.028f, R * 0.13f, kInk);
    }

    for (int i = 0; i < 12; ++i) {  // spores drifting up off her
        const float t = std::fmod(time * 0.33f + i * 0.083f, 1.0f);
        const Vec2 p{c.x + std::sin(i * 2.4f) * R * 1.8f + std::sin(time * 1.5f + i) * 12.0f, floor - t * R * 2.6f};
        r.glow(p, 12.0f, kSap.alpha(0.5f * std::sin(t * kPi) * rise));
    }

    if (devour && (stage == 1 || stage == 2)) {  // where the bite will land
        const float close = stage == 1 ? saturate(1.0f - b.timer / Boss::kLungeAim) : 1.0f;
        const float blink = 0.6f + 0.4f * std::sin(time * 24.0f);
        r.ring(target, kTile * 1.2f, 4.0f, kDanger.alpha(0.3f + 0.5f * blink * close));
        for (int i = 0; i < 8; ++i) {
            const Vec2 d = fromAngle(i * kTau / 8 + close * 0.8f);
            const float far = kTile * lerp(2.4f, 1.2f, close);
            fang(r, target + d * far, target + d * (far - kTile * 0.45f), 7.0f, kDanger.alpha(0.5f + 0.5f * close));
        }
    }
}

}  // namespace ember::guardians
