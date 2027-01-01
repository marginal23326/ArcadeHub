// The Gale Moth: a death's-head thing of the storm. Torn wings strung on bone,
// eyes in them that open when it means harm, hooked legs, and a skull that splits.
#include "games/emberdeep/boss_art/common.h"

namespace ember::guardians {
namespace {

// How it holds itself. Wing angles are radians, positive drooping.
struct Pose {
    float lift = -0.05f, reach = 1.0f, beat = 0.14f, rate = 7.0f;
    float eyes = 1.0f, maw = 0.15f, charge = 0.0f;
};

Pose poseOf(const Boss& b) {
    Pose p;
    if (b.state == 0) {  // it unfurls, opens every eye, and screams
        const float u = saturate(1.0f - b.timer / 1.8f);
        p.lift = lerp(1.3f, -0.35f, easeOutCubic(u));
        p.reach = lerp(0.4f, 1.0f, easeOutCubic(u));
        p.eyes = saturate((u - 0.55f) * 4.0f);
        p.maw = saturate((u - 0.65f) * 5.0f);
        return p;
    }
    if (b.stagger > 0.0f) return {0.95f, 0.9f, 0.04f, 9.0f, 0.0f, 0.9f, 0.0f};  // wings dropped, eyes shut
    if (b.roar > 0.0f) return {-0.5f, 1.05f, 0.14f, 14.0f, 1.0f, 1.0f, 0.6f};
    if (b.state == 1) return {0.5f, 0.86f, 0.07f, 2.6f, 0.0f, 0.1f, 0.0f};
    switch (b.pattern) {
        case 1: p.beat = 0.07f; break;  // volleys: wings held so the eyes can aim
        case 2: p = {-0.1f, 1.0f, b.step ? 0.5f : 0.12f, b.step ? 13.0f : 7.0f, 0.8f, 0.9f, 0.0f}; break;
        case 3: p = {-0.5f, 1.0f, 0.035f, 42.0f, 1.0f, 0.6f, 1.0f}; break;
        case 4: {
            const int s = b.step % 5;
            if (s == 2) p = {-0.8f, 0.95f, 0.05f, 45.0f, 1.0f, 1.0f, 0.7f};
            else if (s == 3) p = {-1.15f, 0.62f, 0.02f, 30.0f, 1.0f, 1.0f, 0.4f};
            else if (s == 4) p = {0.32f, 1.06f, 0.03f, 3.0f, 0.25f, 0.4f, 0.0f};
            else p = {-0.3f, 1.0f, 0.22f, 9.0f, 1.0f, 0.2f, 0.0f};
            break;
        }
        default:  // the stoop
            if (b.step == 1 || b.step == 3) p = {-0.6f, 0.95f, 0.04f, 44.0f, 1.0f, 1.0f, 0.5f};
            else p = {-0.45f, 0.8f, 0.1f, 18.0f, 1.0f, 0.8f, 0.0f};
            break;
    }
    return p;
}

// An eye set in the wing, ringed with teeth. Shut, it is stitched closed.
void wingEye(Renderer& r, Vec2 c, float size, float angle, float open, float charge, Vec2 look, Color iris,
             Color bone, float side, Color lid) {
    const Vec2 ax = fromAngle(angle), ay{-ax.y, ax.x};
    auto at = [&](float x, float y) { return c + ax * (x * size) + ay * (y * size); };
    r.ellipse(c, size * 1.18f, size * 0.86f, kInk, angle);
    r.ellipse(c, size * 1.02f, size * 0.7f, rgb(0x5A1230), angle);
    if (open > 0.05f) {
        r.glow(c, size * (2.0f + 1.4f * charge), iris.alpha(0.35f * open + 0.4f * charge));
        r.ellipse(c, size * 0.8f, size * 0.56f * open, rgb(0xB01830), angle);  // bloodshot round the iris
        const Vec2 p = c + look * (size * 0.22f);
        r.ellipse(p, size * 0.48f, size * 0.5f * open, iris, angle);
        r.ellipse(p, size * 0.11f, size * 0.46f * open, kInk, angle);
        r.ellipse(p + Vec2{-size * 0.22f, -size * 0.18f * open}, size * 0.09f, size * 0.09f, kWhite);
    } else {
        r.line(at(-0.8f, 0.0f), at(0.8f, 0.0f), 4.0f, kInk);
        for (int i = -2; i <= 2; ++i) r.line(at(i * 0.3f - 0.07f, -0.22f), at(i * 0.3f + 0.07f, 0.22f), 3.0f, bone);
    }
    for (int i = 0; i < 12; ++i) {  // fangs round the lid, longer as it opens
        const float a = kTau * (i + 0.5f) / 12.0f;
        const float in = lerp(0.9f, 0.52f + 0.1f * (i % 2), open);
        const Vec2 fang[3] = {at(std::cos(a - 0.17f) * 1.05f, std::sin(a - 0.17f) * 0.74f),
                              at(std::cos(a) * in, std::sin(a) * in * 0.7f),
                              at(std::cos(a + 0.17f) * 1.05f, std::sin(a + 0.17f) * 0.74f)};
        r.polygon(fang, 3, bone);
    }
    if (open > 0.05f) {  // a heavy brow, lowest toward the body
        auto rim = [&](float x) { return -0.36f - 0.26f * side * x; };
        const Vec2 brow[4] = {at(-1.15f, rim(-1.15f)), at(1.15f, rim(1.15f)), at(0.6f, -1.02f), at(-0.6f, -1.02f)};
        r.polygon(brow, 4, lid);
        r.line(brow[0], brow[1], 6.0f, kInk);
    }
}

// A jagged spark between two points, new every few frames.
void spark(Renderer& r, Vec2 a, Vec2 b, float time, float width, Color color) {
    const Vec2 d = b - a, n = normalize(Vec2{-d.y, d.x});
    const float tick = std::floor(time * 24.0f);
    Vec2 last = a;
    for (int i = 1; i <= 6; ++i) {
        const float jag = i == 6 ? 0.0f : std::sin(tick * 7.31f + i * 12.9f) * length(d) * 0.11f;
        const Vec2 next = lerp(a, b, i / 6.0f) + n * jag;
        r.line(last, next, width, color);
        last = next;
    }
}

}  // namespace

void moth(Renderer& r, const Boss& b, Vec2 c, float R, Vec2 look, float time, Tint tint) {
    const Pose pose = poseOf(b);
    const Color membrane = tint(0x160C24), edge = tint(0x5A3878), hindIn = tint(0x10081C), hindOut = tint(0x452756),
                bone = tint(0xDCD3BE), old = tint(0x8F8574), chitin = tint(0x1C1428), shell = tint(0x3B2B50),
                ash = tint(0x8C85A0), ashDim = tint(0x574E6E);
    const Color storm = rgb(0x9FF4FF);
    const Color iris = tint(b.phase >= 2 ? 0xFF3B30 : b.phase == 1 ? 0xFF6A2A : 0xFFB12E);
    const float beat = std::sin(time * pose.rate);
    const bool acting = b.state == 2;
    const bool stooping = acting && b.pattern == 0 && (b.step == 2 || b.step == 4);
    const int plunge = acting && b.pattern == 4 ? b.step % 5 : -1;
    const float heading = look.x > 0 ? 1.0f : -1.0f;

    r.glow(c, R * 3.6f, rgb(0x12081F).alpha(0.55f));  // it darkens the air about it
    r.glow(c, R * 2.0f, rgb(0x7C4DBA).alpha(0.28f));

    if (acting && b.pattern == 2 && b.step > 0) {  // the gale itself
        for (int i = 0; i < 26; ++i) {
            const float s = std::fmod(time * (1.3f + (i % 3) * 0.25f) + i * 0.137f, 1.0f);
            const Vec2 p = c + Vec2{heading * (R * 1.6f + s * 1500.0f),
                                    (i * 47 % 520) - 230.0f + std::sin(s * 9.0f + i) * 16.0f};
            const float fade = std::sin(s * kPi);
            r.line(p, p - Vec2{heading * (70.0f + (i % 4) * 30.0f), 0.0f}, 3.0f + (i % 3),
                   (i % 4 ? kWhite : storm).alpha(0.55f * fade));
        }
    }
    if (stooping) {  // what it leaves behind in the air
        for (int i = 0; i < 7; ++i) {
            const Vec2 p = c + Vec2{-heading * R * 1.2f, R * (i - 3) * 0.33f};
            r.line(p, p - Vec2{heading * R * (2.2f + (i * 5 % 3) * 0.7f), 0.0f}, 7.0f,
                   rgb(0xC79BFF).alpha(0.35f));
        }
    }

    const float unrest = b.wear() * 0.24f;  // torn further as it is hurt
    for (const float side : {-1.0f, 1.0f}) {
        auto wingAt = [&](float rootX, float rootY, float lag) {
            return [=, &c](float x, float y) {
                const float qx = x - rootX, qy = y - rootY;
                const float a = pose.lift * lag + std::sin(time * pose.rate - qx * 0.45f) * pose.beat * (0.5f + qx / 3.5f);
                const float cs = std::cos(a), sn = std::sin(a);
                return c + Vec2{side * R * (rootX + qx * cs - qy * sn) * pose.reach, R * (rootY + qx * sn + qy * cs)};
            };
        };
        auto membraneOf = [&](const Vec2* p, int n, Vec2 middle, Color in, Color out) {
            trace(r, p, n, 11.0f, kInk);
            blob(r, middle, p, n, in, out);
            trace(r, p, n, 2.5f, out);
        };

        // Hind wing, trailing two ragged ribbons.
        const auto low = wingAt(0.3f, 0.1f, 0.6f);
        for (int i = 0; i < 2; ++i) {
            const float wave = std::sin(time * 3.4f + i * 1.9f + side) * 0.28f;
            const Vec2 from = low(1.35f + i * 0.55f, 1.4f - i * 0.25f),
                       bend = low(1.6f + i * 0.9f - wave, 2.4f - i * 0.2f), tip = low(1.3f + i * 1.2f + wave, 3.05f - i * 0.4f);
            curve(r, from, bend, tip, 22.0f, 7.0f, kInk);
            curve(r, from, bend, tip, 13.0f, 2.0f, hindOut);
            r.glow(tip, R * 0.2f, storm.alpha(0.5f));
        }
        const Vec2 hind[11] = {low(0.25f, -0.05f), low(1.45f, 0.0f),  low(2.4f, 0.35f), low(2.65f, 1.05f),
                               low(2.0f - unrest, 0.92f), low(2.15f, 1.65f), low(1.6f, 1.35f - unrest),
                               low(1.3f, 1.95f),   low(1.0f, 1.25f),  low(0.5f, 1.2f),  low(0.25f, 0.45f)};
        membraneOf(hind, 11, low(1.2f, 0.65f), hindIn, hindOut);
        for (const int tip : {3, 5, 7}) r.line(low(0.4f, 0.15f), hind[tip], 3.5f, old);
        wingEye(r, low(1.5f, 0.72f), R * 0.25f, std::atan2(side * 0.3f, 1.0f), pose.eyes, 0.0f, look, iris, bone, side, hindOut);

        // Fore wing: hooked at the tip, scalloped and torn behind.
        const auto up = wingAt(0.25f, -0.3f, 1.0f);
        const Vec2 fore[16] = {up(0.2f, -0.5f),   up(0.9f, -1.45f),   up(1.85f, -2.08f),  up(2.9f, -2.25f),
                               up(3.65f, -1.98f), up(4.05f, -1.2f),   up(3.5f, -1.42f),   up(3.15f, -0.95f),
                               up(3.35f, -0.4f),  up(2.65f + unrest, -0.72f), up(2.7f, 0.05f), up(2.1f, -0.45f - unrest),
                               up(1.8f, 0.3f),    up(1.35f, -0.18f - unrest), up(0.75f, 0.24f), up(0.25f, 0.05f)};
        membraneOf(fore, 16, up(1.7f, -0.95f), membrane, edge);
        for (int i = 0; i < static_cast<int>(b.wear() * 5.5f); ++i) {  // rips that add up
            static constexpr float kRip[5][2] = {{1.5f, -1.2f}, {2.9f, -1.75f}, {2.3f, -0.9f}, {3.2f, -1.25f}, {1.1f, -0.55f}};
            const float x = kRip[i][0], y = kRip[i][1];
            const Vec2 rip[4] = {up(x, y), up(x + 0.22f, y + 0.08f), up(x + 0.2f, y + 0.26f), up(x + 0.45f, y + 0.38f)};
            trace(r, rip, 4, 11.0f, kInk, false);
            trace(r, rip, 4, 3.0f, bone, false);
        }
        for (const int tip : {5, 8, 10, 12, 14}) {  // veins, lit when the storm is in them
            const Vec2 root = up(0.4f, -0.35f), bend = lerp(root, fore[tip], 0.5f) + Vec2{0.0f, -R * 0.22f};
            curve(r, root, bend, fore[tip], 7.0f, 2.0f, old);
            if (pose.charge > 0.0f) {
                const float pulse = 0.5f + 0.5f * std::sin(time * 19.0f + tip);
                curve(r, root, bend, fore[tip], 4.0f, 1.5f, storm.alpha(pose.charge * pulse));
            }
        }
        for (int i = 0; i < 5; ++i) {  // pale blotches like a skull's teeth along the hem
            const Vec2 p = lerp(fore[8 + i], up(1.9f, -0.8f), 0.2f);
            r.ellipse(p, R * 0.07f, R * 0.07f, ash.alpha(0.8f));
        }
        // The arm of bone the membrane hangs from, with its claws.
        for (int i = 0; i < 5; ++i) r.line(fore[i], fore[i + 1], 22.0f - i * 2.5f, kInk);
        for (int i = 0; i < 5; ++i) r.line(fore[i], fore[i + 1], 12.0f - i * 1.6f, bone);
        for (const int knuckle : {2, 3, 4}) {
            const Vec2 p = fore[knuckle], out = normalize(p - up(1.7f, -0.7f));
            const Vec2 across{-out.y, out.x};
            const Vec2 claw[3] = {p - across * (R * 0.1f), p + out * (R * 0.42f) + across * (side * R * 0.18f),
                                  p + across * (R * 0.1f)};
            shape(r, claw, 3, bone);
            disc(r, p, R * 0.07f, R * 0.07f, old);
        }
        const Vec2 socket = up(2.25f, -1.15f), along = up(2.9f, -1.2f) - up(1.7f, -1.1f);
        const float tilt = std::atan2(along.y * side, std::fabs(along.x));
        const bool aiming = acting && b.pattern == 1 && (b.step % 2 ? -1.0f : 1.0f) == side;
        const float ready = aiming ? saturate(1.0f - b.timer / 0.85f) : 0.0f;
        wingEye(r, socket, R * (0.46f + 0.1f * ready), tilt, pose.eyes, ready, look, iris, bone, side, edge);
        if (ready > 0.0f) r.ring(socket, R * (1.5f - ready), 4.0f, storm.alpha(ready));
    }

    // Legs: three a side, jointed and hooked, never quite still.
    for (const float side : {-1.0f, 1.0f}) {
        for (int i = 0; i < 3; ++i) {
            const float twitch = std::sin(time * (5.0f + i) + i * 2.0f + side) * 0.07f;
            const Vec2 root = c + Vec2{side * R * 0.3f, R * (0.05f + i * 0.2f)};
            Vec2 knee = c + Vec2{side * R * (1.15f - i * 0.08f), R * (-0.05f + i * 0.42f + twitch)};
            Vec2 foot = c + Vec2{side * R * (0.92f + i * 0.14f + twitch), R * (0.85f + i * 0.4f)};
            if (plunge == 3 || plunge == 2) {  // talons set to strike
                knee = c + Vec2{side * R * (0.9f - i * 0.15f), R * (0.35f + i * 0.35f)};
                foot = c + Vec2{side * R * (0.75f - i * 0.22f), R * (1.45f + i * 0.2f)};
            } else if (stooping) {
                foot = foot + Vec2{heading * R * 0.8f, -R * 0.25f};
                knee = knee + Vec2{heading * R * 0.25f, 0.0f};
            }
            r.line(root, knee, 20.0f, kInk);
            r.line(knee, foot, 15.0f, kInk);
            r.line(root, knee, 10.0f, shell);
            r.line(knee, foot, 7.0f, ashDim);
            disc(r, knee, R * 0.07f, R * 0.07f, old);
            for (const float toe : {-0.55f, 0.55f}) {
                const Vec2 mid = foot + Vec2{toe * R * 0.24f, R * 0.14f};
                curve(r, foot, mid, mid + Vec2{-toe * R * 0.08f, R * 0.2f}, 9.0f, 2.0f, bone);
            }
        }
    }

    // The abdomen: ribbed plates over something that glows, ending in a sting.
    const float sway = std::sin(time * 2.3f) * 0.028f - (stooping ? heading * 0.06f : 0.0f);
    Vec2 end = c;
    for (int i = 0; i < 6; ++i) {
        const Vec2 p = c + Vec2{R * sway * i * i, R * (0.42f + 0.25f * i)};
        const float w = R * (0.52f - 0.065f * i);
        r.glow(p, w * 1.5f, storm.alpha(0.2f + 0.12f * std::sin(time * 5.0f - i)));
        disc(r, p, w, R * 0.18f, chitin);
        r.line(p + Vec2{-w * 0.85f, -2.0f}, p + Vec2{0.0f, R * 0.1f}, 5.0f, old);
        r.line(p + Vec2{0.0f, R * 0.1f}, p + Vec2{w * 0.85f, -2.0f}, 5.0f, old);
        for (const float side : {-1.0f, 1.0f}) {
            const Vec2 quill[3] = {p + Vec2{side * w * 0.8f, -R * 0.08f}, p + Vec2{side * (w + R * 0.22f), R * 0.16f},
                                   p + Vec2{side * w * 0.75f, R * 0.08f}};
            shape(r, quill, 3, shell);
        }
        end = p;
    }
    const Vec2 sting[3] = {end + Vec2{-R * 0.13f, R * 0.08f}, end + Vec2{R * sway * 14.0f, R * 0.66f},
                           end + Vec2{R * 0.13f, R * 0.08f}};
    shape(r, sting, 3, bone);
    r.glow(sting[1], R * 0.28f, rgb(0xB6FF6A).alpha(0.7f));

    // A mane of ashen bristles.
    disc(r, c, R * 0.62f, R * 0.56f, chitin);
    for (int i = 0; i < 15; ++i) {
        const float a = kPi * (0.86f + 1.28f * i / 14.0f), len = R * (0.82f + 0.24f * (i % 2));
        const float shiver = std::sin(time * 6.0f + i * 1.7f) * 0.04f;
        const Vec2 base = c + Vec2{std::cos(a) * R * 0.42f, std::sin(a) * R * 0.3f - R * 0.08f};
        const Vec2 bristle[3] = {base + fromAngle(a - 1.5f) * (R * 0.14f), base + fromAngle(a + shiver) * len * 0.72f,
                                 base + fromAngle(a + 1.5f) * (R * 0.14f)};
        shape(r, bristle, 3, i % 2 ? ashDim : ash);
    }
    for (int i = -3; i <= 3; ++i) {  // and a ragged bib under the chin
        const Vec2 top = c + Vec2{i * R * 0.15f, -R * 0.08f};
        const Vec2 tuft[3] = {top + Vec2{-R * 0.12f, 0.0f}, top + Vec2{R * 0.12f, 0.0f},
                              top + Vec2{i * R * 0.04f, R * (0.48f - std::abs(i) * 0.06f)}};
        shape(r, tuft, 3, i % 2 ? ash : ashDim);
    }

    // Antennae: swept horns of bone combed with barbs.
    const Vec2 h = c + Vec2{look.x * R * 0.08f, -R * 0.52f + beat * 3.0f};
    Vec2 tips[2];
    for (const float side : {-1.0f, 1.0f}) {
        const Vec2 root = h + Vec2{side * R * 0.2f, -R * 0.35f}, bend = h + Vec2{side * R * 0.45f, -R * 1.75f},
                   tip = h + Vec2{side * R * 1.55f, -R * 1.28f + std::sin(time * 2.7f + side) * R * 0.09f};
        tips[side > 0] = tip;
        if (side > 0.0f && b.phase >= 2) {  // one feeler snapped
            const Vec2 stump = lerp(root, bend, 0.5f);
            tips[1] = stump;
            r.line(root, stump, R * 0.13f + 7.0f, kInk);
            r.line(root, stump, R * 0.13f, bone);
            continue;
        }
        tendril(r, root, bend, tip, R * 0.13f, 4.0f, bone);
        for (int i = 2; i < 9; ++i) {
            const float t = i / 9.0f;
            const Vec2 p = lerp(lerp(root, bend, t), lerp(bend, tip, t), t);
            const Vec2 way = normalize(lerp(bend, tip, t) - lerp(root, bend, t));
            const Vec2 out = Vec2{way.y, -way.x} * side;
            r.line(p, p + (out + way * 0.5f) * (R * (0.34f - 0.025f * i)), 4.0f, old);
        }
        r.glow(tip, R * 0.28f, storm.alpha(0.45f + 0.4f * pose.charge));
    }
    if (pose.charge > 0.0f || b.phase >= 2) spark(r, tips[0], tips[1], time, 3.5f, storm.alpha(0.9f));

    // The face: a death's head whose jaw parts down the middle.
    r.push();
    r.scale(1.3f, h);
    const float maw = pose.maw * (0.85f + 0.15f * std::sin(time * 31.0f));
    r.ellipse(h + Vec2{0.0f, R * 0.24f}, R * 0.24f, R * (0.12f + 0.22f * maw), rgb(0x4A0A20));
    if (maw > 0.3f) r.glow(h + Vec2{0.0f, R * 0.28f}, R * 0.4f, iris.alpha(0.6f * maw));
    for (const float side : {-1.0f, 1.0f}) {
        auto jaw = [&](float x, float y) {
            const float a = -side * maw * 0.7f, cs = std::cos(a), sn = std::sin(a);
            const float qx = side * x - side * 0.34f, qy = y - 0.08f;
            return h + Vec2{side * 0.34f + qx * cs - qy * sn, 0.08f + qx * sn + qy * cs} * R;
        };
        const Vec2 half[4] = {jaw(0.4f, 0.06f), jaw(0.3f, 0.38f), jaw(0.04f, 0.6f), jaw(0.08f, 0.24f)};
        shape(r, half, 4, old);
        for (int i = 0; i < 3; ++i) {  // fangs
            const Vec2 fang[3] = {jaw(0.28f - i * 0.08f, 0.22f + i * 0.05f), jaw(0.2f - i * 0.08f, 0.27f + i * 0.05f),
                                  jaw(0.2f - i * 0.07f, 0.06f + i * 0.08f)};
            r.polygon(fang, 3, bone);
        }
        curve(r, jaw(0.36f, 0.2f), jaw(0.62f, 0.55f), jaw(0.16f, 0.82f), 11.0f, 2.0f, bone);  // pincer
    }
    const Vec2 skull[9] = {h + Vec2{-0.2f, -0.46f} * R,  h + Vec2{0.2f, -0.46f} * R, h + Vec2{0.46f, -0.24f} * R,
                           h + Vec2{0.48f, 0.04f} * R,   h + Vec2{0.26f, 0.16f} * R, h + Vec2{0.0f, 0.22f} * R,
                           h + Vec2{-0.26f, 0.16f} * R,  h + Vec2{-0.48f, 0.04f} * R, h + Vec2{-0.46f, -0.24f} * R};
    shape(r, skull, 9, bone);
    r.line(skull[2], skull[3], 6.0f, old);
    r.line(skull[3], skull[4], 6.0f, old);
    for (const float side : {-1.0f, 1.0f}) {
        const Vec2 hole[4] = {h + Vec2{side * 0.42f, -0.24f} * R, h + Vec2{side * 0.07f, -0.06f} * R,
                              h + Vec2{side * 0.16f, 0.06f} * R, h + Vec2{side * 0.4f, -0.01f} * R};
        r.polygon(hole, 4, kInk);
        const Vec2 pin = h + Vec2{side * 0.25f, -0.06f} * R + look * (R * 0.05f);
        r.glow(pin, R * 0.34f, iris.alpha(0.85f));
        r.ellipse(pin, R * 0.065f, R * 0.065f, iris);
        r.ellipse(pin, R * 0.025f, R * 0.025f, kWhite);
    }
    const Vec2 nose[3] = {h + Vec2{-0.06f, 0.09f} * R, h + Vec2{0.06f, 0.09f} * R, h + Vec2{0.0f, -0.03f} * R};
    r.polygon(nose, 3, kInk);
    const Vec2 crack[4] = {h + Vec2{0.08f, -0.45f} * R, h + Vec2{0.0f, -0.3f} * R, h + Vec2{0.09f, -0.22f} * R,
                           h + Vec2{0.03f, -0.1f} * R};
    trace(r, crack, 4, 3.5f, b.phase ? kInk : old, false);
    if (b.phase >= 2) {
        const Vec2 rift[3] = {h + Vec2{-0.32f, -0.4f} * R, h + Vec2{-0.18f, -0.28f} * R, h + Vec2{-0.28f, -0.17f} * R};
        trace(r, rift, 3, 5.0f, iris, false);
    }

    r.pop();
    if (pose.maw > 0.85f && (b.state != 1 || b.roar > 0.0f)) {  // the shriek
        for (int i = 0; i < 3; ++i) {
            const float s = std::fmod(time * 1.8f + i / 3.0f, 1.0f);
            r.ring(h + Vec2{0.0f, R * 0.25f}, R * (0.5f + 2.6f * s), 5.0f * (1.0f - s) + 1.0f,
                   rgb(0xE9D6FF).alpha(0.5f * (1.0f - s)));
        }
    }
    // Scale dust sifting off it.
    for (int i = 0; i < 24; ++i) {
        const float s = std::fmod(time * 0.33f + i * 0.161f, 1.0f);
        const Vec2 p = c + Vec2{std::sin(i * 12.9f) * R * 3.1f + std::sin(time + i) * 12.0f, R * (-0.6f + 3.2f * s)};
        const float size = 2.5f + (i % 3) * 1.5f;
        r.ellipse(p, size, size, (i % 3 ? rgb(0xC79BFF) : storm).alpha(0.75f * std::sin(s * kPi)));
    }

    // The warnings of the stoop and of the plunge.
    if (acting && b.pattern == 0 && (b.step == 1 || b.step == 3)) {
        for (int i = 0; i < 4; ++i) {
            const float x = c.x + heading * (R * 4.6f + i * 46.0f);
            const Color color = rgb(0xFF5A6E).alpha(0.45f + 0.45f * std::sin(time * 14.0f - i * 1.5f));
            r.line({x - heading * 20.0f, c.y - 36.0f}, {x + heading * 16.0f, c.y}, 12.0f, color);
            r.line({x + heading * 16.0f, c.y}, {x - heading * 20.0f, c.y + 36.0f}, 12.0f, color);
        }
    }
    if (plunge == 1 || plunge == 2) {
        const float x = plunge == 2 ? b.anchor.x * kTile : c.x;
        const float floor = b.anchor.y * kTile + R * 0.75f;  // the anchor is set at the lock
        if (plunge == 2) {
            const float blink = 0.6f + 0.4f * std::sin(time * 28.0f);
            const Color red = rgb(0xFF3B50).alpha(blink);
            r.ellipse({x, floor - 5.0f}, R * 1.25f, 13.0f, kInk.alpha(0.6f));  // its shadow
            r.glow({x, floor - 20.0f}, R * 1.5f, red.alpha(0.7f * blink));
            r.line({x - R * 1.25f, floor - 4.0f}, {x + R * 1.25f, floor - 4.0f}, 8.0f, red);
            for (float y = c.y + R * 2.5f; y < floor - 110.0f; y += 62.0f) {  // chevrons running down to it
                r.line({x - 22.0f, y}, {x, y + 20.0f}, 7.0f, red);
                r.line({x, y + 20.0f}, {x + 22.0f, y}, 7.0f, red);
            }
            for (int i = -1; i <= 1; ++i) {  // talon cuts
                const float at = x + i * R * 0.7f;
                r.line({at - 22.0f, floor - 88.0f}, {at + 12.0f, floor - 12.0f}, 14.0f, kInk);
                r.line({at - 22.0f, floor - 88.0f}, {at + 12.0f, floor - 12.0f}, 7.0f, red);
            }
        }
    }
}

}  // namespace ember::guardians
