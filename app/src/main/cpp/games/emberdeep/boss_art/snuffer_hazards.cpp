// What the Snuffer throws.
#include "games/emberdeep/boss_art/common.h"

namespace ember::guardians {
namespace {

// A length of chain from `a` to `b`, links turned one way and the other.
void chain(Renderer& r, Vec2 a, Vec2 b) {
    const Vec2 d = b - a;
    const float span = length(d);
    if (span < 1.0f) return;
    const float angle = std::atan2(d.y, d.x);
    r.line(a, b, 4.0f, rgb(0x2A222E));
    const int links = static_cast<int>(span / 38.0f);
    for (int i = 0; i < links; ++i) {
        const Vec2 p = a + d * ((i + 0.5f) / links);
        r.ellipse(p, 17.0f, i % 2 ? 4.0f : 9.0f, rgb(0x0C080E), angle);
        r.ellipse(p, 13.0f, i % 2 ? 2.0f : 5.5f, rgb(i % 2 ? 0x8E8094 : 0x665A6E), angle);
    }
}

// The great snuffer: its own hood, grown, on a chain from the dark above.
void greatSnuffer(Renderer& r, const Hazard& h, float time) {
    const Vec2 foot = px(h.position);
    const float w = h.size * kTile, tall = Hazard::kSnuffTall * kTile;
    const float warn = saturate(h.age / h.warn);
    const bool locked = h.age >= h.warn - Hazard::kSnuffLock;
    const bool down = h.age >= h.warn + Hazard::kSnuffFall;
    const float fade = saturate(h.age * 5.0f) * saturate((h.warn + h.life - h.age) * 7.0f);
    const float blink = 0.5f + 0.5f * std::sin(time * 30.0f);
    const Color red = rgb(0xFF2E55);

    if (!down) {  // where it will land
        const float heat = locked ? 0.6f + 0.4f * blink : 0.25f + 0.35f * warn;
        r.ellipse({foot.x, foot.y - 4.0f}, w, 16.0f, rgb(0x050008).alpha(0.75f * warn));
        r.rect({foot.x - w, foot.y - 7.0f, w * 2.0f, 7.0f}, red.alpha(heat));
        for (const float side : {-1.0f, 1.0f}) {
            for (int i = 0; i < 8; ++i) {
                const float y = foot.y - 40.0f - i * 64.0f - std::fmod(time * 90.0f, 64.0f);
                r.rect({foot.x + side * w - 3.0f, y, 6.0f, 30.0f}, red.alpha(heat * (0.65f - i * 0.07f)));
            }
        }
    }

    const float shake = locked && !down && h.age < h.warn ? std::sin(time * 90.0f) * 5.0f : 0.0f;
    const Vec2 rim{foot.x + shake, foot.y - h.lift() * kTile};
    r.push();
    r.fade(fade);
    auto at = [&](float x, float y) { return rim + Vec2{x * w, y * tall}; };
    chain(r, at(0.0f, -1.12f), at(0.0f, -1.12f) - Vec2{0.0f, 760.0f});
    r.glow(at(0.0f, -0.45f), w * 1.7f, rgb(0x050008).alpha(0.7f));
    r.glow(at(0.0f, -0.1f), w * 1.2f, red.alpha(0.3f));
    if (!down) {  // the dead air under its mouth
        r.ellipse(at(0.0f, 0.0f), w * 0.9f, 26.0f, rgb(0x050008));
        r.glow(at(0.0f, 0.0f), w * 0.8f, rgb(0x7A1FB0).alpha(0.5f));
    }
    const Vec2 hood[11] = {at(-0.12f, -1.0f), at(0.12f, -1.0f),  at(0.38f, -0.72f), at(0.62f, -0.38f),
                           at(1.04f, 0.0f),   at(0.56f, -0.06f), at(0.0f, 0.04f),   at(-0.56f, -0.06f),
                           at(-1.04f, 0.0f),  at(-0.62f, -0.38f), at(-0.38f, -0.72f)};
    trace(r, hood, 11, 16.0f, rgb(0x08040A));
    blob(r, at(-0.2f, -0.4f), hood, 11, rgb(0x4A3844), rgb(0x1A1019));
    trace(r, hood, 11, 5.0f, rgb(0x8A7080));
    r.line(at(-0.14f, -0.97f), at(-0.94f, -0.04f), 7.0f, rgb(0xB98F62));
    r.line(at(-0.5f, -0.5f), at(0.5f, -0.5f), 9.0f, rgb(0x150D16));
    for (int i = -2; i <= 2; ++i) r.ellipse(at(i * 0.2f, -0.5f), 5.0f, 5.0f, rgb(0xB98F62));
    const Vec2 spike[3] = {at(-0.1f, -0.98f), at(0.0f, -1.18f), at(0.1f, -0.98f)};
    shape(r, spike, 3, rgb(0x392A34));
    for (const float side : {-1.0f, 1.0f}) {  // hooks at the lip
        const Vec2 tooth[3] = {at(side * 0.86f, -0.08f), at(side * 1.16f, 0.16f), at(side * 0.66f, -0.02f)};
        shape(r, tooth, 3, rgb(0x8C7A72));
        evilEye(r, at(side * 0.46f, -0.36f), at(side * 0.08f, -0.24f), 0.5f + 0.5f * warn, {0.0f, 1.0f}, red, 0.7f);
    }
    const Vec2 rift[5] = {at(0.06f, -0.9f), at(-0.08f, -0.76f), at(0.1f, -0.66f), at(-0.04f, -0.56f),
                          at(0.08f, -0.52f)};
    trace(r, rift, 5, 8.0f, rgb(0xFF4A32), false);
    trace(r, rift, 5, 3.0f, rgb(0xFFD36B), false);
    r.pop();

    if (down) {  // smoke squeezed out from under it
        const float t = saturate((h.age - h.warn - Hazard::kSnuffFall) / 0.35f);
        for (int i = 0; i < 12; ++i) {
            const float side = i % 2 ? 1.0f : -1.0f;
            const Vec2 p = foot + Vec2{side * (w + t * (30.0f + i * 9.0f)), -14.0f - (i % 3) * 18.0f * t};
            r.ellipse(p, 30.0f - i, 26.0f - i, rgb(0x1A0E22).alpha(0.8f * (1.0f - t) * fade));
        }
    }
}

// Smoke that hunts: a low rush of black tongues along the floor, with eyes.
void smoke(Renderer& r, const Hazard& h, float time) {
    const Vec2 p = px(h.position);
    const float dir = h.speed > 0 ? 1.0f : -1.0f;
    const float grow = h.active() ? saturate((h.warn + h.life - h.age) * 3.0f) : 0.3f + 0.7f * h.age / h.warn;
    r.glow({p.x, p.y - 30.0f}, 110.0f, rgb(0x9A2FD0).alpha(0.55f * grow));
    for (int pass = 0; pass < 2; ++pass) {  // violet rims first, then the dark inside them
        const float rim = pass == 0 ? 6.0f : 0.0f;
        const Color color = pass == 0 ? rgb(0xA545D8).alpha(0.9f * grow) : rgb(0x0D0416).alpha(grow);
        for (int i = 4; i >= 0; --i) {  // each leans back the way it came
            const float lick = std::sin(time * 17.0f + i * 2.3f);
            const float x = p.x - dir * (i * 27.0f - 18.0f);
            const float tall = ((i == 1 ? 82.0f : 66.0f - i * 9.0f) + lick * 9.0f) * grow + rim;
            const float half = 24.0f - i * 2.0f + rim;
            const Vec2 tongue[4] = {{x + dir * half, p.y},
                                    {x + dir * (half * 0.4f - 6.0f), p.y - tall * 0.62f},
                                    {x - dir * (30.0f + lick * 10.0f + rim), p.y - tall},
                                    {x - dir * half, p.y}};
            r.polygon(tongue, 4, color);
        }
    }
    for (const float k : {0.0f, 1.0f}) {
        r.glow({p.x + dir * (20.0f - k * 22.0f), p.y - 34.0f * grow - k * 3.0f}, 14.0f, rgb(0xFF2E55).alpha(grow));
        r.ellipse({p.x + dir * (20.0f - k * 22.0f), p.y - 34.0f * grow - k * 3.0f}, 6.0f, 3.5f, rgb(0xFFD0D8).alpha(grow),
                  -0.4f * dir);
    }
    for (int i = 0; i < 4; ++i) {
        const float t = std::fmod(time * 2.0f + i * 0.27f, 1.0f);
        r.ellipse({p.x - dir * (t * 110.0f - 10.0f), p.y - 16.0f - (i * 15.0f + t * 30.0f) * grow}, 4.0f, 4.0f,
                  kFireHot.alpha((1.0f - t) * grow));
    }
}

// A dead lantern, horned and caged, with a stolen flame gone sour in it.
void gibbet(Renderer& r, const Hazard& h, float time) {
    const Vec2 pivot = px(h.position);
    const float warn = saturate(h.age / h.warn), length_ = h.size * kTile;
    const float ending = saturate((h.warn + h.life - h.age) * 2.5f);
    const Color red = rgb(0xFF2E55);

    if (!h.active()) {  // the path it will sweep
        const float wide = std::fabs(h.angle);
        for (int i = 0; i <= 18; ++i) {
            const float a = -wide + 2.0f * wide * i / 18.0f;
            r.ellipse(pivot + Vec2{std::sin(a), std::cos(a)} * length_, 7.0f, 7.0f,
                      red.alpha(warn * (0.35f + 0.25f * std::sin(time * 18.0f - i * 0.8f))));
        }
    }

    const Vec2 hang = px(h.lantern());
    const float drop = easeOutCubic(warn) * ending;  // let down on its chain, and drawn up again
    const Vec2 c = lerp(pivot, hang, drop);
    chain(r, pivot, c - normalize(hang - pivot) * 46.0f);

    if (h.active() && ending >= 1.0f) {  // where it has just been
        for (int i = 3; i >= 1; --i) {
            Hazard was = h;
            was.age = std::max(h.warn, h.age - i * 0.045f);
            r.glow(px(was.lantern()), 52.0f - i * 8.0f, rgb(0xC0247A).alpha(0.4f - i * 0.09f));
        }
    }
    r.glow(c, 110.0f, red.alpha(0.45f));
    for (const float side : {-1.0f, 1.0f}) {  // horns and barbs
        curve(r, c + Vec2{side * 18.0f, -30.0f}, c + Vec2{side * 52.0f, -34.0f}, c + Vec2{side * 46.0f, -66.0f}, 15.0f,
              2.0f, rgb(0x6A5560));
        const Vec2 barb[3] = {c + Vec2{side * 28.0f, 8.0f}, c + Vec2{side * 52.0f, 30.0f}, c + Vec2{side * 24.0f, 24.0f}};
        shape(r, barb, 3, rgb(0x8C7A72));
    }
    const Vec2 cap[4] = {c + Vec2{-14.0f, -46.0f}, c + Vec2{14.0f, -46.0f}, c + Vec2{38.0f, -26.0f},
                         c + Vec2{-38.0f, -26.0f}};
    shape(r, cap, 4, rgb(0x4A3844));
    r.roundRect({c.x - 32.0f, c.y - 28.0f, 64.0f, 62.0f}, 14.0f, rgb(0x08040A));
    r.glow(c + Vec2{0.0f, 6.0f}, 44.0f, rgb(0xFF4A20).alpha(0.8f));
    drawFlame(r, c + Vec2{0.0f, 26.0f}, 34.0f, time * 1.7f + h.angle, red, kFireHot);
    for (const float x : {-28.0f, -10.0f, 10.0f, 28.0f}) r.line(c + Vec2{x, -26.0f}, c + Vec2{x, 32.0f}, 6.0f, rgb(0x392A34));
    r.line(c + Vec2{-34.0f, 34.0f}, c + Vec2{34.0f, 34.0f}, 12.0f, rgb(0x4A3844));
    const Vec2 fang[3] = {c + Vec2{-14.0f, 38.0f}, c + Vec2{0.0f, 62.0f}, c + Vec2{14.0f, 38.0f}};
    shape(r, fang, 3, rgb(0x392A34));
}

// A stretch of a claw's curve, from `first` to `last` along it (-1 to 1),
// `width` across at its fullest and torn a little along the edges.
void gash(Renderer& r, const Hazard& h, float first, float last, float width, float shift, Color color) {
    constexpr int kSteps = 20;
    const Vec2 c = px(h.position), along = fromAngle(h.angle), across{-along.y, along.x};
    Vec2 left{}, right{};
    for (int i = 0; i <= kSteps; ++i) {
        const float u = lerp(first, last, static_cast<float>(i) / kSteps);
        const Vec2 spine = c + along * (u * h.size * kTile) + across * (h.bow(u) * kTile + shift);
        const float span = (u - first) / std::max(0.001f, last - first);
        const float torn = 0.82f + 0.09f * static_cast<float>((i * 5) % 3);
        const float half = width * 0.5f * std::sqrt(std::max(0.0f, 4.0f * span * (1.0f - span))) * torn;
        const Vec2 l = spine + across * half, rr = spine - across * half;
        if (i > 0) {
            const Vec2 quad[4] = {left, l, rr, right};
            const Color colors[4] = {color, color, color, color};
            r.shadedQuad(quad, colors);
        }
        left = l;
        right = rr;
    }
}

// A claw's gash: scratched faintly across the room, then torn open.
void rend(Renderer& r, const Hazard& h, float time) {
    // Whichever way it is angled, the claw comes down it from above.
    const float down = std::sin(h.angle) >= 0.0f ? 1.0f : -1.0f;
    if (!h.active()) {
        const float w = saturate(h.age / h.warn);
        const float head = -down + down * 2.0f * std::min(1.0f, w * 2.2f);
        gash(r, h, -down, head, 30.0f, 0.0f, rgb(0xE0143C).alpha(0.16f + 0.18f * w));
        gash(r, h, -down, head, 5.0f + 5.0f * w, 0.0f,
             rgb(0xFF7A90).alpha(0.6f + 0.4f * std::sin(time * 24.0f) * w));
        if (w < 0.46f) {  // the three talons running ahead
            const Vec2 along = fromAngle(h.angle), across{-along.y, along.x};
            const Vec2 tip = px(h.position) + along * (head * h.size * kTile) + across * (h.bow(head) * kTile);
            for (const float k : {-1.0f, 0.0f, 1.0f}) {
                const Vec2 at = tip + across * (k * 24.0f);
                const Vec2 talon[3] = {at - along * (down * 70.0f) + across * 8.0f, at + along * (down * 10.0f),
                                       at - along * (down * 70.0f) - across * 8.0f};
                r.polygon(talon, 3, rgb(0xFFE6D0).alpha(0.9f));
            }
        }
        return;
    }
    const float t = saturate((h.age - h.warn) / h.life);
    const float fade = 1.0f - t * t, open = 1.0f - t * 0.6f;
    gash(r, h, -1.0f, 1.0f, 100.0f * open, 0.0f, rgb(0xE0143C).alpha(0.24f * (1.0f - t)));
    gash(r, h, -1.0f, 1.0f, 60.0f * open, 0.0f, rgb(0x0A0106).alpha(fade));
    gash(r, h, -0.97f, 0.97f, 40.0f * open, 3.0f, rgb(0xFF2E55).alpha(fade));
    gash(r, h, -0.9f, 0.9f, 14.0f * (1.0f - t), 5.0f, rgb(0xFFF2E4).alpha(1.0f - t));
    const Vec2 along = fromAngle(h.angle), across{-along.y, along.x};
    for (int i = 0; i < 12; ++i) {  // flecks flung off the cut
        const float u = (i - 5.5f) / 7.0f, side = i % 2 ? 1.0f : -1.0f;
        const Vec2 p = px(h.position) + along * (u * h.size * kTile) +
                       across * (h.bow(u) * kTile + side * (26.0f + t * (50.0f + i * 7.0f)));
        r.line(p, p + along * (down * 22.0f), 5.0f * (1.0f - t), rgb(0xFF7A90).alpha(1.0f - t));
    }
}

}  // namespace

void maw(Renderer& r, const Hazard& h, float time) {
    const Vec2 c = px(h.position);
    const float size = h.size * kTile, w = saturate(h.age / h.warn);
    const bool shut = h.active();
    const float t = shut ? saturate((h.age - h.warn) / h.life) : 0.0f;
    const Color red = rgb(0xFF2E55), bone = rgb(0xE8DCC6);
    // How far the jaws are apart: gaping, drawing wider, then snapping to.
    const float gape = shut ? size * 0.16f : size * (0.6f + 0.34f * w * w);

    r.push();
    r.fade(shut ? 1.0f - t * t : saturate(w * 2.5f));
    r.glow(c, size * 1.25f, red.alpha(shut ? 0.6f : 0.16f + 0.2f * w));
    if (!shut) r.ring(c, size, 4.0f, red.alpha(0.3f + 0.5f * w * (0.6f + 0.4f * std::sin(time * 26.0f))));
    for (const float end : {-1.0f, 1.0f}) {  // the upper jaw, then the lower
        Vec2 gum[9];
        for (int i = 0; i < 9; ++i) {
            const float u = (i - 4) / 4.0f;
            gum[i] = c + Vec2{u * size, end * (gape + size * 0.16f * (1.0f - u * u) - size * 0.5f * u * u * (gape / size))};
        }
        for (int i = 0; i < 8; ++i) {
            const Vec2 foot = lerp(gum[i], gum[i + 1], 0.5f);
            const float tall = size * (i % 2 ? 0.26f : 0.46f) * (i == 0 || i == 7 ? 0.7f : 1.0f);
            const Vec2 fang[3] = {foot + Vec2{-size * 0.095f, 0.0f}, foot + Vec2{0.0f, -end * tall},
                                  foot + Vec2{size * 0.095f, 0.0f}};
            shape(r, fang, 3, bone);
        }
        trace(r, gum, 9, size * 0.2f, rgb(0x08040A), false);
        trace(r, gum, 9, size * 0.11f, rgb(0x5A0A22), false);
        trace(r, gum, 9, 4.0f, rgb(0x9C44C0), false);
    }
    for (const float side : {-1.0f, 1.0f}) {  // its eyes, above
        const Vec2 eye = c + Vec2{0.0f, -size * 1.12f};
        evilEye(r, eye + Vec2{side * size * 0.62f, -size * 0.2f}, eye + Vec2{side * size * 0.1f, 0.0f},
                saturate(w * 3.0f), {0.0f, 1.0f}, red, 0.8f);
    }
    if (shut) {
        r.ellipse(c, size * (1.0f - t), 14.0f * (1.0f - t), kWhite.alpha(1.0f - t));
        for (int i = 0; i < 10; ++i) {
            const Vec2 out = fromAngle(i * 2.39996f);
            r.line(c + out * (size * (0.5f + t)), c + out * (size * (0.8f + 1.1f * t)), 6.0f * (1.0f - t), red);
        }
    }
    r.pop();
}

}  // namespace ember::guardians

namespace ember {

using namespace guardians;

void drawSnufferHazard(Renderer& r, const Hazard& h, float time) {
    switch (h.kind) {
        case HazardKind::Snuff: greatSnuffer(r, h, time); break;
        case HazardKind::Smoke: smoke(r, h, time); break;
        case HazardKind::Lantern: gibbet(r, h, time); break;
        case HazardKind::Rend: rend(r, h, time); break;
        case HazardKind::Maw: maw(r, h, time); break;
        default: break;
    }
}

}  // namespace ember
