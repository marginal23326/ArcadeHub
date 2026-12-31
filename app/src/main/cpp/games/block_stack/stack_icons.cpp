#include "games/block_stack/stack_icons.h"

#include <cmath>

#include "games/block_stack/iso_block.h"
#include "games/block_stack/stack_scenery.h"
#include "ui/theme.h"

namespace stack {

namespace {

using theme::kWhite;
constexpr Color kInk = rgb(0x17142B);
constexpr Color kGoldDeep = rgb(0xD9961A);
constexpr Color kGoldBright = rgb(0xFFD34D);
constexpr Color kRed = rgb(0xF0465A);
constexpr Color kIce = rgb(0x9FD8FF);

void wave(Renderer& r, Vec2 from, float width, float height, float thickness, Color color) {
    constexpr int kSteps = 8;
    Vec2 previous = from;
    for (int i = 1; i <= kSteps; ++i) {
        const float t = static_cast<float>(i) / kSteps;
        const Vec2 next = from + Vec2{width * t, std::sin(t * kTau * 1.5f) * height};
        r.line(previous, next, thickness, color);
        previous = next;
    }
}

void cloudShape(Renderer& r, Vec2 c, float s, Color color) {
    r.circle(c + Vec2{-s * 0.45f, s * 0.08f}, s * 0.32f, color);
    r.circle(c + Vec2{0.0f, -s * 0.14f}, s * 0.46f, color);
    r.circle(c + Vec2{s * 0.46f, s * 0.1f}, s * 0.3f, color);
    r.roundRect({c.x - s * 0.76f, c.y + s * 0.06f, s * 1.52f, s * 0.36f}, s * 0.18f, color);
}

void sun(Renderer& r, Vec2 c, float s) {
    for (int i = 0; i <= 4; ++i) {
        const Vec2 d = fromAngle(kPi + i * kPi / 4.0f);
        r.line(c + d * (s * 0.62f), c + d * (s * 0.92f), s * 0.13f, kGoldBright);
    }
    Vec2 half[14];
    for (int i = 0; i <= 13; ++i) half[i] = c + fromAngle(kPi + kPi * i / 13.0f) * (s * 0.48f);
    r.polygon(half, 14, kGoldBright);
    r.line(c + Vec2{-s * 0.85f, s * 0.14f}, c + Vec2{s * 0.85f, s * 0.14f}, s * 0.14f, kWhite);
    r.line(c + Vec2{-s * 0.45f, s * 0.44f}, c + Vec2{s * 0.45f, s * 0.44f}, s * 0.14f, kWhite);
}

void dot(Renderer& r, Vec2 c, float radius, Color color) { r.ellipse(c, radius, radius, color); }

void coin(Renderer& r, Vec2 c, float s) {
    r.circle(c, s, kGoldDeep);
    r.circle(c, s * 0.76f, kGoldBright);
    r.roundRect({c.x - s * 0.13f, c.y - s * 0.46f, s * 0.26f, s * 0.92f}, s * 0.13f, kGoldDeep);
}

// A small box on the isometric grid, centred on `c`. Sides first, so the top's
// anti-aliased edge blends over them.
void block(Renderer& r, Vec2 c, float width, float height, Color color) {
    const Vec2 base{c.x, c.y + height * 0.5f};
    const float half = width * 0.5f;
    const auto at = [&](float x, float y, float z) { return isoPoint(base, x, y, z); };
    r.quad(at(-half, height, half), at(half, height, half), at(half, 0.0f, half), at(-half, 0.0f, half),
           shade(color, 0.76f));
    r.quad(at(half, height, half), at(half, height, -half), at(half, 0.0f, -half), at(half, 0.0f, half),
           shade(color, 0.56f));
    r.quad(at(-half, height, -half), at(half, height, -half), at(half, height, half), at(-half, height, half), color);
}

}  // namespace

void drawStar(Renderer& r, Vec2 c, float s, Color color) {
    Vec2 outer[5], inner[5];
    for (int i = 0; i < 5; ++i) {
        outer[i] = c + fromAngle(-kPi * 0.5f + i * kTau / 5.0f) * s;
        inner[i] = c + fromAngle(-kPi * 0.5f + (i + 0.5f) * kTau / 5.0f) * (s * 0.46f);
    }
    r.polygon(inner, 5, color);
    for (int i = 0; i < 5; ++i) {
        // Each point reaches a little into the middle, so no seam shows.
        const Vec2 a = inner[(i + 4) % 5], b = inner[i];
        r.triangle(outer[i], lerp(b, c, 0.15f), lerp(a, c, 0.15f), color);
    }
}

void drawHeart(Renderer& r, Vec2 c, float s, Color color) {
    r.circle(c + Vec2{-s * 0.45f, -s * 0.28f}, s * 0.52f, color);
    r.circle(c + Vec2{s * 0.45f, -s * 0.28f}, s * 0.52f, color);
    r.triangle(c + Vec2{-s * 0.93f, -s * 0.08f}, c + Vec2{s * 0.93f, -s * 0.08f}, c + Vec2{0.0f, s * 0.9f},
               color);
}

void drawTrophy(Renderer& r, Vec2 c, float s, Color color) {
    r.arc(c + Vec2{-s * 0.6f, -s * 0.4f}, s * 0.32f, s * 0.15f, kPi * 0.5f, kPi, color);
    r.arc(c + Vec2{s * 0.6f, -s * 0.4f}, s * 0.32f, s * 0.15f, -kPi * 0.5f, kPi, color);
    Vec2 cup[11] = {c + Vec2{-s * 0.62f, -s * 0.85f}, c + Vec2{s * 0.62f, -s * 0.85f}};
    for (int i = 0; i <= 8; ++i) {
        const float a = kPi * i / 8.0f;
        cup[2 + i] = c + Vec2{std::cos(a) * s * 0.6f, -s * 0.35f + std::sin(a) * s * 0.58f};
    }
    r.polygon(cup, 11, color);
    r.rect({c.x - s * 0.11f, c.y + s * 0.18f, s * 0.22f, s * 0.45f}, color);
    r.roundRect({c.x - s * 0.52f, c.y + s * 0.58f, s * 1.04f, s * 0.28f}, s * 0.1f, color);
}

void drawFloorsIcon(Renderer& r, Vec2 c, float s, Color color) {
    for (int floor = 0; floor < 3; ++floor) {
        const Rect slab{c.x - s * 0.72f, c.y - s * 0.92f + floor * s * 0.64f, s * 1.44f, s * 0.54f};
        r.roundRect(slab, s * 0.1f, color);
        for (int i = 0; i < 3; ++i) {
            r.rect({slab.x + s * (0.18f + i * 0.42f), slab.y + s * 0.13f, s * 0.24f, s * 0.26f}, kInk);
        }
    }
}

void drawFlame(Renderer& r, Vec2 c, float s) {
    const auto drop = [&](Vec2 at, float size, Color color) {
        Vec2 p[14];
        for (int i = 0; i <= 12; ++i) p[i] = at + fromAngle(-kPi * 0.16f + kPi * 1.32f * i / 12.0f) * size;
        p[13] = at + Vec2{size * 0.1f, -size * 1.75f};
        r.polygon(p, 14, color);
    };
    drop(c + Vec2{0.0f, s * 0.28f}, s * 0.68f, rgb(0xFF7A2E));
    drop(c + Vec2{0.0f, s * 0.5f}, s * 0.4f, kGoldBright);
}

void drawHourglass(Renderer& r, Vec2 c, float s, Color color) {
    r.triangle(c + Vec2{-s * 0.6f, -s * 0.8f}, c + Vec2{s * 0.6f, -s * 0.8f}, c, color);
    r.triangle(c, c + Vec2{s * 0.6f, s * 0.8f}, c + Vec2{-s * 0.6f, s * 0.8f}, color);
    r.line(c + Vec2{-s * 0.75f, -s * 0.9f}, c + Vec2{s * 0.75f, -s * 0.9f}, s * 0.22f, color);
    r.line(c + Vec2{-s * 0.75f, s * 0.9f}, c + Vec2{s * 0.75f, s * 0.9f}, s * 0.22f, color);
}

void drawArrow(Renderer& r, Vec2 from, Vec2 to, float width, Color color) {
    const Vec2 d = normalize(to - from);
    const Vec2 side{-d.y, d.x};
    const Vec2 neck = to - d * (width * 2.0f);
    r.line(from, neck, width, color);
    r.triangle(to, neck + side * (width * 1.7f), neck - side * (width * 1.7f), color);
}

void drawTower(Renderer& r, Vec2 c, float s) {
    for (int i = 0; i < 3; ++i) {
        block(r, c + Vec2{0.0f, s * 0.5f - i * s * 0.34f}, s * 0.95f, s * 0.34f, hsv(10.0f + i * 14.0f, 0.62f, 0.96f));
    }
    block(r, c + Vec2{s * 0.45f, -s * 0.84f}, s * 0.8f, s * 0.3f, kGoldBright);
}

void drawCraneIcon(Renderer& r, Vec2 c, float s) {
    const Color steel = rgb(0xF2B233);
    r.rect({c.x - s * 1.2f, c.y - s, s * 2.4f, s * 0.16f}, steel);
    const Vec2 hook = c + Vec2{0.0f, -s * 0.85f};
    const Vec2 eye = c + Vec2{s * 0.32f, -s * 0.12f};
    r.line(hook, eye, s * 0.08f, kWhite);
    r.line(eye, eye + Vec2{-s * 0.5f, s * 0.42f}, s * 0.07f, kWhite);
    r.line(eye, eye + Vec2{s * 0.5f, s * 0.42f}, s * 0.07f, kWhite);
    block(r, eye + Vec2{0.0f, s * 0.75f}, s * 0.82f, s * 0.36f, rgb(0xFF8A5B));
    dot(r, eye, s * 0.1f, kRed);
}

void drawZoneBadge(Renderer& r, int style, Vec2 c, float radius) {
    const Zone& z = zone(style);
    r.circle(c, radius, z.accent);
    r.circle(c, radius * 0.88f, z.skyMiddle);
    const float s = radius * 0.66f;
    switch (style) {
        case 0:  // the sea: a sailing boat
            r.triangle(c + Vec2{0.0f, -s * 0.85f}, c + Vec2{s * 0.6f, s * 0.12f}, c + Vec2{0.0f, s * 0.12f}, kWhite);
            r.triangle(c + Vec2{-s * 0.12f, -s * 0.5f}, c + Vec2{-s * 0.12f, s * 0.12f},
                       c + Vec2{-s * 0.6f, s * 0.12f}, kGoldBright);
            r.quad(c + Vec2{-s * 0.75f, s * 0.24f}, c + Vec2{s * 0.75f, s * 0.24f}, c + Vec2{s * 0.45f, s * 0.55f},
                   c + Vec2{-s * 0.45f, s * 0.55f}, rgb(0xC9744E));
            wave(r, c + Vec2{-s * 0.75f, s * 0.78f}, s * 1.5f, s * 0.1f, s * 0.13f, kIce);
            break;
        case 1:
            cloudShape(r, c, s, kWhite);
            break;
        case 2: sun(r, c + Vec2{0.0f, s * 0.18f}, s); break;
        case 3:
            cloudShape(r, c + Vec2{0.0f, -s * 0.35f}, s * 0.95f, rgb(0xBFC8E0));
            r.triangle(c + Vec2{s * 0.08f, -s * 0.05f}, c + Vec2{-s * 0.34f, s * 0.48f}, c + Vec2{s * 0.1f, s * 0.4f},
                       kGoldBright);
            r.triangle(c + Vec2{-s * 0.04f, s * 0.28f}, c + Vec2{s * 0.3f, s * 0.26f}, c + Vec2{-s * 0.18f, s * 0.95f},
                       kGoldBright);
            break;
        case 4:  // night: a crescent and a star
            r.circle(c + Vec2{-s * 0.12f, s * 0.06f}, s * 0.68f, rgb(0xFFF3C0));
            r.circle(c + Vec2{s * 0.22f, -s * 0.18f}, s * 0.58f, z.skyMiddle);
            drawStar(r, c + Vec2{s * 0.48f, -s * 0.36f}, s * 0.3f, kWhite);
            break;
        case 5: {  // space: a rocket flying up and right
            const Vec2 up = normalize({1.0f, -1.0f});
            const Vec2 side{-up.y, up.x};
            const auto at = [&](float along, float across) { return c + up * (along * s) + side * (across * s); };
            r.line(at(-0.52f, 0.0f), at(-0.95f, 0.0f), s * 0.24f, rgb(0xFF7A2E));
            r.triangle(at(-0.08f, 0.2f), at(-0.55f, 0.55f), at(-0.55f, 0.2f), kRed);
            r.triangle(at(-0.08f, -0.2f), at(-0.55f, -0.2f), at(-0.55f, -0.55f), kRed);
            const Vec2 body[7] = {at(-0.55f, 0.28f), at(0.35f, 0.28f),  at(0.72f, 0.16f), at(0.92f, 0.0f),
                                  at(0.72f, -0.16f), at(0.35f, -0.28f), at(-0.55f, -0.28f)};
            r.polygon(body, 7, kWhite);
            dot(r, at(0.2f, 0.0f), s * 0.16f, z.skyBottom);
            break;
        }
        default: {  // the galaxy: a ringed planet
            const auto ring = [&](float from, float to) {
                constexpr int kSteps = 9;
                const Vec2 axis = fromAngle(-0.35f);
                const Vec2 across{-axis.y, axis.x};
                Vec2 previous{};
                for (int i = 0; i <= kSteps; ++i) {
                    const float a = lerp(from, to, static_cast<float>(i) / kSteps);
                    const Vec2 p = c + axis * (std::cos(a) * s) + across * (std::sin(a) * s * 0.32f);
                    if (i > 0) r.line(previous, p, s * 0.14f, kGoldBright);
                    previous = p;
                }
            };
            ring(kPi, kTau);
            r.circle(c, s * 0.54f, rgb(0xFF8AE2));
            r.circle(c + Vec2{-s * 0.14f, -s * 0.16f}, s * 0.24f, rgb(0xFFC2F0));
            ring(0.0f, kPi);
            break;
        }
    }
}

void drawTwistBadge(Renderer& r, Twist twist, Vec2 c, float radius) {
    if (twist == Twist::None) return;
    r.circle(c, radius, kWhite);
    r.circle(c, radius * 0.88f, kInk);
    const float s = radius * 0.64f;
    const float t = s * 0.16f;
    switch (twist) {
        case Twist::Gust:  // wind
            r.line(c + Vec2{-s * 0.85f, -s * 0.42f}, c + Vec2{s * 0.3f, -s * 0.42f}, t, kIce);
            r.arc(c + Vec2{s * 0.3f, -s * 0.64f}, s * 0.22f, t, -kPi * 0.9f, kPi * 1.4f, kIce, true);
            r.line(c + Vec2{-s * 0.85f, 0.0f}, c + Vec2{s * 0.75f, 0.0f}, t, kIce);
            r.line(c + Vec2{-s * 0.85f, s * 0.42f}, c + Vec2{s * 0.1f, s * 0.42f}, t, kIce);
            r.arc(c + Vec2{s * 0.1f, s * 0.64f}, s * 0.22f, t, -kPi * 0.5f, kPi * 1.4f, kIce, true);
            break;
        case Twist::Breathe:  // the block grows and shrinks
            r.roundRect({c.x - s * 0.24f, c.y - s * 0.34f, s * 0.48f, s * 0.68f}, s * 0.08f, kGoldBright);
            drawArrow(r, c + Vec2{-s * 0.34f, 0.0f}, c + Vec2{-s * 0.98f, 0.0f}, t * 1.1f, kWhite);
            drawArrow(r, c + Vec2{s * 0.34f, 0.0f}, c + Vec2{s * 0.98f, 0.0f}, t * 1.1f, kWhite);
            break;
        case Twist::Quake:  // a shaking house
            r.rect({c.x - s * 0.34f, c.y - s * 0.2f, s * 0.68f, s * 0.7f}, kGoldBright);
            r.triangle(c + Vec2{-s * 0.48f, -s * 0.2f}, c + Vec2{0.0f, -s * 0.72f}, c + Vec2{s * 0.48f, -s * 0.2f},
                       kRed);
            for (float side : {-1.0f, 1.0f}) {
                const float x = c.x + side * s * 0.74f;
                r.line({x, c.y - s * 0.4f}, {x + side * s * 0.18f, c.y - s * 0.1f}, t, kWhite);
                r.line({x + side * s * 0.18f, c.y - s * 0.1f}, {x, c.y + s * 0.2f}, t, kWhite);
                r.line({x, c.y + s * 0.2f}, {x + side * s * 0.18f, c.y + s * 0.5f}, t, kWhite);
            }
            r.line(c + Vec2{-s * 0.6f, s * 0.68f}, c + Vec2{s * 0.6f, s * 0.68f}, t, kWhite);
            break;
        case Twist::Phantom: {  // a ghost
            Vec2 head[14];
            for (int i = 0; i <= 11; ++i) head[i] = c + Vec2{0.0f, -s * 0.18f} + fromAngle(kPi + kPi * i / 11.0f) * (s * 0.62f);
            head[12] = c + Vec2{s * 0.62f, s * 0.45f};
            head[13] = c + Vec2{-s * 0.62f, s * 0.45f};
            r.polygon(head, 14, kWhite);
            for (int i = 0; i < 3; ++i) {
                const float x = c.x - s * 0.62f + i * s * 0.413f;
                r.triangle({x, c.y + s * 0.42f}, {x + s * 0.413f, c.y + s * 0.42f}, {x + s * 0.207f, c.y + s * 0.82f},
                           kWhite);
            }
            dot(r, c + Vec2{-s * 0.22f, -s * 0.2f}, s * 0.12f, kInk);
            dot(r, c + Vec2{s * 0.22f, -s * 0.2f}, s * 0.12f, kInk);
            break;
        }
        case Twist::LowGravity:  // a balloon
            r.ellipse(c + Vec2{0.0f, -s * 0.3f}, s * 0.5f, s * 0.62f, kRed);
            r.ellipse(c + Vec2{-s * 0.16f, -s * 0.52f}, s * 0.12f, s * 0.2f, kWhite.alpha(0.7f), 0.4f);
            r.triangle(c + Vec2{0.0f, s * 0.24f}, c + Vec2{s * 0.16f, s * 0.44f}, c + Vec2{-s * 0.16f, s * 0.44f},
                       kRed);
            r.line(c + Vec2{0.0f, s * 0.44f}, c + Vec2{s * 0.14f, s * 0.68f}, t * 0.6f, kWhite);
            r.line(c + Vec2{s * 0.14f, s * 0.68f}, c + Vec2{-s * 0.02f, s * 0.92f}, t * 0.6f, kWhite);
            break;
        default: break;
    }
}

Color specialColor(Special special) {
    switch (special) {
        case Special::Gold: return rgb(0xFFCB3D);
        case Special::Magnet: return rgb(0xF0465A);
        case Special::Comet: return rgb(0xFF7A2E);
        case Special::Prism: return rgb(0xE6C8FF);
        default: return theme::kText;
    }
}

void drawSpecialIcon(Renderer& r, Special special, Vec2 c, float s) {
    switch (special) {
        case Special::Gold: coin(r, c, s * 0.9f); break;
        case Special::Magnet: {
            const float w = s * 0.42f, radius = s * 0.55f;
            r.arc(c + Vec2{0.0f, s * 0.12f}, radius, w, 0.0f, kPi, kRed);
            for (float side : {-1.0f, 1.0f}) {
                const float x = c.x + side * radius - w * 0.5f;
                r.rect({x, c.y - s * 0.45f, w, s * 0.57f}, kRed);
                r.rect({x, c.y - s * 0.85f, w, s * 0.4f}, kWhite);
            }
            break;
        }
        case Special::Comet:
            for (int i = 0; i < 3; ++i) {
                const Vec2 from = c + Vec2{-s * (0.15f + 0.1f * i), s * (-0.62f + 0.3f * i)};
                r.line(from, from + Vec2{-s * (0.85f - 0.15f * i), -s * 0.3f}, s * 0.2f, rgb(0xFFB04A));
            }
            r.circle(c + Vec2{s * 0.18f, s * 0.18f}, s * 0.62f, rgb(0xFF7A2E));
            r.circle(c + Vec2{s * 0.26f, s * 0.26f}, s * 0.32f, kGoldBright);
            break;
        case Special::Prism: {  // grow back to full size
            constexpr Color kRays[4] = {rgb(0xFF6B8A), rgb(0xFFD34D), rgb(0x6CF2A0), rgb(0x6CC8FF)};
            for (int i = 0; i < 4; ++i) {
                const Vec2 d = fromAngle(kPi * 0.25f + i * kPi * 0.5f);
                drawArrow(r, c + d * (s * 0.22f), c + d * (s * 1.12f), s * 0.24f, kRays[i]);
            }
            r.roundRect({c.x - s * 0.3f, c.y - s * 0.3f, s * 0.6f, s * 0.6f}, s * 0.1f, kWhite);
            break;
        }
        default: break;
    }
}

void drawPerkIcon(Renderer& r, Blueprint perk, StackMode mode, Vec2 c, float s) {
    const float t = s * 0.15f;  // stroke
    switch (perk) {
        case Blueprint::Rebuild:
            if (mode == StackMode::Crane) {
                drawHeart(r, c, s * 0.9f, kRed);
                r.rect({c.x - s * 0.34f, c.y - s * 0.22f, s * 0.68f, s * 0.18f}, kWhite);
                r.rect({c.x - s * 0.09f, c.y - s * 0.47f, s * 0.18f, s * 0.68f}, kWhite);
            } else {  // a thin block becomes a full one
                block(r, c + Vec2{-s * 0.72f, s * 0.3f}, s * 0.34f, s * 0.24f, theme::kTextDim);
                drawArrow(r, c + Vec2{-s * 0.62f, -s * 0.3f}, c + Vec2{-s * 0.12f, -s * 0.62f}, t * 0.8f, kWhite);
                block(r, c + Vec2{s * 0.28f, s * 0.12f}, s * 0.82f, s * 0.42f, rgb(0x6CF2A0));
            }
            break;
        case Blueprint::SteadyHands:  // a big target
            r.circle(c, s * 0.95f, kRed);
            r.circle(c, s * 0.68f, kWhite);
            r.circle(c, s * 0.42f, kRed);
            r.circle(c, s * 0.17f, kWhite);
            break;
        case Blueprint::SlowWinds: {  // a turtle
            const Color skin = rgb(0x8BD96B), shell = rgb(0x2F9E62);
            for (float x : {-0.5f, 0.28f}) r.roundRect({c.x + x * s, c.y + s * 0.18f, s * 0.28f, s * 0.42f}, s * 0.14f, skin);
            r.triangle(c + Vec2{-s * 0.62f, s * 0.05f}, c + Vec2{-s * 0.98f, s * 0.24f}, c + Vec2{-s * 0.6f, s * 0.3f},
                       skin);
            r.circle(c + Vec2{s * 0.78f, -s * 0.04f}, s * 0.3f, skin);
            dot(r, c + Vec2{s * 0.86f, -s * 0.1f}, s * 0.07f, kInk);
            Vec2 dome[14];
            for (int i = 0; i <= 13; ++i) {
                const float a = kPi + kPi * i / 13.0f;
                dome[i] = c + Vec2{-s * 0.08f + std::cos(a) * s * 0.66f, s * 0.3f + std::sin(a) * s * 0.78f};
            }
            r.polygon(dome, 14, shell);
            dot(r, c + Vec2{-s * 0.08f, -s * 0.18f}, s * 0.17f, skin);
            dot(r, c + Vec2{-s * 0.42f, s * 0.08f}, s * 0.11f, skin);
            dot(r, c + Vec2{s * 0.28f, s * 0.08f}, s * 0.11f, skin);
            break;
        }
        case Blueprint::SafetyNet:  // a block caught in a net
            block(r, c + Vec2{0.0f, -s * 0.34f}, s * 0.62f, s * 0.32f, kGoldBright);
            r.arc(c + Vec2{0.0f, -s * 0.2f}, s * 0.86f, t * 0.8f, 0.25f, kPi - 0.5f, kWhite);
            r.arc(c + Vec2{0.0f, -s * 0.38f}, s * 0.8f, t * 0.5f, 0.55f, kPi - 1.1f, kWhite);
            for (int i = -2; i <= 2; ++i) {
                r.line(c + Vec2{i * s * 0.3f, s * 0.14f}, c + Vec2{i * s * 0.22f, s * 0.64f}, t * 0.45f, kWhite);
            }
            for (float side : {-1.0f, 1.0f}) {
                r.line(c + Vec2{side * s * 0.84f, s * 0.02f}, c + Vec2{side * s * 0.84f, s * 0.82f}, t, kRed);
            }
            break;
        case Blueprint::Midas: {  // a crown
            r.quad(c + Vec2{-s * 0.82f, -s * 0.05f}, c + Vec2{s * 0.82f, -s * 0.05f}, c + Vec2{s * 0.82f, s * 0.46f},
                   c + Vec2{-s * 0.82f, s * 0.46f}, kGoldBright);
            r.triangle(c + Vec2{-s * 0.82f, -s * 0.6f}, c + Vec2{-s * 0.25f, 0.0f}, c + Vec2{-s * 0.82f, 0.0f},
                       kGoldBright);
            r.triangle(c + Vec2{0.0f, -s * 0.8f}, c + Vec2{s * 0.42f, 0.0f}, c + Vec2{-s * 0.42f, 0.0f}, kGoldBright);
            r.triangle(c + Vec2{s * 0.82f, -s * 0.6f}, c + Vec2{s * 0.82f, 0.0f}, c + Vec2{s * 0.25f, 0.0f},
                       kGoldBright);
            r.roundRect({c.x - s * 0.82f, c.y + s * 0.56f, s * 1.64f, s * 0.22f}, s * 0.1f, kGoldDeep);
            dot(r, c + Vec2{0.0f, s * 0.2f}, s * 0.14f, kRed);
            dot(r, c + Vec2{-s * 0.48f, s * 0.2f}, s * 0.1f, kIce);
            dot(r, c + Vec2{s * 0.48f, s * 0.2f}, s * 0.1f, kIce);
            break;
        }
        case Blueprint::Reservoir: drawHourglass(r, c, s * 0.9f, kIce); break;
        case Blueprint::GreenThumb: {  // a sprout
            const Color leaf = rgb(0x6CF2A0);
            r.line(c + Vec2{0.0f, s * 0.7f}, c + Vec2{0.0f, -s * 0.2f}, t, rgb(0x3CBF7A));
            r.ellipse(c + Vec2{-s * 0.44f, -s * 0.3f}, s * 0.48f, s * 0.26f, leaf, 0.6f);
            r.ellipse(c + Vec2{s * 0.44f, -s * 0.52f}, s * 0.48f, s * 0.26f, leaf, -0.6f);
            r.roundRect({c.x - s * 0.55f, c.y + s * 0.62f, s * 1.1f, s * 0.22f}, s * 0.1f, rgb(0xC9744E));
            break;
        }
        case Blueprint::Showman:  // the flame climbs higher
            drawFlame(r, c + Vec2{-s * 0.28f, s * 0.12f}, s * 0.78f);
            drawArrow(r, c + Vec2{s * 0.6f, s * 0.6f}, c + Vec2{s * 0.6f, -s * 0.75f}, t * 1.3f, rgb(0x6CF2A0));
            break;
        case Blueprint::Gyroscope: {  // an anchor holds it still
            const Color steel = rgb(0xC9D4EE);
            r.ring(c + Vec2{0.0f, -s * 0.68f}, s * 0.2f, t, steel);
            r.line(c + Vec2{0.0f, -s * 0.48f}, c + Vec2{0.0f, s * 0.74f}, t * 1.2f, steel);
            r.line(c + Vec2{-s * 0.42f, -s * 0.22f}, c + Vec2{s * 0.42f, -s * 0.22f}, t * 1.2f, steel);
            r.arc(c + Vec2{0.0f, s * 0.05f}, s * 0.7f, t * 1.2f, 0.3f, kPi - 0.6f, steel, true);
            for (float side : {-1.0f, 1.0f}) {
                const Vec2 tip = c + Vec2{side * s * 0.72f, s * 0.1f};
                r.triangle(tip, tip + Vec2{side * s * 0.14f, s * 0.38f}, tip + Vec2{-side * s * 0.28f, s * 0.26f},
                           steel);
            }
            break;
        }
        case Blueprint::LaserLevel:  // a line down to the spot
            block(r, c + Vec2{0.0f, -s * 0.66f}, s * 0.55f, s * 0.24f, kGoldBright);
            for (int i = 0; i < 3; ++i) {
                r.rect({c.x - s * 0.06f, c.y - s * 0.34f + i * s * 0.26f, s * 0.12f, s * 0.16f}, rgb(0x6CFF9E));
            }
            r.ring(c + Vec2{0.0f, s * 0.62f}, s * 0.32f, t * 0.8f, rgb(0x6CFF9E));
            r.line(c + Vec2{-s * 0.55f, s * 0.62f}, c + Vec2{s * 0.55f, s * 0.62f}, t * 0.6f, rgb(0x6CFF9E));
            break;
        default:  // a pile of coins
            coin(r, c + Vec2{-s * 0.42f, s * 0.3f}, s * 0.52f);
            coin(r, c + Vec2{s * 0.42f, s * 0.3f}, s * 0.52f);
            coin(r, c + Vec2{0.0f, -s * 0.3f}, s * 0.6f);
            break;
    }
}

const char* perkWord(Blueprint perk, StackMode mode) {
    switch (perk) {
        case Blueprint::Rebuild: return mode == StackMode::Crane ? "LIFE" : "BIG";
        case Blueprint::SteadyHands: return "EASY";
        case Blueprint::SlowWinds: return "SLOW";
        case Blueprint::SafetyNet: return "SAVE";
        case Blueprint::Midas: return "GOLD";
        case Blueprint::Reservoir: return "TIME";
        case Blueprint::GreenThumb: return "GROW";
        case Blueprint::Showman: return "COMBO";
        case Blueprint::Gyroscope: return "STILL";
        case Blueprint::LaserLevel: return "AIM";
        default: return "POINTS";
    }
}

}  // namespace stack
