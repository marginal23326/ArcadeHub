// What the Gale Moth looses: barbed quills, lightning strung between its dust,
// and the walls of grit thrown up where it lands.
#include "games/emberdeep/boss_art/common.h"

namespace ember {

using guardians::kInk;
using guardians::kWhite;

void drawQuill(Renderer& r, Vec2 c, float radius, float angle) {
    const Vec2 along = fromAngle(angle), side{-along.y, along.x};
    auto at = [&](float x, float y) { return c + along * (radius * x) + side * (radius * y); };
    r.glow(c, radius * 3.0f, rgb(0x9FF4FF).alpha(0.55f));
    r.line(at(-4.6f, 0.0f), at(-1.6f, 0.0f), radius * 0.5f, rgb(0xC79BFF).alpha(0.45f));
    const Vec2 rim[4] = {at(3.0f, 0.0f), at(-0.2f, 1.05f), at(-2.2f, 0.0f), at(-0.2f, -1.05f)};
    r.polygon(rim, 4, kInk);
    const Vec2 blade[4] = {at(2.6f, 0.0f), at(-0.1f, 0.68f), at(-1.7f, 0.0f), at(-0.1f, -0.68f)};
    r.polygon(blade, 4, rgb(0xE9FBFF));
    for (const float s : {-1.0f, 1.0f}) {  // barbs
        const Vec2 barb[3] = {at(0.1f, s * 0.6f), at(-1.9f, s * 1.5f), at(-0.9f, s * 0.35f)};
        r.polygon(barb, 3, rgb(0x8B62B8));
    }
    r.line(at(-1.5f, 0.0f), at(1.9f, 0.0f), 2.5f, rgb(0x4A2E6E));
}

// A thread of dust hangs first; then the storm runs along it.
void drawArc(Renderer& r, const Hazard& h, float time) {
    const Vec2 a = px(h.position), b = a + fromAngle(h.angle) * (h.size * kTile);
    const Vec2 d = b - a, n = normalize(Vec2{-d.y, d.x});
    const Color storm = rgb(0x9FF4FF), violet = rgb(0xC79BFF);
    if (!h.active()) {
        const float warn = saturate(h.age / h.warn);
        r.line(a, b, 3.0f, violet.alpha(0.2f + 0.5f * warn));
        const int motes = std::max(2, static_cast<int>(length(d) / 30.0f));
        for (int i = 0; i <= motes; ++i) {
            const float t = static_cast<float>(i) / motes, flicker = std::sin(time * 17.0f + i * 2.4f);
            const Vec2 p = lerp(a, b, t) + n * (flicker * 5.0f * (1.0f - warn));
            const float size = 3.0f + 3.0f * warn + flicker;
            r.ellipse(p, size, size, (warn > 0.75f ? kWhite : storm).alpha(0.4f + 0.5f * warn));
        }
        r.glow(a, 20.0f + 26.0f * warn, violet.alpha(0.7f * warn));
        r.glow(b, 20.0f + 26.0f * warn, violet.alpha(0.7f * warn));
        return;
    }
    const float fade = saturate((h.warn + h.life - h.age) / h.life * 1.6f);
    const float tick = std::floor(time * 30.0f);
    r.line(a, b, 34.0f, violet.alpha(0.3f * fade));
    Vec2 last = a;
    for (int i = 1; i <= 8; ++i) {
        const float jag = i == 8 ? 0.0f : std::sin(tick * 7.31f + i * 12.9f + h.position.x) * 17.0f;
        const Vec2 next = lerp(a, b, i / 8.0f) + n * jag;
        r.line(last, next, 13.0f, storm.alpha(0.85f * fade));
        r.line(last, next, 5.0f, kWhite.alpha(fade));
        if (i % 3 == 0) r.line(next, next + n * (jag * 2.2f) + d * 0.04f, 3.0f, storm.alpha(fade));
        last = next;
    }
    r.glow(a, 60.0f, storm.alpha(0.8f * fade));
    r.glow(b, 60.0f, storm.alpha(0.8f * fade));
}

void drawGrit(Renderer& r, const Hazard& h, float time) {
    const Vec2 p = px(h.position);
    const float dir = h.speed > 0 ? 1.0f : -1.0f;
    const float ending = saturate((h.warn + h.life - h.age) * 5.0f);
    r.glow({p.x, p.y - 30.0f}, 90.0f, rgb(0xC79BFF).alpha(0.55f * ending));
    for (int i = 4; i >= 0; --i) {
        const float size = (30.0f - i * 4.0f) * (0.9f + 0.1f * std::sin(time * 27.0f + i * 2.0f)) * ending;
        const Vec2 at{p.x - dir * i * 24.0f, p.y - size * 0.75f};
        r.ellipse(at, size + 4.0f, size + 4.0f, kInk.alpha(ending));
        r.ellipse(at, size, size, rgb(i % 2 ? 0x6E4A8C : 0xA48CC4).alpha(ending));
    }
    for (int i = 0; i < 3; ++i) {  // the crest of it: splintered claws
        const float x = p.x - dir * i * 22.0f, tall = (76.0f - i * 16.0f) * ending;
        const Vec2 spur[3] = {{x - 13.0f, p.y - 6.0f}, {x + dir * 26.0f, p.y - tall}, {x + 13.0f, p.y - 6.0f}};
        r.polygon(spur, 3, rgb(0xF1ECFF).alpha(ending));
    }
}

}  // namespace ember
