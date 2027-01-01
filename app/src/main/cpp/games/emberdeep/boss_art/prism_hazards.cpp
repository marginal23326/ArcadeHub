// What the Prism Warden throws: its gaze, its talons and spears, crystal out of
// the floor and crystal out of the air.
#include "games/emberdeep/boss_art/common.h"

namespace ember {
namespace {

using guardians::kInk;
using guardians::kWhite;

constexpr float T = kTile;
constexpr Color kThreat = rgb(0xFF5C74);

// The gaze, split into its colours.
void beam(Renderer& r, const Hazard& h, float time, float warn, float ending) {
    const Vec2 p = px(h.position), along = fromAngle(h.angle), side{-along.y, along.x};
    const Vec2 end = p + along * (h.size * T);
    if (!h.active()) {
        const float blink = 0.55f + 0.45f * std::sin(time * 22.0f);
        r.line(p, end, 3.0f + 5.0f * warn, kThreat.alpha(0.3f + 0.4f * blink));
        for (const float s : {-1.0f, 1.0f}) {  // the colours drawing together
            const Vec2 off = side * (s * 40.0f * (1.0f - warn));
            r.line(p, end + off, 2.5f, rgb(s > 0 ? 0x8FF3FF : 0xB45CE0).alpha(0.5f * warn));
        }
        return;
    }
    const float wide = ending * (1.0f + 0.12f * std::sin(time * 41.0f));
    const Vec2 from = p + along * 76.0f;  // clear of the eye it comes from
    r.line(from, end, 46.0f * wide, rgb(0x7A2AA8).alpha(0.35f));
    r.line(from + side * (9.0f * wide), end + side * (9.0f * wide), 12.0f * wide, rgb(0x8FF3FF).alpha(0.85f));
    r.line(from - side * (9.0f * wide), end - side * (9.0f * wide), 12.0f * wide, rgb(0xE24BD0).alpha(0.85f));
    r.line(from, end, 15.0f * wide, rgb(0xE9DDFF));
    r.line(from, end, 6.0f * wide, kWhite);
    for (int i = 0; i < 14; ++i) {  // splinters of light racing out along it
        const float t = std::fmod(time * 1.4f + i / 14.0f, 1.0f);
        const Vec2 q = p + along * (t * 14.0f * T) + side * (std::sin(i * 5.3f + time * 9.0f) * 22.0f);
        r.quad(q - along * 13.0f, q + side * 4.0f, q + along * 13.0f, q - side * 4.0f, kWhite.alpha(ending * (1.0f - t)));
    }
    r.glow(from, 50.0f, rgb(0xF0C8FF).alpha(0.9f * ending));
}

void splinter(Renderer& r, const Hazard& h, float time, float warn, float ending) {
    const Vec2 p = px(h.position), along = fromAngle(h.angle), side{-along.y, along.x};
    const bool talon = h.size >= Hazard::kTalon;
    const float grow = h.active() ? 1.0f : easeOutCubic(warn * 1.8f);
    const float length_ = h.size * T * grow, w = (talon ? 15.0f : 11.0f) * grow;
    const bool stuck = h.active() && h.speed <= 0.0f;
    const float fade = stuck ? ending : 1.0f;
    const Vec2 shiver = h.active() ? Vec2{} : side * (std::sin(time * 60.0f) * 3.0f * warn);
    if (!h.active()) {  // where it will go
        const float blink = 0.55f + 0.45f * std::sin(time * 22.0f);
        const float reach = (talon ? 7.0f : 4.5f) * T;
        for (float d = 20.0f; d < reach; d += 34.0f) {
            r.line(p + along * d, p + along * (d + 17.0f), 3.5f, kThreat.alpha((0.2f + 0.5f * warn * blink) * (1.0f - d / reach)));
        }
    } else if (!stuck) {
        r.line(p - along * (length_ * 2.2f), p - along * (length_ * 0.5f), w * 1.2f, rgb(0x8A6CF0).alpha(0.35f));
    }
    const Vec2 tip = p + shiver, tail = tip - along * length_, belly = tip - along * (length_ * 0.68f);
    r.glow(belly, length_ * 0.6f, rgb(0xB45CE0).alpha(0.55f * fade));
    const Vec2 body[4] = {tip, belly + side * w, tail, belly - side * w};
    const Vec2 ink[4] = {tip + along * 6.0f, belly + side * (w + 5.0f), tail - along * 6.0f, belly - side * (w + 5.0f)};
    r.polygon(ink, 4, kInk.alpha(fade));
    r.polygon(body, 4, rgb(0x6672E0).alpha(fade));
    r.triangle(tip, belly + side * w, tail, rgb(0xE6E9FF).alpha(fade));
    r.line(tip, tail, 2.5f, kWhite.alpha(fade));
    if (stuck) {
        for (const float s : {-1.0f, 1.0f}) r.line(p, p + side * (s * 26.0f) - along * 10.0f, 3.0f, rgb(0x8FF3FF).alpha(fade));
    }
}

// A clutch of crystal forcing its way up.
void spire(Renderer& r, const Hazard& h, float time, float warn, float ending) {
    const Vec2 p = px(h.position);
    const float wide = h.size * T, tall = h.speed * T;
    if (!h.active()) {
        const float blink = 0.55f + 0.45f * std::sin(time * 22.0f);
        const Color glow = kThreat.alpha(0.35f + 0.55f * blink * warn);
        r.light({p.x, p.y - 6.0f}, wide * 1.8f, 16.0f + 30.0f * warn, rgb(0xB45CE0).alpha(0.6f * warn));
        const Vec2 rift[5] = {{p.x - wide, p.y - 3.0f}, {p.x - wide * 0.4f, p.y - 10.0f}, {p.x, p.y - 2.0f},
                              {p.x + wide * 0.45f, p.y - 11.0f}, {p.x + wide, p.y - 3.0f}};
        guardians::trace(r, rift, 5, 4.0f, glow, false);
        return;
    }
    const float up = easeOutCubic((h.age - h.warn) / 0.09f);
    static constexpr float kBits[5][3] = {{-0.9f, 0.5f, -0.35f}, {0.85f, 0.6f, 0.3f}, {-0.4f, 0.78f, -0.14f},
                                          {0.42f, 0.7f, 0.18f},  {0.02f, 1.0f, 0.02f}};
    r.glow({p.x, p.y - tall * 0.4f}, tall * 0.75f, rgb(0x8A6CF0).alpha(0.45f * ending));
    for (const auto& bit : kBits) {
        const Vec2 foot{p.x + bit[0] * wide * 0.7f, p.y};
        const float high = tall * bit[1] * up * (0.35f + 0.65f * ending), w = wide * 0.34f;
        const Vec2 tip = foot + Vec2{bit[2] * high, -high};
        const Vec2 body[4] = {{foot.x - w, foot.y}, lerp(foot, tip, 0.68f) + Vec2{-w * 0.75f, 0.0f}, tip,
                              {foot.x + w, foot.y}};
        const Vec2 ink[4] = {body[0] + Vec2{-5.0f, 2.0f}, body[1] + Vec2{-5.0f, -2.0f}, tip + Vec2{0.0f, -7.0f},
                             body[3] + Vec2{5.0f, 2.0f}};
        r.polygon(ink, 4, kInk.alpha(ending));
        r.polygon(body, 4, rgb(0x5B58C8).alpha(ending));
        r.triangle(body[0], body[1], tip, rgb(0xC9D2FF).alpha(ending));
        r.line(foot, tip, 2.0f, kWhite.alpha(0.8f * ending));
    }
}

// A crystal shed from its crown, coming down.
void rain(Renderer& r, const Hazard& h, float time, float warn) {
    const Vec2 p = px(h.position);
    const float size = h.size * T;
    if (!h.active()) {
        const float blink = 0.55f + 0.45f * std::sin(time * 22.0f);
        r.ellipse(p, size * warn, size * warn, kThreat.alpha(0.16f));
        r.ring(p, size, 4.0f, kThreat.alpha(0.3f + 0.5f * blink));
        for (int i = 0; i < 5; ++i) {  // a star cracking into the floor
            const Vec2 d = fromAngle(i * kTau / 5 + h.position.x);
            r.line({p.x, p.y + 14.0f}, {p.x + d.x * size * warn, p.y + 14.0f + d.y * 12.0f}, 3.0f, rgb(0xE24BD0).alpha(warn));
        }
        const float y = p.y - (1.0f - warn * warn) * 9.0f * T - 18.0f;
        r.line({p.x, y - 120.0f}, {p.x, y - 40.0f}, 9.0f, rgb(0x8A6CF0).alpha(0.4f));
        r.glow({p.x, y}, 46.0f, rgb(0x8A6CF0).alpha(0.6f));
        const Vec2 ink[5] = {{p.x - 8.0f, y - 50.0f}, {p.x + 11.0f, y - 42.0f}, {p.x + 21.0f, y - 6.0f},
                             {p.x, y + 34.0f}, {p.x - 20.0f, y - 12.0f}};
        r.polygon(ink, 5, kInk);
        r.quad({p.x - 5.0f, y - 44.0f}, {p.x + 8.0f, y - 37.0f}, {p.x + 15.0f, y - 7.0f}, {p.x, y + 27.0f}, rgb(0x6672E0));
        r.quad({p.x - 5.0f, y - 44.0f}, {p.x, y + 27.0f}, {p.x - 14.0f, y - 12.0f}, {p.x - 11.0f, y - 26.0f},
               rgb(0xDDE3FF));
        return;
    }
    const float t = saturate((h.age - h.warn) / h.life);
    r.glow(p, size * 1.5f, rgb(0xC79BFF).alpha(1.0f - t));
    r.ellipse(p, size * 0.55f, size * 0.55f, kWhite.alpha(0.6f * (1.0f - t)));
    for (int i = 0; i < 9; ++i) {  // it bursts into knives
        const Vec2 d = fromAngle(kPi + i * kPi / 8), side{-d.y, d.x};
        const Vec2 at = p + d * (size * (0.35f + 0.9f * easeOutCubic(t))) + Vec2{0.0f, 10.0f};
        r.triangle(at + d * (24.0f * (1.0f - t * 0.6f)), at + side * 6.0f, at - side * 6.0f,
                   rgb(i % 2 ? 0xDDE3FF : 0x8A96F0).alpha(1.0f - t * t));
    }
}

}  // namespace

void drawPrismHazard(Renderer& r, const Hazard& h, float time) {
    const float warn = h.warn > 0.0f ? saturate(h.age / h.warn) : 1.0f;
    const float ending = saturate((h.warn + h.life - h.age) * 6.0f);
    switch (h.kind) {
        case HazardKind::Beam: beam(r, h, time, warn, ending); break;
        case HazardKind::Splinter: splinter(r, h, time, warn, ending); break;
        case HazardKind::Spire: spire(r, h, time, warn, ending); break;
        default: rain(r, h, time, warn); break;
    }
}

}  // namespace ember
