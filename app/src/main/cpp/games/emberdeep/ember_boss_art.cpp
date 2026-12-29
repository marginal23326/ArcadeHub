// The four guardians and how they come apart. Shapes are inked (a dark copy a
// little larger underneath) and lit from the upper left.

#include <algorithm>
#include <cmath>

#include "games/emberdeep/ember_art.h"

namespace ember {
namespace {

constexpr Color kInk = rgb(0x140C18);
constexpr Color kWhite = rgb(0xFFFFFF);
constexpr Color kBone = rgb(0xFFF0D2);
constexpr Color kFire = rgb(0xFF7A45);
constexpr Color kFireHot = rgb(0xFFD36B);
constexpr float kLine = 5.0f;  // ink width

// How a hit or a frost shows on a guardian's colours.
struct Tint {
    bool flash, slow;
    Color operator()(uint32_t hex) const {
        const Color c = rgb(hex);
        if (flash) return mix(c, kWhite, 0.7f);
        return slow ? mix(c, rgb(0x9FE3FF), 0.35f) : c;
    }
};

// A convex polygon with an ink outline.
void shape(Renderer& r, const Vec2* points, int count, Color fill) {
    Vec2 middle{}, out[16];
    for (int i = 0; i < count; ++i) middle = middle + points[i] * (1.0f / count);
    for (int i = 0; i < count; ++i) out[i] = points[i] + normalize(points[i] - middle) * kLine;
    r.polygon(out, count, kInk);
    r.polygon(points, count, fill);
}

void disc(Renderer& r, Vec2 c, float rx, float ry, Color fill, float angle = 0.0f) {
    r.ellipse(c, rx + kLine, ry + kLine, kInk, angle);
    r.ellipse(c, rx, ry, fill, angle);
}

// A tapering curve from `a` to `c`, bent toward `b`.
void tendril(Renderer& r, Vec2 a, Vec2 b, Vec2 c, float from, float to, Color fill) {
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
void petal(Renderer& r, Vec2 base, float angle, float length_, float width, Color fill, Color vein) {
    const Vec2 along = fromAngle(angle), side{-along.y, along.x};
    auto at = [&](float t, float w) { return base + along * (length_ * t) + side * (width * w); };
    const Vec2 p[10] = {at(0.0f, 0.0f),  at(0.14f, 0.6f),  at(0.34f, 0.96f), at(0.55f, 0.95f), at(0.78f, 0.6f),
                        at(1.0f, 0.0f),  at(0.78f, -0.6f), at(0.55f, -0.95f), at(0.34f, -0.96f), at(0.14f, -0.6f)};
    shape(r, p, 10, fill);
    r.line(at(0.1f, 0.0f), at(0.72f, 0.0f), width * 0.14f, vein);
}

// A long crystal, one half lit and one in shadow.
void shard(Renderer& r, Vec2 c, float angle, float length_, float width, Color light, Color dark) {
    const Vec2 up = fromAngle(angle - kPi * 0.5f), side{-up.y, up.x};
    const Vec2 tip = c + up * (length_ * 0.5f), foot = c - up * (length_ * 0.5f);
    const Vec2 a = c + up * (length_ * 0.18f) - side * width, b = c + up * (length_ * 0.18f) + side * width;
    const Vec2 whole[4] = {tip, b, foot, a};
    shape(r, whole, 4, dark);
    const Vec2 lit[3] = {tip, foot, a};
    r.polygon(lit, 3, light);
}

// An eye narrowed in anger; `side` is which one, so the pair frowns inward.
void glare(Renderer& r, Vec2 c, float size, float side, Vec2 look, Color color) {
    r.glow(c, size * 3.0f, color.alpha(0.45f));
    disc(r, c, size * 1.25f, size * 0.78f, color, -side * 0.38f);
    r.ellipse(c + look * (size * 0.4f), size * 0.22f, size * 0.62f, kInk);
    r.ellipse(c + Vec2{-size * 0.45f, -size * 0.22f}, size * 0.18f, size * 0.18f, kWhite);
}

// --- Bramble Matron: a carnivorous bloom rooted in thorns --------------------

void bramble(Renderer& r, const Boss& b, Vec2 c, float R, Vec2 look, float time, Tint tint) {
    const float floor = c.y + R;
    const Color vine = tint(0x3E7A3D), thorn = tint(0xD9C9A0), leaf = tint(0x2F6B45), vein = tint(0x8CCB72);
    r.glow(c, R * 2.3f, rgb(0xD1527C).alpha(0.2f));

    for (float side : {-1.0f, 1.0f}) {
        for (int k = 0; k < 2; ++k) {
            const float sway = std::sin(time * 1.7f + k * 2.3f + side) * 16.0f;
            const Vec2 a{c.x + side * R * 0.45f, floor - 14.0f};
            const Vec2 m{c.x + side * R * (k ? 1.9f : 1.55f), c.y - R * (k ? 1.35f : -0.15f)};
            const Vec2 e{c.x + side * R * (k ? 1.3f : 2.05f) + sway, c.y - R * (k ? 1.4f : 0.05f) + sway * 0.6f};
            tendril(r, a, m, e, 28.0f, 8.0f, vine);
            for (float t : {0.32f, 0.55f, 0.76f}) {
                const Vec2 p = lerp(lerp(a, m, t), lerp(m, e, t), t);
                const Vec2 d = normalize(lerp(m, e, t) - lerp(a, m, t));
                const Vec2 n = Vec2{d.y, -d.x} * side;
                const Vec2 spike[3] = {p - d * 9.0f, p + n * 30.0f + d * 6.0f, p + d * 9.0f};
                shape(r, spike, 3, thorn);
            }
            petal(r, e, std::atan2(e.y - m.y, e.x - m.x), 40.0f, 15.0f, tint(0xC44270), tint(0xFF9BB8));
        }
    }
    for (float side : {-1.0f, 1.0f}) {
        const float base = side < 0 ? kPi : 0.0f;
        petal(r, {c.x, floor - 22.0f}, base - side * 0.02f, R * 1.55f, R * 0.25f, leaf, vein);
        petal(r, {c.x, floor - 26.0f}, base - side * 0.42f, R * 1.15f, R * 0.24f, tint(0x45894F), vein);
    }

    const float breathe = std::sin(time * 2.4f);
    const Vec2 head{c.x, c.y - R * 0.06f + breathe * 4.0f};
    for (int i = 0; i < 8; ++i) {  // the outer bloom
        const float a = -kPi * 1.16f + i * kPi * 1.32f / 7 + std::sin(time * 1.3f + i) * 0.05f;
        petal(r, head, a, R * 1.42f, R * 0.31f, tint(0x8E2450), tint(0xC44270));
    }
    for (int i = 0; i < 7; ++i) {  // the inner
        const float a = -kPi * 1.08f + i * kPi * 1.16f / 6 + std::sin(time * 1.6f + i) * 0.05f;
        petal(r, head, a, R * 1.13f, R * 0.27f, tint(0xD94F7D), tint(0xFFA6C0));
    }
    disc(r, head, R * 0.77f, R * 0.72f, tint(0x5C9B4C));
    r.ellipse(head + Vec2{-R * 0.14f, -R * 0.2f}, R * 0.52f, R * 0.42f, tint(0x76B65A));
    for (const Vec2 spot : {Vec2{-0.55f, 0.05f}, Vec2{0.58f, -0.05f}, Vec2{0.08f, -0.55f}, Vec2{0.42f, -0.45f}}) {
        r.ellipse(head + spot * R, R * 0.07f, R * 0.06f, tint(0x3E7A3D));
    }

    // The maw gapes to strike, and in its death throes.
    const float open = b.beaten() || b.state == 2 ? 1.0f : 0.4f + 0.12f * breathe;
    const Vec2 mouth{head.x, head.y + R * 0.27f};
    const float rx = R * 0.55f, ry = R * (0.14f + 0.22f * open);
    disc(r, mouth, rx + 8.0f, ry + 8.0f, tint(0xB03A66));
    r.ellipse(mouth, rx, ry, tint(0x35081C));
    r.ellipse(mouth + Vec2{0.0f, ry * 0.45f}, rx * 0.5f, ry * 0.42f, tint(0xE0607F));
    for (int row : {-1, 1}) {
        const int count = row < 0 ? 6 : 5;
        for (int i = 0; i < count; ++i) {
            const float u = (i - (count - 1) * 0.5f) / count * 1.8f;
            const Vec2 p{mouth.x + u * rx, mouth.y + row * ry * std::sqrt(1.0f - u * u)};
            const Vec2 tooth[3] = {p + Vec2{-9.0f, 0.0f}, p + Vec2{0.0f, -row * ry * (i % 2 ? 0.55f : 0.8f)},
                                   p + Vec2{9.0f, 0.0f}};
            r.polygon(tooth, 3, kBone);
        }
    }
    for (float side : {-1.0f, 1.0f}) {
        const Vec2 eye = head + Vec2{side * R * 0.3f, -R * 0.2f};
        glare(r, eye, R * 0.13f, side, look, tint(0xFFD24A));
        r.line(eye + Vec2{-side * R * 0.16f, -R * 0.08f}, eye + Vec2{side * R * 0.2f, -R * 0.23f}, 11.0f, kInk);
        const Vec2 horn[3] = {head + Vec2{side * R * 0.18f, -R * 0.62f}, head + Vec2{side * R * 0.5f, -R * 1.12f},
                              head + Vec2{side * R * 0.45f, -R * 0.5f}};
        shape(r, horn, 3, thorn);
    }
}

// --- Prism Warden: a watching gem among its own splinters --------------------

void prism(Renderer& r, const Boss& b, Vec2 c, float R, Vec2 look, float time, Tint tint, bool real) {
    const Color light = tint(0xC3CBFF), mid = tint(0x7F8CFF), dark = tint(0x434BA6);
    c.y += std::sin(time * 2.0f) * 5.0f;
    r.glow(c, R * 2.5f, mid.alpha(0.35f));
    for (int i = 0; i < 3; ++i) {
        r.arc(c, R * 1.62f, 5.0f, time * 0.7f + kTau * i / 3, 1.25f, mid.alpha(0.7f), true);
        r.arc(c, R * 1.86f, 3.0f, -time * 0.45f + kTau * i / 3, 0.6f, light.alpha(0.45f), true);
    }
    for (float side : {-1.0f, 1.0f}) {  // two blades held like hands
        const Vec2 at = c + Vec2{side * R * 1.38f, R * 0.2f + std::sin(time * 2.4f + side) * 13.0f};
        shard(r, at, side * (b.state == 2 ? -0.75f : 0.3f), R * 1.25f, R * 0.2f, light, dark);
    }
    for (int i = -1; i <= 1; ++i) {  // crown
        const Vec2 at = c + Vec2{i * R * 0.56f, -R * (i ? 1.16f : 1.45f) + std::sin(time * 3.0f + i) * 4.0f};
        shard(r, at, i * 0.42f, R * (i ? 0.52f : 0.7f), R * 0.12f, light, mid);
    }
    shard(r, c + Vec2{0.0f, R * 1.52f}, kPi, R * 0.55f, R * 0.13f, mid, dark);

    static constexpr float kGem[6][2] = {{0.0f, -1.18f}, {0.86f, -0.45f}, {0.64f, 0.56f},
                                         {0.0f, 1.18f},  {-0.64f, 0.56f}, {-0.86f, -0.45f}};
    Vec2 outer[6], inner[6];
    for (int i = 0; i < 6; ++i) {
        outer[i] = c + Vec2{kGem[i][0], kGem[i][1]} * R;
        inner[i] = c + Vec2{kGem[i][0], kGem[i][1]} * (R * 0.6f);
    }
    shape(r, outer, 6, mid);
    for (int i = 0; i < 6; ++i) {
        const int j = (i + 1) % 6;
        const Vec2 facing = normalize((outer[i] + outer[j]) * 0.5f - c);
        const float lit = 0.5f - 0.3f * facing.x - 0.4f * facing.y;
        r.quad(outer[i], outer[j], inner[j], inner[i], mix(dark, light, lit));
        r.line(outer[i], inner[i], 3.0f, light.alpha(0.6f));
    }
    r.polygon(inner, 6, tint(0x5B66D6));

    const Vec2 eye[6] = {c + Vec2{-0.5f, 0.0f} * R,  c + Vec2{-0.22f, -0.25f} * R, c + Vec2{0.22f, -0.25f} * R,
                         c + Vec2{0.5f, 0.0f} * R,   c + Vec2{0.22f, 0.25f} * R,   c + Vec2{-0.22f, 0.25f} * R};
    shape(r, eye, 6, tint(0xEEF1FF));
    const Vec2 iris = c + look * (R * 0.11f);
    r.ellipse(iris, R * 0.22f, R * 0.22f, b.state == 2 ? tint(0xE24BD0) : tint(0x3A3FD0));
    r.ellipse(iris, R * 0.06f, R * 0.18f, kInk);
    r.ellipse(iris + Vec2{-R * 0.09f, -R * 0.09f}, R * 0.05f, R * 0.05f, kWhite);
    if (real) {  // only the true one glints
        const float s = 18.0f + 9.0f * std::sin(time * 8.0f);
        const Vec2 g{c.x + R * 0.42f, c.y - R * 0.68f};
        r.quad({g.x, g.y - s}, {g.x + 4.0f, g.y}, {g.x, g.y + s}, {g.x - 4.0f, g.y}, kWhite);
        r.quad({g.x - s, g.y}, {g.x, g.y - 4.0f}, {g.x + s, g.y}, {g.x, g.y + 4.0f}, kWhite);
    }
}

// --- Forge Colossus: a walking furnace ---------------------------------------

void forge(Renderer& r, const Boss& b, Vec2 c, float R, Vec2 look, float time, Tint tint) {
    const float floor = c.y + R;
    const Color iron = tint(0x5A4650), plate = tint(0x8A6B70), shine = tint(0xB8949A), deep = tint(0x3A2A34);
    const float bob = std::sin(time * 2.6f) * 3.0f;
    auto at = [&](float x, float y) { return Vec2{c.x + x * R, c.y + y * R + bob}; };
    auto rivet = [&](Vec2 p) { disc(r, p, 4.0f, 4.0f, shine); };

    if (b.pattern == 0 && b.state == 2) {  // the magnet at work: rings closing in
        for (int i = 0; i < 3; ++i) {
            const float t = std::fmod(time * 1.3f + i / 3.0f, 1.0f);
            r.ring(c, R * (3.8f - 2.6f * t), 6.0f, rgb(0x9FB4FF).alpha(0.55f * t));
        }
    }
    for (float side : {-1.0f, 1.0f}) {  // legs
        const Vec2 leg[4] = {at(side * 0.2f, 0.3f), at(side * 0.66f, 0.3f), {c.x + side * R * 0.74f, floor - R * 0.16f},
                             {c.x + side * R * 0.34f, floor - R * 0.16f}};
        shape(r, leg, 4, iron);
        const Vec2 foot[4] = {{c.x + side * R * 0.26f, floor - R * 0.24f}, {c.x + side * R * 0.8f, floor - R * 0.24f},
                              {c.x + side * R * 0.94f, floor - 5.0f}, {c.x + side * R * 0.2f, floor - 5.0f}};
        shape(r, foot, 4, plate);
        disc(r, {c.x + side * R * 0.5f, floor - R * 0.36f}, R * 0.15f, R * 0.13f, plate);
    }
    for (float side : {-1.0f, 1.0f}) {  // chimneys, smoking
        const Vec2 stack[4] = {at(side * 0.5f, -1.28f), at(side * 0.76f, -1.34f), at(side * 0.82f, -0.75f),
                               at(side * 0.48f, -0.75f)};
        shape(r, stack, 4, deep);
        for (int i = 0; i < 3; ++i) {
            const float t = std::fmod(time * 0.6f + i / 3.0f + side * 0.17f + 1.0f, 1.0f);
            r.ellipse(at(side * (0.66f + 0.2f * t), -1.4f - 0.7f * t), 10.0f + 22.0f * t, 10.0f + 20.0f * t,
                      rgb(0x8F7A80).alpha(0.3f * (1.0f - t)));
        }
        r.ellipse(at(side * 0.63f, -1.31f), R * 0.1f, R * 0.04f, kFire);
    }

    const Vec2 torso[6] = {at(-0.66f, -0.9f), at(0.66f, -0.9f), at(1.02f, -0.55f),
                           at(0.6f, 0.45f),   at(-0.6f, 0.45f), at(-1.02f, -0.55f)};
    shape(r, torso, 6, iron);
    r.quad(at(-0.66f, -0.9f), at(0.66f, -0.9f), at(0.86f, -0.66f), at(-0.86f, -0.66f), plate);
    const Vec2 belt[4] = {at(-0.66f, 0.34f), at(0.66f, 0.34f), at(0.58f, 0.58f), at(-0.58f, 0.58f)};
    shape(r, belt, 4, plate);
    for (float x : {-0.42f, 0.0f, 0.42f}) rivet(at(x, 0.46f));
    const Color molten = kFire.alpha(0.6f + 0.4f * std::sin(time * 4.0f));
    for (float side : {-1.0f, 1.0f}) {  // seams glowing through
        r.line(at(side * 0.5f, -0.12f), at(side * 0.66f, -0.34f), 6.0f, molten);
        r.line(at(side * 0.66f, -0.34f), at(side * 0.86f, -0.4f), 5.0f, molten);
        r.line(at(side * 0.45f, 0.1f), at(side * 0.56f, 0.28f), 5.0f, molten);
    }

    const Vec2 fire = at(0.0f, -0.14f);  // the furnace
    disc(r, fire, R * 0.47f, R * 0.45f, shine);
    disc(r, fire, R * 0.36f, R * 0.34f, tint(0x3B0D08));
    r.glow(fire, R * 1.25f, kFire.alpha(0.55f));
    r.ellipse(fire + Vec2{0.0f, R * 0.12f}, R * 0.3f, R * 0.18f, kFire);
    for (int i = -1; i <= 1; ++i) {
        drawFlame(r, fire + Vec2{i * R * 0.15f, R * 0.24f}, R * (i ? 0.2f : 0.3f), time + i, kFire, kFireHot);
    }
    for (int i = -1; i <= 1; ++i) {
        const float x = i * R * 0.17f, h = R * (i ? 0.3f : 0.34f);
        r.line(fire + Vec2{x, -h}, fire + Vec2{x, h}, 8.0f, kInk);
    }
    for (int i = 0; i < 8; ++i) rivet(fire + fromAngle(kTau * (i + 0.5f) / 8) * (R * 0.42f));

    for (float side : {-1.0f, 1.0f}) {  // horns and helm
        const Vec2 horn[3] = {at(side * 0.26f, -1.18f), at(side * 0.66f, -1.55f), at(side * 0.36f, -0.95f)};
        shape(r, horn, 3, tint(0xD9C9A0));
    }
    const Vec2 helm[6] = {at(-0.22f, -1.3f), at(0.22f, -1.3f),  at(0.4f, -1.08f),
                          at(0.32f, -0.72f), at(-0.32f, -0.72f), at(-0.4f, -1.08f)};
    shape(r, helm, 6, plate);
    r.roundRect({at(-0.3f, -1.1f).x, at(0.0f, -1.1f).y, R * 0.6f, R * 0.19f}, 8.0f, kInk);
    for (float side : {-1.0f, 1.0f}) {
        const Vec2 eye = at(side * 0.13f, -1.005f) + look * (R * 0.05f);
        r.glow(eye, 30.0f, kFireHot.alpha(0.6f));
        r.ellipse(eye, R * 0.08f, R * 0.045f, kFireHot, -side * 0.3f);
    }

    // Arms go up to leap and to hurl anvils.
    const bool raised = b.state == 2 && (b.pattern == 2 || (b.pattern == 1 && b.step % 2 == 1 && b.velocity.y < 0));
    for (float side : {-1.0f, 1.0f}) {
        const Vec2 shoulder = at(side * 0.98f, -0.55f);
        const Vec2 elbow = at(side * (raised ? 1.62f : 1.44f), raised ? -0.85f : -0.05f);
        const Vec2 fist = raised ? at(side * 1.35f, -1.5f) : at(side * 1.34f, 0.48f) + Vec2{0.0f, -bob * side * 2.0f};
        tendril(r, shoulder, lerp(shoulder, elbow, 0.5f), elbow, R * 0.3f, R * 0.24f, iron);
        tendril(r, elbow, lerp(elbow, fist, 0.5f), fist, R * 0.26f, R * 0.36f, iron);
        Vec2 knuckles[8];
        for (int i = 0; i < 8; ++i) knuckles[i] = fist + fromAngle(kTau * (i + 0.5f) / 8) * (R * 0.36f);
        shape(r, knuckles, 8, plate);
        r.line(fist + Vec2{-R * 0.22f, 0.0f}, fist + Vec2{R * 0.22f, 0.0f}, 7.0f, molten);
        for (int i = -1; i <= 1; ++i) rivet(fist + Vec2{i * R * 0.17f, R * 0.17f});
        disc(r, shoulder, R * 0.4f, R * 0.33f, plate, side * 0.3f);
        r.ellipse(shoulder + Vec2{-R * 0.08f, -R * 0.1f}, R * 0.23f, R * 0.13f, shine, side * 0.3f);
        const Vec2 spike[3] = {shoulder + Vec2{-R * 0.13f, -R * 0.27f}, shoulder + Vec2{side * R * 0.14f, -R * 0.64f},
                               shoulder + Vec2{R * 0.13f, -R * 0.27f}};
        shape(r, spike, 3, shine);
        rivet(shoulder + Vec2{side * R * 0.2f, R * 0.08f});
    }
}

// --- The Snuffer: a ragged dark wearing the bell that puts flames out --------

// The brass snuffer, `tilt` radians about its own middle.
void bell(Renderer& r, Vec2 c, float R, float tilt, Tint tint) {
    const float cs = std::cos(tilt), sn = std::sin(tilt);
    auto at = [&](float x, float y) {
        return Vec2{c.x + (x * cs - y * sn) * R, c.y + (x * sn + y * cs) * R};
    };
    const Color brass = tint(0xA8894C), shade = tint(0x735A30), shine = tint(0xE8D390);
    tendril(r, at(0.0f, -0.62f), at(0.5f, -1.15f), at(1.12f, -1.12f), R * 0.13f, R * 0.09f, brass);
    r.arc(at(1.14f, -0.96f), R * 0.17f, R * 0.09f, -kPi * 0.55f + tilt, kPi * 1.35f, brass, true);
    const Vec2 body[6] = {at(-0.2f, -0.68f), at(0.2f, -0.68f), at(0.46f, -0.48f),
                          at(0.94f, 0.34f),  at(-0.94f, 0.34f), at(-0.46f, -0.48f)};
    shape(r, body, 6, brass);
    r.quad(at(0.14f, -0.66f), at(0.45f, -0.46f), at(0.9f, 0.32f), at(0.34f, 0.32f), shade);
    r.quad(at(-0.22f, -0.6f), at(-0.08f, -0.6f), at(-0.42f, 0.3f), at(-0.68f, 0.3f), shine);
    r.line(at(-0.62f, -0.12f), at(0.62f, -0.12f), R * 0.045f, shade);
    const Vec2 rim[4] = {at(-1.02f, 0.3f), at(1.02f, 0.3f), at(1.13f, 0.52f), at(-1.13f, 0.52f)};
    shape(r, rim, 4, shine);
    for (float x : {-0.78f, -0.26f, 0.26f, 0.78f}) r.ellipse(at(x, 0.41f), R * 0.04f, R * 0.04f, shade);
    disc(r, at(0.0f, -0.74f), R * 0.13f, R * 0.11f, shine);
}

void snuffer(Renderer& r, const Boss& b, Vec2 c, float R, Vec2 look, float time, Tint tint) {
    const Color dark = tint(0x2A1642), deep = tint(0x160A26), rim = tint(0xB45CE0), pale = tint(0xF3D9FF);
    c.y += std::sin(time * 1.8f) * 6.0f;
    r.glow(c, R * 2.8f, rim.alpha(0.32f));
    for (int i = 0; i < 7; ++i) {  // the tattered hem
        const float u = i - 3.0f, wave = std::sin(time * 2.6f + i * 1.7f);
        const Vec2 from = c + Vec2{u * R * 0.27f, R * 0.2f};
        const Vec2 end = c + Vec2{u * R * 0.46f + wave * 20.0f, R * (i % 2 ? 1.6f : 1.28f) - std::fabs(u) * 8.0f};
        tendril(r, from, from + Vec2{-wave * 22.0f, R * 0.7f}, end, R * 0.36f, 4.0f, i % 2 ? deep : dark);
    }
    disc(r, c + Vec2{0.0f, R * 0.08f}, R * 0.96f, R * 0.82f, dark);
    r.ellipse(c + Vec2{0.0f, R * 0.14f}, R * 0.76f, R * 0.6f, deep);
    for (int i = 0; i < 6; ++i) {  // smoke off the shoulders
        const float t = std::fmod(time * 0.5f + i / 6.0f, 1.0f), side = i % 2 ? 1.0f : -1.0f;
        r.ellipse(c + Vec2{side * R * (0.8f + 0.3f * t), R * (0.1f - 1.3f * t)}, R * 0.2f * (1.0f - t) + 5.0f,
                  R * 0.2f * (1.0f - t) + 5.0f, rim.alpha(0.35f * (1.0f - t)));
    }
    for (float side : {-1.0f, 1.0f}) {  // claws
        const float reach = b.state == 2 ? 1.72f : 1.46f;
        const Vec2 palm = c + Vec2{side * R * reach, R * 0.3f + std::sin(time * 2.2f + side * 2.0f) * 16.0f};
        for (int i = 0; i < 3; ++i) {
            const Vec2 knuckle = palm + Vec2{side * R * (0.24f - i * 0.16f), R * 0.2f};
            const Vec2 tip = palm + Vec2{-side * R * (0.02f + i * 0.14f), R * 0.56f};
            tendril(r, palm, knuckle + Vec2{side * R * 0.12f, R * 0.14f}, tip, R * 0.17f, 2.0f, dark);
            r.line(lerp(knuckle, tip, 0.55f), tip, 4.0f, pale);
        }
        disc(r, palm, R * 0.27f, R * 0.24f, dark);
        r.arc(palm, R * 0.18f, 4.0f, -kPi * 0.85f, kPi * 0.7f, rim, true);
    }
    for (float side : {-1.0f, 1.0f}) {
        glare(r, c + Vec2{side * R * 0.33f, R * 0.04f} + look * 4.0f, R * 0.15f, side, look, pale);
    }
    const float gape = b.beaten() || b.state == 2 ? 1.7f : 1.0f;
    for (int i = 0; i < 7; ++i) {  // a jagged grin
        const float u = (i - 3) / 3.0f, x = c.x + u * R * 0.46f, y = c.y + R * (0.48f - 0.14f * u * u);
        const Vec2 fang[3] = {{x - R * 0.085f, y}, {x + R * 0.085f, y}, {x, y + R * (i % 2 ? 0.1f : 0.18f) * gape}};
        r.polygon(fang, 3, rim);
    }
    bell(r, c + Vec2{0.0f, -R * 0.74f}, R, std::sin(time * 1.5f) * 0.07f, tint);
}

void body(Renderer& r, const Boss& b, Vec2 c, Vec2 hero, float time, Tint tint) {
    const float R = b.radius * kTile;
    const Vec2 look = normalize(hero - c);
    switch (b.index) {
        case 0: bramble(r, b, c, R, look, time, tint); break;
        case 1:
            for (int i = 0; i < b.decoyCount; ++i) {
                prism(r, b, px(b.decoys[i]), R, look, time + i, tint, false);
            }
            prism(r, b, c, R, look, time, tint, b.decoyCount > 0);
            break;
        case 2: forge(r, b, c, R, look, time, tint); break;
        default: snuffer(r, b, c, R, look, time, tint); break;
    }
}

// The burst: the guardian's pieces thrown wide, then its prize drawn to the hero.
void burst(Renderer& r, const Boss& b, Vec2 c, Vec2 hero, float floor, float time) {
    const float R = b.radius * kTile, t = b.fall - Boss::kBurst;
    const float fade = saturate((Boss::kGone - b.fall) / 0.5f);
    const Tint plain{false, false};
    r.push();
    r.fade(fade);
    for (int i = 0; i < 26; ++i) {
        const float a = i * 2.39996f;  // spread evenly, whatever the count
        const float speed = 260.0f + (i * 137 % 420);
        const float travel = speed * (1.0f - std::exp(-2.0f * t)) * 0.6f;
        const bool drifts = b.index == 3;  // the dark floats off; all else falls
        Vec2 p = c + fromAngle(a) * travel + Vec2{0.0f, drifts ? -120.0f * t : 650.0f * t * t};
        p.y = std::min(p.y, floor - 10.0f);
        const float spin = a + (p.y < floor - 11.0f ? t * (i % 2 ? 7.0f : -7.0f) : 0.0f);
        const float size = R * (0.2f + 0.07f * (i % 4));
        switch (b.index) {
            case 0:
                petal(r, p, spin, size * 2.0f, size * 0.55f, plain(i % 3 ? 0xD94F7D : 0x5C9B4C),
                      plain(i % 3 ? 0xFFA6C0 : 0x8CCB72));
                break;
            case 1: shard(r, p, spin, size * 2.2f, size * 0.4f, plain(0xC3CBFF), plain(0x5B66D6)); break;
            case 2: {
                Vec2 chunk[5];
                for (int k = 0; k < 5; ++k) chunk[k] = p + fromAngle(spin + kTau * k / 5) * (size * (k % 2 ? 0.7f : 1.0f));
                shape(r, chunk, 5, plain(i % 4 ? 0x8A6B70 : 0xFF7A45));
                break;
            }
            default: {
                const float shrink = std::max(0.0f, 1.0f - t * 0.6f);
                r.ellipse(p, size * shrink, size * shrink, rgb(i % 3 ? 0x2A1642 : 0xB45CE0).alpha(0.85f));
                break;
            }
        }
    }
    if (b.index == 3) {  // the bell drops, empty
        const float drop = std::min(c.y - R * 0.74f + 900.0f * t * t, floor - R * 0.55f);
        bell(r, {c.x, drop}, R, std::min(t * 1.6f, 0.45f), plain);
    }
    r.pop();

    const Color light = b.index == 3 ? rgb(0xF0A6FF) : kFireHot;
    r.glow(c, R * (3.0f + 6.0f * t), light.alpha(saturate(1.0f - t * 1.4f)));
    for (float delay : {0.0f, 0.18f}) {
        const float w = saturate((t - delay) / 0.7f);
        if (w > 0.0f && w < 1.0f) r.ring(c, R * 5.0f * easeOutCubic(w), 22.0f * (1.0f - w) + 2.0f, kWhite.alpha(1.0f - w));
    }

    const float way = saturate((t - 0.35f) / (Boss::kGone - Boss::kBurst - 0.45f));
    if (way > 0.0f && way < 1.0f) {
        auto along = [&](float u) {
            u = saturate(u);
            u = u * u * (3.0f - 2.0f * u);
            return lerp(c, hero, u) - Vec2{0.0f, std::sin(u * kPi) * 180.0f};
        };
        for (int i = 6; i >= 1; --i) r.glow(along(way - i * 0.045f), 46.0f - i * 5.0f, light.alpha(0.5f - i * 0.06f));
        const Vec2 p = along(way);
        r.glow(p, 110.0f, light.alpha(0.85f));
        drawFlame(r, p + Vec2{0.0f, 20.0f}, 40.0f, time, b.index == 3 ? rgb(0xB45CE0) : kFire, kBone);
    }
}

}  // namespace

void drawBoss(Renderer& r, const Boss& b, Vec2 heroAt, float floorAt, float time) {
    const Vec2 c = px(b.position), hero = px(heroAt);
    const float R = b.radius * kTile;
    if (b.fall >= Boss::kBurst) {
        burst(r, b, c, hero, floorAt * kTile, time);
        return;
    }
    r.push();
    if (b.state == 0) {  // appearing
        const float t = saturate(1.0f - b.timer / 1.8f);
        r.fade(t);
        r.scale(0.6f + 0.4f * easeOutCubic(t), c);
    }
    // Death throes: shaking harder, flickering faster, splitting with light.
    const float dying = saturate(b.fall / Boss::kBurst);
    Tint tint{b.flash > 0.0f, b.slow > 0.0f};
    Vec2 shudder{};
    if (b.beaten()) {
        tint.flash = std::fmod(b.fall * (6.0f + 10.0f * dying), 1.0f) < 0.3f;
        shudder = Vec2{std::sin(time * 83.0f), std::cos(time * 97.0f) * 0.6f} * (3.0f + 11.0f * dying);
    }
    body(r, b, c + shudder, hero, b.beaten() ? time * 2.0f : time, tint);
    if (b.beaten()) {
        static constexpr uint32_t kLight[4] = {0xFFC2D8, 0xC3D4FF, 0xFFC15A, 0xE9B8FF};
        const Color light = rgb(kLight[b.index]);
        r.glow(c, R * (1.0f + 2.0f * dying), light.alpha(0.7f * dying));
        const int rays = 3 + static_cast<int>(dying * 8.0f);
        for (int i = 0; i < rays; ++i) {  // splinters of light, each with a white core
            const float a = i * 2.39996f + time * 0.5f, reach = R * (1.0f + (i % 3) * 0.3f + 1.6f * dying);
            const Vec2 out = fromAngle(a), side{-out.y, out.x};
            for (const float part : {1.0f, 0.4f}) {
                const Vec2 ray[3] = {c + side * (R * 0.13f * part), c - side * (R * 0.13f * part),
                                     c + out * (reach * (0.6f + 0.4f * part))};
                r.polygon(ray, 3, (part > 0.5f ? light : kWhite).alpha(0.25f + 0.45f * dying));
            }
        }
    }
    r.pop();
}

}  // namespace ember
