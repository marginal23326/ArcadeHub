// What the Forge Colossus throws, breathes and splits open.
#include "games/emberdeep/boss_art/common.h"

namespace ember {

using namespace guardians;

namespace {

constexpr Color kDanger = rgb(0xFF4F6D);

// A tongue of flame from `a` to `b`, widening as it goes.
void jet(Renderer& r, Vec2 a, Vec2 b, float from, float to, Color color) {
    const Vec2 way = normalize(b - a), side{-way.y, way.x};
    const Vec2 p[4] = {a + side * from, b + side * to, b - side * to, a - side * from};
    r.polygon(p, 4, color);
    r.circle(b, to, color);
}

void saw(Renderer& r, const Hazard& h, float time) {
    const Vec2 p = px(h.position);
    const float radius = h.size * kTile, dir = h.speed > 0.0f ? 1.0f : -1.0f;
    const float floor = p.y + radius;
    if (!h.active()) {  // wrenched off the shoulder and slammed down
        const float t = saturate(h.age / h.warn);
        const float blink = 0.5f + 0.5f * std::sin(time * 22.0f);
        for (int i = 1; i <= 7; ++i) {
            const float x = p.x + dir * (i * 1.25f * kTile);
            const Vec2 arrow[3] = {{x - dir * 12.0f, floor - 20.0f}, {x + dir * 12.0f, floor - 10.0f},
                                   {x - dir * 12.0f, floor}};
            r.polygon(arrow, 3, kDanger.alpha((0.25f + 0.55f * blink) * (1.0f - i * 0.11f)));
        }
        const Vec2 from{p.x - dir * 1.0f * kTile, p.y - 2.1f * kTile};
        const Vec2 at = lerp(from, p, t * t) - Vec2{0.0f, std::sin(t * kPi) * 90.0f};
        r.glow(at, radius * 2.0f, kFire.alpha(0.6f));
        gear(r, at, radius, time * 22.0f * dir, 11, rgb(0xA79AA6), kFire);
        return;
    }
    const float fade = saturate((h.warn + h.life - h.age) * 4.0f);
    r.push();
    r.fade(fade);
    r.glow(p, radius * 2.2f, kFire.alpha(0.55f));
    for (int i = 0; i < 9; ++i) {  // sparks flung back off the floor
        const float t = std::fmod(time * 3.4f + i * 0.111f, 1.0f);
        const Vec2 s{p.x - dir * (10.0f + 130.0f * t), floor - std::sin(t * kPi) * (14.0f + 9.0f * (i % 4))};
        r.line(s, s + Vec2{dir * 18.0f * (1.0f - t), 0.0f}, 4.0f, (i % 2 ? kFireHot : kFire).alpha(1.0f - t));
    }
    const float spin = h.position.x * kTile / radius * 1.6f;
    gear(r, p, radius, spin, 11, rgb(0xB8A8B0), kFireHot);
    r.arc(p, radius * 0.9f, 6.0f, spin, 2.0f, kFireHot.alpha(0.8f), true);
    r.arc(p, radius * 0.9f, 6.0f, spin + kPi, 2.0f, kFire.alpha(0.8f), true);
    r.pop();
}

void breath(Renderer& r, const Hazard& h, float time) {
    const Vec2 maw = px(h.position);
    const float drop = h.angle * kTile, floor = maw.y + drop, dir = h.speed < 0.0f ? -1.0f : 1.0f;
    if (!h.active()) {
        const float t = saturate(h.age / h.warn);
        const float blink = 0.5f + 0.5f * std::sin(time * 24.0f);
        for (int i = 0; i < 20; ++i) {  // air and embers dragged into the maw
            const float k = std::fmod(time * 1.8f + i * 0.157f, 1.0f);
            const float a = (dir > 0 ? 0.0f : kPi) + std::sin(i * 7.7f) * 1.1f;
            const Vec2 from = maw + fromAngle(a) * (240.0f * (1.0f - k));
            r.line(from, from + fromAngle(a) * (34.0f * (1.0f - k)), 4.0f, kFireHot.alpha(k * t));
        }
        r.glow(maw, 60.0f + 80.0f * t, kFireHot.alpha(0.4f + 0.5f * t * blink));
        // Where it will run.
        const float near = maw.x + dir * Hazard::kBreathNear * kTile;
        const float far = maw.x + dir * lerp(Hazard::kBreathNear, Hazard::kBreathFar, t) * kTile;
        r.line({near, floor - 4.0f}, {far, floor - 4.0f}, 8.0f, kDanger.alpha(0.35f + 0.55f * blink));
        r.line(maw, {near, floor - 4.0f}, 3.0f, kDanger.alpha(0.25f + 0.4f * blink));
        return;
    }
    const Vec2 tip = px(h.breathTip());
    const float fade = saturate((h.warn + h.life - h.age) * 9.0f);
    r.push();
    r.fade(fade);
    r.light(lerp(maw, tip, 0.6f), std::fabs(tip.x - maw.x) * 0.6f + 80.0f, 130.0f, kFire.alpha(0.5f));
    const float w = h.size * kTile;
    jet(r, maw, tip, 24.0f, w * 1.5f, rgb(0xC22A18).alpha(0.75f));
    jet(r, maw, tip, 17.0f, w, kFire);
    jet(r, maw, tip, 9.0f, w * 0.5f, kFireHot);
    r.line(maw, lerp(maw, tip, 0.65f), 8.0f, kBone);
    for (int i = 0; i < 12; ++i) {  // billows rolling down it
        const float k = std::fmod(time * 3.2f + i / 12.0f, 1.0f);
        const Vec2 p = lerp(maw, tip, k) + Vec2{0.0f, std::sin(time * 19.0f + i * 2.3f) * 20.0f * k};
        const float s = 8.0f + 26.0f * k;
        r.ellipse(p, s, s * 0.85f, (i % 3 == 0 ? kFireHot : kFire).alpha(0.8f));
    }
    for (int i = -2; i <= 2; ++i) {  // splashing off the floor
        drawFlame(r, {tip.x + i * 22.0f, floor}, 60.0f - std::abs(i) * 13.0f, time * 2.5f + i, kFire, kFireHot);
    }
    r.pop();
}

}  // namespace

void drawForgeHazard(Renderer& r, const Hazard& h, float time) {
    if (h.kind == HazardKind::Cog) saw(r, h, time);
    else breath(r, h, time);
}

void drawFissure(Renderer& r, const Hazard& h, float time) {
    const Vec2 p = px(h.position);
    const float warn = h.warn > 0.0f ? saturate(h.age / h.warn) : 1.0f;
    const float ending = saturate((h.warn + h.life - h.age) * 5.0f);
    const float dir = h.angle;
    Vec2 crack[7];
    for (int i = 0; i < 7; ++i) {
        crack[i] = {p.x + dir * (i - 3) * 18.0f, p.y - 3.0f - (i % 2 ? 11.0f : 1.0f) * warn};
    }
    r.glow({p.x, p.y - 6.0f}, 55.0f, kFire.alpha(0.6f * warn * ending));
    trace(r, crack, 7, 13.0f, kInk.alpha(ending), false);
    trace(r, crack, 7, 7.0f, kFire.alpha(ending), false);
    trace(r, crack, 7, 2.5f, kFireHot.alpha(ending * (0.6f + 0.4f * std::sin(time * 25.0f))), false);
    if (!h.active()) {  // slabs heaved up before it blows
        for (const float side : {-1.0f, 1.0f}) {
            const Vec2 slab[3] = {{p.x + side * 34.0f, p.y}, {p.x + side * 20.0f, p.y - 22.0f * warn},
                                  {p.x + side * 6.0f, p.y}};
            shape(r, slab, 3, rgb(0x44303B));
        }
    }
}

void drawIngot(Renderer& r, const Projectile& shot, float time) {
    const Vec2 c = px(shot.position);
    const float s = shot.radius * kTile * 1.25f;
    const float turn = time * (shot.velocity.x > 0.0f ? 7.0f : -7.0f);
    const float cs = std::cos(turn), sn = std::sin(turn);
    auto at = [&](float x, float y) { return c + Vec2{(x * cs - y * sn) * s, (x * sn + y * cs) * s}; };
    for (int i = 4; i >= 1; --i) {  // a burning trail
        const Vec2 p = c - shot.velocity * (i * 2.6f);
        r.ellipse(p, s * (0.85f - 0.14f * i), s * (0.85f - 0.14f * i), (i < 3 ? kFireHot : kFire).alpha(0.75f - 0.13f * i));
    }
    r.glow(c, s * 2.8f, kFire.alpha(0.65f));
    const Vec2 face[4] = {at(-0.9f, -0.7f), at(0.7f, -0.7f), at(0.6f, -0.15f), at(-0.55f, -0.15f)};
    const Vec2 horn[3] = {at(0.65f, -0.7f), at(1.45f, -0.55f), at(0.6f, -0.2f)};
    const Vec2 waist[4] = {at(-0.4f, -0.18f), at(0.4f, -0.18f), at(0.3f, 0.3f), at(-0.3f, 0.3f)};
    const Vec2 foot[4] = {at(-0.4f, 0.25f), at(0.4f, 0.25f), at(0.8f, 0.75f), at(-0.8f, 0.75f)};
    const Color crust = rgb(0x4A3440);
    shape(r, horn, 3, crust);
    shape(r, waist, 4, crust);
    shape(r, foot, 4, crust);
    shape(r, face, 4, rgb(0x6A4C55));
    r.line(face[0], face[1], 7.0f, kFireHot);
    r.line(at(-0.6f, 0.65f), at(0.6f, 0.65f), 5.0f, kFire);
    r.line(at(0.0f, -0.4f), at(0.05f, 0.4f), 4.0f, kFire);
}

}  // namespace ember
