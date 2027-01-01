// What the Bramble Matron sends out: erupting roots, her racing head, and the
// traps her pods hatch into.
#include "games/emberdeep/boss_art/common.h"

namespace ember {

using namespace guardians;

namespace {

constexpr Color kSap = rgb(0xC8FF4A);
constexpr Color kDanger = rgb(0xFF5C74);

void spike(Renderer& r, Vec2 root, Vec2 tip, float half, Color color) {
    const Vec2 d = normalize(tip - root), n{-d.y, d.x};
    const Vec2 p[3] = {root - n * half, tip, root + n * half};
    shape(r, p, 3, color);
}

void root(Renderer& r, const Hazard& h, float time) {
    const Vec2 p = px(h.position);
    const float size = h.size * kTile;
    if (!h.active()) {  // the floor splits and glows
        const float warn = saturate(h.age / h.warn), blink = 0.55f + 0.45f * std::sin(time * 22.0f);
        r.rect({p.x - size, p.y - 7.0f, size * 2.0f, 7.0f}, kDanger.alpha(0.4f + 0.6f * blink * warn));
        r.light({p.x, p.y - 6.0f}, size * 1.4f, 30.0f * warn, kSap.alpha(0.5f * warn));
        for (int i = -1; i <= 1; ++i) {  // claws poking through
            const Vec2 at{p.x + i * size * 0.6f, p.y};
            spike(r, at, at + Vec2{i * 8.0f + std::sin(time * 40.0f + i) * 3.0f, -8.0f - 22.0f * warn}, 5.0f, rgb(0xE8DCC0));
        }
        return;
    }
    const float rise = saturate((h.age - h.warn) * 10.0f) * saturate((h.warn + h.life - h.age) * 6.0f);
    for (const int i : {-1, 1, 0}) {
        const float tall = 3.0f * kTile * rise * (i == 0 ? 1.0f : 0.7f), x = p.x + i * size * 0.6f;
        const Vec2 a{x, p.y}, m{x - (i ? i : 1) * 30.0f, p.y - tall * 0.6f}, e{x + i * 14.0f, p.y - tall};
        for (int k = 1; k <= 3; ++k) {
            const float t = k * 0.24f, side = k % 2 ? 1.0f : -1.0f;
            const Vec2 at = lerp(lerp(a, m, t), lerp(m, e, t), t);
            spike(r, at, at + Vec2{side * 24.0f, -16.0f}, 6.0f, rgb(0xD9C9A0));
        }
        tendril(r, a, m, e, 30.0f, 8.0f, rgb(i ? 0x2F5224 : 0x3F6E2C));
        curve(r, a, m, e, 6.0f, 2.0f, kSap.alpha(0.7f));
        spike(r, e + Vec2{0.0f, 10.0f}, e + Vec2{i * 5.0f, -20.0f * rise}, 7.0f, rgb(0xFFF0D2));
    }
}

// The whip is a second head on a long stem, snapping as it crosses the room.
void vine(Renderer& r, const Hazard& h, float time) {
    const Vec2 p = px(h.position);
    const float size = h.size * kTile, dir = h.speed > 0 ? 1.0f : -1.0f;
    if (!h.active()) {
        const float blink = 0.55f + 0.45f * std::sin(time * 22.0f);
        for (int i = 0; i < 14; ++i) {
            r.rect({p.x + dir * i * 2.0f * kTile + (dir > 0 ? 0.0f : -40.0f), p.y - 3.0f, 40.0f, 6.0f},
                   kDanger.alpha(0.25f + 0.55f * blink));
        }
        for (const float way : {-1.0f, 1.0f}) {  // eyes opening at the wall it comes from
            const Vec2 eye{p.x + dir * 16.0f, p.y + way * 13.0f};
            r.glow(eye, 30.0f, kSap.alpha(0.7f * saturate(h.age / h.warn)));
            r.ellipse(eye, 9.0f, 5.0f * saturate(h.age / h.warn), kSap, way * 0.4f * dir);
        }
        return;
    }
    auto at = [&](float u) {  // u: 0 tail, 1 neck
        return Vec2{p.x + dir * size * (u * 1.7f - 1.15f), p.y + std::sin(u * 9.0f - time * 22.0f) * 11.0f * (1.0f - u * 0.6f)};
    };
    for (int i = 1; i < 12; i += 2) {
        const Vec2 q = at(i / 12.0f);
        const float way = i % 4 == 1 ? -1.0f : 1.0f;
        spike(r, q, q + Vec2{-dir * 18.0f, way * 30.0f}, 7.0f, rgb(0xD9C9A0));
    }
    for (const bool ink : {true, false}) {
        for (int i = 0; i < 12; ++i) {
            const float width = 10.0f + 20.0f * i / 11.0f;
            r.line(at(i / 12.0f), at((i + 1) / 12.0f), width + (ink ? 10.0f : 0.0f), ink ? kInk : rgb(0x3F7A2C));
        }
    }
    const Vec2 neck = at(1.0f);
    r.push();
    r.scale(1.35f, neck);
    const float open = 0.15f + 0.5f * std::fabs(std::sin(time * 17.0f));
    r.glow(neck, 80.0f, kSap.alpha(0.25f));
    for (const float way : {-1.0f, 1.0f}) petal(r, neck, dir > 0 ? kPi + way * 0.9f : -way * 0.9f, 46.0f, 15.0f, rgb(0x6C1435), rgb(0xB02E52));
    r.ellipse(neck + Vec2{dir * 18.0f, 0.0f}, 20.0f, 8.0f + 20.0f * open, rgb(0x5C0A26));
    for (const float way : {-1.0f, 1.0f}) {
        const float a = (dir > 0 ? 0.0f : kPi) + way * dir * open;
        const Vec2 along = fromAngle(a), out = Vec2{-along.y, along.x} * (way * dir);
        for (int k = 0; k < 3; ++k) {
            const Vec2 q = neck + along * (20.0f + 15.0f * k) + out * 6.0f;
            spike(r, q, q - out * 19.0f + along * 5.0f, 4.0f, rgb(0xFFF0D2));
        }
        const Vec2 jaw[4] = {neck, neck + along * 24.0f + out * 26.0f, neck + along * 66.0f + out * 6.0f, neck + along * 34.0f};
        shape(r, jaw, 4, rgb(way < 0 ? 0x4C8A34 : 0x366A28));
        r.ellipse(neck + along * 22.0f + out * 13.0f, 6.0f, 4.0f, rgb(0xFF3B24), a);
    }
    r.pop();
}

// A trap lying open on the floor, which claps shut.
void snap(Renderer& r, const Hazard& h, float time) {
    const Vec2 p = px(h.position);
    const float size = h.size * kTile;
    const float grow = saturate(h.age / h.warn * 3.0f), fade = saturate((h.warn + h.life - h.age) * 5.0f);
    const float shut = h.active() ? saturate((h.age - h.warn) * 14.0f) : 0.0f;
    r.push();
    r.fade(fade);
    if (!h.active()) {
        const float blink = 0.55f + 0.45f * std::sin(time * 22.0f);
        r.rect({p.x - size, p.y - 5.0f, size * 2.0f, 5.0f}, kDanger.alpha(0.4f + 0.6f * blink));
        r.light({p.x, p.y - 8.0f}, size, 26.0f, kSap.alpha(0.35f + 0.25f * blink));
    }
    for (const float side : {-1.0f, 1.0f}) {
        const float a = side < 0 ? kPi + 0.16f + shut * 1.25f : -0.16f - shut * 1.25f;
        const Vec2 along = fromAngle(a);
        Vec2 in{along.y, -along.x};  // towards the other half
        if (side < 0) in = in * -1.0f;
        const float len = size * 1.15f * grow;
        for (int k = 0; k < 4; ++k) {
            const Vec2 q = p + along * (len * (0.3f + 0.22f * k));
            spike(r, q, q + in * (size * 0.34f * grow) + along * 6.0f, 5.0f, rgb(0xFFF0D2));
        }
        petal(r, p, a, len, size * 0.24f * grow, rgb(0x3F7A2C), rgb(0x9E2246));
    }
    disc(r, p + Vec2{0.0f, -4.0f}, size * 0.22f * grow, 9.0f * grow, rgb(0x6C1435));
    if (shut >= 1.0f) r.glow(p + Vec2{0.0f, -size * 0.7f}, size, kSap.alpha(0.5f * fade));
    r.pop();
}

}  // namespace

void drawBrambleHazard(Renderer& r, const Hazard& h, float time) {
    if (h.kind == HazardKind::Root) root(r, h, time);
    else if (h.kind == HazardKind::Vine) vine(r, h, time);
    else snap(r, h, time);
}

}  // namespace ember
