#include "games/emberdeep/ember_icons.h"

#include <algorithm>
#include <cmath>

#include "games/emberdeep/ember_art.h"
#include "ui/theme.h"

namespace ember {
namespace {

constexpr Color kWax = rgb(0xFFF0D2);
constexpr Color kInk = rgb(0x1A1420);
constexpr Color kFire = rgb(0xFF7A45);
constexpr Color kFireHot = rgb(0xFFD36B);
constexpr Color kBolt = rgb(0xFFE45C);
constexpr Color kGlim = rgb(0x8FF3E0);
constexpr Color kFrost = rgb(0x9FE3FF);
constexpr Color kRed = rgb(0xFF5C74);
constexpr Color kGreen = rgb(0x46C96A);
constexpr Color kSteel = rgb(0xDDE6FF);
constexpr Color kSteelDark = rgb(0x8C9AC4);
constexpr Color kWood = rgb(0x8A5A3C);
constexpr Color kBrass = rgb(0xC2A86F);
constexpr Color kStone = rgb(0x8B93AE);
constexpr Color kStoneDark = rgb(0x5B6478);
constexpr Color kVeil = rgb(0x9B7CFF);
constexpr Color kWhite = rgb(0xFFFFFF);

// Draws in a box running from -1 to 1 around the centre.
struct Pen {
    Renderer& r;
    Vec2 c;
    float s;

    Vec2 at(float x, float y) const { return {c.x + x * s, c.y + y * s}; }
    void tri(float ax, float ay, float bx, float by, float cx, float cy, Color color) const {
        const Vec2 points[3] = {at(ax, ay), at(bx, by), at(cx, cy)};
        r.polygon(points, 3, color);
    }
    void quad(float ax, float ay, float bx, float by, float cx, float cy, float dx, float dy, Color color) const {
        r.quad(at(ax, ay), at(bx, by), at(cx, cy), at(dx, dy), color);
    }
    void line(float ax, float ay, float bx, float by, float width, Color color) const {
        r.line(at(ax, ay), at(bx, by), width * s, color);
    }
    void dot(float x, float y, float radius, Color color) const {
        r.ellipse(at(x, y), radius * s, radius * s, color);
    }
    void box(float x, float y, float w, float h, float corner, Color color) const {
        r.roundRect({c.x + x * s, c.y + y * s, w * s, h * s}, corner * s, color);
    }
    void heart(float x, float y, float width, Color color) const { drawHeart(r, at(x, y), width * s, color); }

    // A thick arrow with its point at (bx, by).
    void arrow(float ax, float ay, float bx, float by, float width, Color color) const {
        const Vec2 d = normalize({bx - ax, by - ay}), n{-d.y, d.x};
        const float head = width * 2.0f;
        const float mx = bx - d.x * head, my = by - d.y * head;
        line(ax, ay, mx, my, width, color);
        tri(bx, by, mx + n.x * width * 1.3f, my + n.y * width * 1.3f, mx - n.x * width * 1.3f,
            my - n.y * width * 1.3f, color);
    }

    // A comic book bang.
    void star(float x, float y, float outer, float inner, int points, float turn, Color color) const {
        Vec2 core[16];
        const int count = std::min(points, 16);
        const float step = kTau / count;
        for (int i = 0; i < count; ++i) core[i] = at(x, y) + fromAngle(turn + (i + 0.5f) * step) * (inner * s);
        r.polygon(core, count, color);
        for (int i = 0; i < count; ++i) {
            const Vec2 spike[3] = {core[(i + count - 1) % count], at(x, y) + fromAngle(turn + i * step) * (outer * s),
                                   core[i]};
            r.polygon(spike, 3, color);
        }
    }

    // The hero in miniature: this is "you" wherever it appears.
    void you(float x, float y, float height, float time) const {
        constexpr float kDrawn = 88.0f;  // how tall drawHero draws
        r.push();
        r.translate(c.x + x * s, c.y + y * s);
        r.scale(height * s / kDrawn, {0.0f, 0.0f});
        drawHero(r, {0.0f, kDrawn * 0.5f}, HeroPose{}, time);
        r.pop();
    }

    // A small grumpy creature: "an enemy".
    void foe(float x, float y, float radius) const {
        dot(x, y, radius, kRed);
        for (float side : {-1.0f, 1.0f}) {
            dot(x + side * radius * 0.36f, y + radius * 0.08f, radius * 0.19f, kInk);
            line(x + side * radius * 0.66f, y - radius * 0.46f, x + side * radius * 0.14f, y - radius * 0.14f,
                 radius * 0.2f, kInk);
        }
    }

    // A little winged bug with a lamp for a tail.
    void firefly(float x, float y, float radius, float time) const {
        const float flap = std::sin(time * 18.0f) * 0.18f;
        for (float side : {-1.0f, 1.0f}) {
            r.ellipse(at(x + side * radius * 0.95f, y - radius * 0.85f), radius * 0.95f * s, radius * 0.5f * s,
                      kWhite.alpha(0.9f), side * (-0.65f + flap));
        }
        r.glow(at(x, y + radius * 0.35f), radius * 2.6f * s, kBolt.alpha(0.75f));
        dot(x, y + radius * 0.35f, radius, kBolt);
        dot(x, y + radius * 0.35f, radius * 0.45f, kWhite);
        dot(x, y - radius * 0.62f, radius * 0.6f, kInk);
    }

    // A ball of fire flying right.
    void fireball(float x, float y, float radius) const {
        tri(x, y - radius, x - radius * 2.9f, y - radius * 0.45f, x, y + radius * 0.1f, kFire);
        tri(x, y - radius * 0.3f, x - radius * 2.3f, y + radius * 0.75f, x, y + radius, kFire);
        dot(x, y, radius, kFire);
        dot(x + radius * 0.14f, y, radius * 0.62f, kFireHot);
        dot(x + radius * 0.24f, y, radius * 0.26f, kWhite);
    }

    // A snowflake of six arms.
    void flake(float x, float y, float radius, float width, Color color) const {
        for (int i = 0; i < 6; ++i) {
            const Vec2 d = fromAngle(i * kPi / 3 - kPi * 0.5f);
            line(x, y, x + d.x * radius, y + d.y * radius, width, color);
            const float mx = x + d.x * radius * 0.58f, my = y + d.y * radius * 0.58f;
            for (float side : {-0.9f, 0.9f}) {
                const Vec2 b = fromAngle(i * kPi / 3 - kPi * 0.5f + side);
                line(mx, my, mx + b.x * radius * 0.32f, my + b.y * radius * 0.32f, width * 0.75f, color);
            }
        }
    }
};

Pen pen(Renderer& r, Vec2 c, float size) { return {r, c, size * 0.5f}; }

// Green circle with a plus, or with "+1" when one of something is added.
void plusOne(const Pen& p, float x, float y, float radius) {
    p.dot(x, y, radius + 0.08f, kInk);
    p.dot(x, y, radius, kGreen);
    p.line(x - radius * 0.72f, y, x - radius * 0.08f, y, radius * 0.22f, kWhite);
    p.line(x - radius * 0.4f, y - radius * 0.32f, x - radius * 0.4f, y + radius * 0.32f, radius * 0.22f, kWhite);
    p.line(x + radius * 0.36f, y - radius * 0.5f, x + radius * 0.36f, y + radius * 0.5f, radius * 0.24f, kWhite);
    p.line(x + radius * 0.12f, y - radius * 0.26f, x + radius * 0.36f, y - radius * 0.5f, radius * 0.22f, kWhite);
}

void upBadge(const Pen& p, float x, float y, float radius) {
    p.dot(x, y, radius + 0.08f, kInk);
    p.dot(x, y, radius, kGreen);
    p.tri(x, y - radius * 0.72f, x + radius * 0.62f, y, x - radius * 0.62f, y, kWhite);
    p.box(x - radius * 0.2f, y - radius * 0.1f, radius * 0.4f, radius * 0.68f, radius * 0.08f, kWhite);
}

}  // namespace

Color artColor(Art art) {
    switch (art) {
        case Art::Mend: return kRed;
        case Art::Flare: return kFire;
        case Art::Ward: return theme::kGold;
        case Art::Hush: return kFrost;
        case Art::Lance: return kFireHot;
        default: return kGlim;
    }
}

void drawUpBadge(Renderer& r, Vec2 center, float radius) { upBadge(pen(r, center, radius * 2.0f), 0.0f, 0.0f, 0.92f); }

void drawGem(Renderer& r, Vec2 center, float size) {
    const Pen p = pen(r, center, size);
    p.quad(0.0f, -1.0f, 0.74f, 0.0f, 0.0f, 1.0f, -0.74f, 0.0f, kGlim);
    p.tri(0.0f, -0.62f, -0.42f, 0.0f, 0.0f, 0.0f, kWhite.alpha(0.75f));
}

void drawLanternIcon(Renderer& r, Vec2 center, float size, float time) {
    const Pen p = pen(r, center, size);
    r.glow(center, p.s * 1.3f, kFire.alpha(0.45f));
    p.box(-0.52f, -0.34f, 1.04f, 1.14f, 0.2f, kBrass);
    p.box(-0.38f, -0.22f, 0.76f, 0.9f, 0.12f, kInk);
    p.tri(-0.66f, -0.3f, 0.66f, -0.3f, 0.0f, -0.92f, kBrass);
    p.box(-0.62f, 0.72f, 1.24f, 0.22f, 0.08f, kBrass);
    drawFlame(r, p.at(0.0f, 0.62f), p.s * 0.62f, time, kFire, kFireHot);
}

void drawChestIcon(Renderer& r, Vec2 center, float size) {
    const Pen p = pen(r, center, size);
    p.box(-0.9f, -0.6f, 1.8f, 0.8f, 0.34f, kWood);
    p.box(-0.82f, -0.05f, 1.64f, 0.72f, 0.14f, kWood);
    p.box(-0.9f, -0.1f, 1.8f, 0.2f, 0.0f, theme::kGold);
    p.dot(0.0f, 0.1f, 0.24f, theme::kGold);
}

void drawGuardianIcon(Renderer& r, Vec2 center, float size, float time) {
    const Pen p = pen(r, center, size);
    drawFlame(r, p.at(0.0f, 0.82f), p.s * 1.35f, time, kRed, kFireHot);
    for (float side : {-1.0f, 1.0f}) {
        p.dot(side * 0.2f, 0.34f, 0.12f, kInk);
        p.line(side * 0.42f, 0.02f, side * 0.08f, 0.2f, 0.12f, kInk);
    }
}

void drawPerkIcon(Renderer& r, Perk perk, Vec2 c, float size, float time) {
    const Pen p = pen(r, c, size);
    switch (perk) {
        case Perk::Blade:  // a sword mid swing
            r.arc(c, p.s * 0.8f, p.s * 0.16f, -0.15f, 1.9f, kFireHot, true);
            {
                const Vec2 blade[5] = {p.at(-0.4f, 0.12f), p.at(0.5f, -0.78f), p.at(0.88f, -0.88f),
                                       p.at(0.78f, -0.5f), p.at(-0.12f, 0.4f)};
                r.polygon(blade, 5, kSteel);
            }
            p.line(-0.24f, 0.24f, 0.7f, -0.7f, 0.07f, kSteelDark);
            p.line(-0.56f, -0.04f, 0.04f, 0.56f, 0.22f, theme::kGold);
            p.line(-0.3f, 0.3f, -0.66f, 0.66f, 0.22f, kWood);
            p.dot(-0.72f, 0.72f, 0.17f, theme::kGold);
            break;
        case Perk::Bolt:  // one fireball, flying
            p.fireball(0.36f, 0.0f, 0.52f);
            break;
        case Perk::Fireflies:  // glowing bugs going round you
            for (int i = 0; i < 8; ++i) {
                r.arc(c, p.s * 0.74f, p.s * 0.06f, i * kTau / 8, 0.4f, kBolt.alpha(0.45f), true);
            }
            p.you(0.0f, 0.06f, 0.84f, time);
            for (int i = 0; i < 3; ++i) {
                const Vec2 d = fromAngle(time * 2.0f + i * kTau / 3 - kPi * 0.17f) * 0.74f;
                p.firefly(d.x, d.y, 0.2f, time + i);
            }
            break;
        case Perk::Frost:  // a ring of ice
            r.ring(c, p.s * 0.9f, p.s * 0.13f, kFrost);
            p.flake(0.0f, 0.0f, 0.62f, 0.14f, kWhite);
            break;
        case Perk::Chain:  // lightning leaping from one enemy to the next
            p.quad(-0.02f, -0.95f, 0.5f, -0.95f, 0.14f, -0.14f, -0.4f, 0.14f, kBolt);
            p.quad(-0.4f, 0.14f, 0.14f, -0.14f, 0.46f, -0.14f, -0.04f, 0.14f, kBolt);
            p.tri(0.46f, -0.14f, -0.28f, 0.95f, -0.04f, 0.1f, kBolt);
            p.foe(-0.66f, -0.48f, 0.27f);
            p.foe(0.64f, 0.52f, 0.27f);
            break;
        case Perk::Bombs:  // a bomb with its fuse alight
            p.dot(-0.1f, 0.24f, 0.68f, kInk);
            p.dot(-0.1f, 0.24f, 0.6f, rgb(0x4A4466));
            p.dot(-0.32f, 0.02f, 0.16f, kWhite.alpha(0.8f));
            p.line(0.2f, -0.28f, 0.34f, -0.48f, 0.34f, kSteelDark);
            p.line(0.34f, -0.48f, 0.5f, -0.7f, 0.1f, kWax);
            p.line(0.5f, -0.7f, 0.64f, -0.68f, 0.1f, kWax);
            p.star(0.68f, -0.66f, 0.36f + 0.05f * std::sin(time * 14.0f), 0.15f, 8, time * 3.0f, kBolt);
            break;
        case Perk::Heart:  // one more heart
            p.heart(-0.1f, -0.08f, 1.72f, kRed);
            plusOne(p, 0.5f, 0.46f, 0.42f);
            break;
        case Perk::Might:  // a weight: stronger
            p.box(-0.86f, -0.12f, 1.72f, 0.24f, 0.1f, kSteelDark);
            for (float side : {-1.0f, 1.0f}) {
                p.box(side * 0.52f - 0.15f, -0.58f, 0.3f, 1.16f, 0.12f, kSteel);
                p.box(side * 0.82f - 0.12f, -0.36f, 0.24f, 0.72f, 0.1f, kSteelDark);
            }
            upBadge(p, 0.56f, 0.56f, 0.38f);
            break;
        case Perk::Haste:  // lots of shots: attacks come faster
            p.fireball(0.3f, -0.56f, 0.24f);
            p.fireball(0.68f, -0.02f, 0.24f);
            p.fireball(0.06f, 0.52f, 0.24f);
            upBadge(p, 0.56f, 0.58f, 0.36f);
            break;
        case Perk::Magnet:  // gems flying to a magnet
            r.arc(p.at(0.0f, 0.3f), p.s * 0.48f, p.s * 0.32f, 0.0f, kPi, kRed);
            for (float side : {-1.0f, 1.0f}) {
                p.box(side * 0.48f - 0.16f, -0.2f, 0.32f, 0.52f, 0.0f, kRed);
                p.box(side * 0.48f - 0.16f, -0.44f, 0.32f, 0.24f, 0.0f, kWax);
                drawGem(r, p.at(side * 0.62f, -0.76f), p.s * 0.42f);
            }
            drawGem(r, p.at(0.0f, -0.46f - 0.08f * std::sin(time * 5.0f)), p.s * 0.46f);
            break;
        case Perk::Swift:  // a running boot
            for (int i = 0; i < 3; ++i) p.line(-0.98f, -0.1f + i * 0.28f, -0.66f, -0.1f + i * 0.28f, 0.11f, kWhite);
            p.box(-0.46f, -0.7f, 0.56f, 1.1f, 0.14f, rgb(0x4FA7D9));
            p.box(-0.46f, 0.04f, 1.24f, 0.5f, 0.24f, rgb(0x4FA7D9));
            p.box(-0.52f, -0.78f, 0.68f, 0.24f, 0.1f, kWax);
            p.box(-0.5f, 0.46f, 1.32f, 0.2f, 0.08f, kWax);
            upBadge(p, 0.56f, -0.48f, 0.38f);
            break;
        case Perk::Kindle:  // the orange energy bars of the HUD, filling
            for (int i = 0; i < 3; ++i) {
                const float y = 0.42f - i * 0.5f;
                p.box(-0.82f, y, 1.34f, 0.38f, 0.19f, kWax);
                p.box(-0.76f, y + 0.06f, 1.22f, 0.26f, 0.13f, kInk);
                p.box(-0.76f, y + 0.06f, i < 2 ? 1.22f : 0.58f, 0.26f, 0.13f, kFire);
            }
            upBadge(p, 0.6f, -0.52f, 0.38f);
            break;
        case Perk::Mend:  // all the hearts, full
            p.heart(-0.54f, -0.36f, 0.86f, kRed);
            p.heart(0.54f, -0.36f, 0.86f, kRed);
            p.heart(0.0f, 0.3f, 1.34f, kInk);
            p.heart(0.0f, 0.28f, 1.16f, kRed);
            p.star(-0.6f, 0.56f, 0.24f, 0.07f, 4, -kPi * 0.5f, kWhite);
            p.star(0.64f, 0.44f, 0.3f, 0.08f, 4, -kPi * 0.5f, kWhite);
            break;
        case Perk::Count: break;
    }
}

void drawArtIcon(Renderer& r, Art art, Vec2 c, float size, float time) {
    const Pen p = pen(r, c, size);
    switch (art) {
        case Art::Mend:  // a heart being healed
            p.heart(0.0f, 0.0f, 1.9f, kRed);
            p.box(-0.14f, -0.5f, 0.28f, 0.88f, 0.06f, kWhite);
            p.box(-0.44f, -0.2f, 0.88f, 0.28f, 0.06f, kWhite);
            break;
        case Art::Flare:  // you, going bang
            p.star(0.0f, 0.0f, 1.04f, 0.66f, 10, 0.0f, kFire);
            p.star(0.0f, 0.0f, 0.8f, 0.52f, 10, kPi / 10, kFireHot);
            p.you(0.0f, 0.08f, 0.82f, time);
            break;
        case Art::Ward: {  // a shield
            static constexpr float kShape[6][2] = {{-0.82f, -0.68f}, {0.0f, -0.96f}, {0.82f, -0.68f},
                                                   {0.7f, 0.2f},     {0.0f, 0.98f},  {-0.7f, 0.2f}};
            Vec2 outer[6], inner[6];
            for (int i = 0; i < 6; ++i) {
                outer[i] = p.at(kShape[i][0], kShape[i][1]);
                inner[i] = p.at(kShape[i][0] * 0.74f, kShape[i][1] * 0.74f);
            }
            r.polygon(outer, 6, theme::kGold);
            r.polygon(inner, 6, rgb(0x4A5A9A));
            p.heart(0.0f, -0.04f, 0.72f, kWhite);
            break;
        }
        case Art::Hush:  // a stopwatch, paused
            p.box(-0.18f, -1.02f, 0.36f, 0.3f, 0.06f, kFrost);
            p.line(0.5f, -0.62f, 0.66f, -0.8f, 0.18f, kFrost);
            p.dot(0.0f, 0.08f, 0.88f, kFrost);
            p.dot(0.0f, 0.08f, 0.68f, rgb(0xF2FBFF));
            p.box(-0.32f, -0.3f, 0.22f, 0.76f, 0.07f, rgb(0x24508A));
            p.box(0.1f, -0.3f, 0.22f, 0.76f, 0.07f, rgb(0x24508A));
            break;
        case Art::Lance:  // you, firing a huge beam
            p.box(-0.5f, -0.18f, 1.34f, 0.62f, 0.14f, kFire);
            p.box(-0.5f, -0.08f, 1.34f, 0.42f, 0.1f, kFireHot);
            p.box(-0.5f, 0.04f, 1.34f, 0.18f, 0.08f, kWhite);
            p.star(0.76f, 0.13f, 0.5f, 0.24f, 8, 0.0f, kFireHot);
            p.star(0.76f, 0.13f, 0.28f, 0.13f, 8, kPi / 8, kWhite);
            p.you(-0.62f, 0.08f, 1.02f, time);
            break;
        case Art::Recall:  // you, leaping back to a lantern
            r.arc(p.at(-0.06f, 0.12f), p.s * 0.72f, p.s * 0.14f, kPi * 1.14f, kPi * 0.68f, kGlim, true);
            p.tri(0.68f, -0.04f, 0.3f, -0.36f, 0.82f, -0.52f, kGlim);
            drawLanternIcon(r, p.at(0.46f, 0.48f), p.s * 1.04f, time);
            p.you(-0.58f, 0.42f, 0.86f, time);
            break;
        case Art::Count: break;
    }
}

void drawAbilityIcon(Renderer& r, Ability ability, Vec2 c, float size, float time) {
    const Pen p = pen(r, c, size);
    switch (ability) {
        case kSlam:  // you, smashing down through rock
            p.quad(-0.9f, 0.4f, -0.14f, 0.4f, -0.3f, 0.94f, -0.9f, 0.86f, kStone);
            p.quad(0.14f, 0.42f, 0.9f, 0.4f, 0.9f, 0.86f, 0.34f, 0.94f, kStone);
            p.tri(-0.14f, 0.4f, 0.06f, 0.62f, -0.24f, 0.72f, kStoneDark);
            p.tri(0.14f, 0.42f, 0.34f, 0.94f, 0.0f, 0.86f, kStoneDark);
            p.arrow(-0.66f, -0.8f, -0.66f, 0.24f, 0.18f, kWhite);
            p.arrow(0.66f, -0.8f, 0.66f, 0.24f, 0.18f, kWhite);
            p.you(0.0f, -0.16f, 0.96f, time);
            break;
        case kDash:  // you, zooming through a purple wall
            p.box(-0.3f, -0.94f, 0.3f, 1.88f, 0.14f, kVeil);
            p.line(-0.15f, -0.82f, -0.15f, 0.82f, 0.08f, rgb(0xD9CBFF));
            p.line(-0.96f, -0.14f, 0.12f, -0.14f, 0.12f, kWhite);
            p.line(-0.8f, 0.14f, 0.1f, 0.14f, 0.12f, kWhite);
            p.line(-0.96f, 0.42f, 0.12f, 0.42f, 0.12f, kWhite);
            p.you(0.5f, 0.06f, 1.14f, time);
            break;
        case kWings:  // you with wings, going up twice
            for (float side : {-1.0f, 1.0f}) {
                p.tri(side * 0.2f, -0.08f, side * 1.0f, -0.62f, side * 0.86f, -0.06f, kWhite);
                p.tri(side * 0.2f, -0.08f, side * 0.86f, -0.06f, side * 0.68f, 0.22f, kWhite);
                p.tri(side * 0.2f, -0.08f, side * 0.68f, 0.22f, side * 0.22f, 0.26f, kWhite);
            }
            p.you(0.0f, -0.22f, 0.96f, time);
            for (int i = 0; i < 2; ++i) {
                const float y = 0.48f + i * 0.3f;
                p.line(-0.3f, y + 0.18f, 0.0f, y, 0.13f, kGlim);
                p.line(0.0f, y, 0.3f, y + 0.18f, 0.13f, kGlim);
            }
            break;
        case kClaws:  // you, climbing a wall
            p.box(0.34f, -0.96f, 0.6f, 1.92f, 0.08f, kStone);
            for (int i = 0; i < 4; ++i) p.box(0.34f, -0.58f + i * 0.44f, 0.6f, 0.07f, 0.0f, kStoneDark);
            p.arrow(-0.66f, 0.6f, -0.66f, -0.72f, 0.2f, kWhite);
            p.you(0.02f, 0.08f, 1.02f, time);
            break;
        case kGlide:  // you, drifting down under a moth's wing
            p.quad(-1.0f, -0.42f, -0.4f, -0.94f, 0.4f, -0.94f, 1.0f, -0.42f, rgb(0xCFE6F2));
            p.dot(-0.5f, -0.64f, 0.13f, rgb(0x3C5480));
            p.dot(0.5f, -0.64f, 0.13f, rgb(0x3C5480));
            p.line(-0.9f, -0.42f, -0.2f, 0.12f, 0.06f, kBrass);
            p.line(0.9f, -0.42f, 0.2f, 0.12f, 0.06f, kBrass);
            p.you(0.0f, 0.28f, 0.92f, time);
            p.line(-0.7f, 0.5f, -0.7f, 0.86f, 0.08f, kGlim);
            p.line(0.7f, 0.5f, 0.7f, 0.86f, 0.08f, kGlim);
            break;
    }
}

void drawLootIcon(Renderer& r, Loot loot, Vec2 c, float size, float time) {
    switch (loot) {
        case Loot::Perk: drawUpBadge(r, c, size * 0.4f); break;
        case Loot::Vigor: drawPerkIcon(r, Perk::Heart, c, size, time); break;
        case Loot::Slam: drawAbilityIcon(r, kSlam, c, size, time); break;
        case Loot::Dash: drawAbilityIcon(r, kDash, c, size, time); break;
        case Loot::Ward: drawArtIcon(r, Art::Ward, c, size, time); break;
        case Loot::Hush: drawArtIcon(r, Art::Hush, c, size, time); break;
        case Loot::Lance: drawArtIcon(r, Art::Lance, c, size, time); break;
        case Loot::Relic: {  // a keepsake, not yet known
            const Pen p = pen(r, c, size);
            p.star(0.0f, 0.0f, 0.9f, 0.42f, 6, time * 0.6f, rgb(0xFFD36B));
            p.dot(0.0f, 0.0f, 0.26f, kWhite);
            break;
        }
        case Loot::Wick: drawWickIcon(r, c, size, time); break;
    }
}

// A little lost flame.
void drawWickIcon(Renderer& r, Vec2 c, float size, float time) {
    const Pen p = pen(r, c, size);
    p.box(-0.34f, 0.12f, 0.68f, 0.66f, 0.2f, kWax);
    p.dot(-0.13f, 0.38f, 0.08f, kInk);
    p.dot(0.13f, 0.38f, 0.08f, kInk);
    drawFlame(r, p.at(0.0f, 0.14f), size * 0.34f, time, kFire, kFireHot);
}

void drawRelicIcon(Renderer& r, Relic relic, Vec2 c, float size, float time) {
    const Pen p = pen(r, c, size);
    switch (relic) {
        case Relic::Thorns:
            p.box(-0.8f, 0.2f, 1.6f, 0.42f, 0.16f, rgb(0x6B7A2C));
            for (int i = 0; i < 5; ++i) {
                const float x = -0.64f + i * 0.32f;
                p.tri(x - 0.17f, 0.26f, x, i % 2 ? -0.42f : -0.82f, x + 0.17f, 0.26f, rgb(0xA6C04A));
                p.dot(x, i % 2 ? -0.38f : -0.76f, 0.09f, rgb(0xFF5C74));
            }
            break;
        case Relic::Greed:
            p.dot(-0.3f, 0.3f, 0.46f, rgb(0x9BD35A));
            p.dot(0.14f, 0.42f, 0.34f, rgb(0x86BC48));
            p.dot(-0.42f, 0.16f, 0.09f, kInk);
            for (float x : {0.34f, 0.62f}) p.quad(x, -0.8f + x * 0.4f, x + 0.26f, -0.4f + x * 0.4f, x, x * 0.4f, x - 0.26f,
                                                  -0.4f + x * 0.4f, kGlim);
            break;
        case Relic::Ember:
            r.glow(c, size * 0.6f, rgb(0xFF7A45).alpha(0.7f));
            p.quad(-0.6f, 0.0f, 0.0f, -0.4f, 0.64f, 0.1f, 0.1f, 0.74f, rgb(0x4A2A20));
            p.line(-0.3f, 0.1f, 0.3f, 0.36f, 0.12f, kFireHot);
            drawFlame(r, p.at(0.0f, -0.1f), size * 0.36f, time, kFire, kFireHot);
            break;
        case Relic::Quick:
            p.tri(-0.95f, 0.72f, 0.1f, -0.42f, 0.42f, 0.06f, rgb(0x86E6FF));
            p.tri(-0.9f, 0.14f, 0.0f, -0.4f, 0.14f, -0.16f, rgb(0x9B7CFF));
            p.star(0.34f, -0.3f, 0.6f, 0.3f, 5, -kPi * 0.5f, kWhite);
            break;
        case Relic::Clover:
            p.line(0.0f, 0.1f, 0.22f, 0.9f, 0.13f, kGreen);
            for (int i = 0; i < 4; ++i) {
                const Vec2 d = fromAngle(i * kPi * 0.5f + kPi * 0.25f);
                p.dot(d.x * 0.38f, d.y * 0.38f - 0.08f, 0.34f, kGreen);
                p.dot(d.x * 0.44f, d.y * 0.44f - 0.08f, 0.12f, rgb(0xA6F0B0));
            }
            break;
        case Relic::Shell:
            p.dot(0.0f, 0.0f, 0.82f, rgb(0xC98A5A));
            p.dot(0.1f, 0.06f, 0.58f, rgb(0xE8B98A));
            p.dot(0.16f, 0.1f, 0.34f, rgb(0xC98A5A));
            p.dot(0.2f, 0.14f, 0.14f, rgb(0xFFE6C8));
            break;
        case Relic::Flame:
            p.line(-0.7f, 0.7f, 0.5f, -0.5f, 0.2f, kSteel);
            p.tri(0.36f, -0.64f, 0.86f, -0.86f, 0.64f, -0.36f, kSteel);
            p.line(-0.72f, 0.24f, -0.24f, 0.72f, 0.14f, kBrass);
            drawFlame(r, p.at(0.3f, -0.24f), size * 0.3f, time, kFire, kFireHot);
            break;
        case Relic::Spring:
            for (int i = 0; i < 4; ++i) p.line(-0.5f, 0.62f - i * 0.3f, 0.5f, 0.42f - i * 0.3f, 0.13f, kSteelDark);
            p.box(-0.64f, 0.66f, 1.28f, 0.24f, 0.08f, kBrass);
            p.arrow(0.0f, -0.2f, 0.0f, -0.96f, 0.16f, kGlim);
            break;
        case Relic::Quake:
            p.quad(-0.62f, -0.5f, 0.5f, -0.72f, 0.82f, 0.28f, -0.3f, 0.5f, kStone);
            p.line(0.0f, -0.6f, -0.16f, -0.1f, 0.07f, kInk);
            p.line(-0.16f, -0.1f, 0.2f, 0.4f, 0.07f, kInk);
            for (float side : {-1.0f, 1.0f}) p.line(side * 0.3f, 0.72f, side * 0.95f, 0.72f, 0.12f, kFireHot);
            break;
        case Relic::Count: break;
    }
}

void drawKeys(Renderer& r, Vec2 center, const char* keys, float size) {
    constexpr float kGap = 0.18f, kOr = 0.9f;
    float width = -kGap * size;
    for (const char* k = keys; *k; ++k) {
        if (*k != ' ') width += size * ((*k == '/' ? kOr : *k == 'O' ? 1.3f : 1.0f) + kGap);
    }
    float x = center.x - width * 0.5f;
    for (const char* k = keys; *k; ++k) {
        if (*k == ' ') continue;
        const float w = size * (*k == '/' ? kOr : *k == 'O' ? 1.3f : 1.0f);
        const Vec2 m{x + w * 0.5f, center.y};
        x += w + size * kGap;
        if (*k == '/') {
            r.text(TextStyle::Caption, "or", m.x, m.y, theme::kTextDim, Align::Center);
            continue;
        }
        const float round = size * 0.22f;
        r.roundRect({m.x - w * 0.5f, m.y - size * 0.5f + 4.0f, w, size}, round, kInk);
        r.roundRect({m.x - w * 0.5f, m.y - size * 0.5f, w, size}, round, kWax);
        if (*k == '<' || *k == '>' || *k == '^' || *k == 'v') {
            const float angle = *k == '<' ? kPi : *k == '>' ? 0.0f : *k == '^' ? -kPi * 0.5f : kPi * 0.5f;
            const Vec2 d = fromAngle(angle) * (size * 0.28f), n{-d.y, d.x};
            const Vec2 tri[3] = {m + d, m - d * 0.7f + n, m - d * 0.7f - n};
            r.polygon(tri, 3, kInk);
        } else {
            const char one[2] = {*k, '\0'};
            r.text(size < 48.0f ? TextStyle::Caption : TextStyle::Label, *k == 'O' ? "OK" : one, m.x, m.y, kInk,
                   Align::Center);
        }
    }
}

}  // namespace ember
