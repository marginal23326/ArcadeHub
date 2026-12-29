#include "games/emberdeep/ember_art.h"
#include "games/emberdeep/ember_icons.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace ember {
namespace {

constexpr float T = kTile;
constexpr Color kWax = rgb(0xFFF0D2);
constexpr Color kWaxShade = rgb(0xE2C79C);
constexpr Color kInk = rgb(0x1A1420);
constexpr Color kFire = rgb(0xFF7A45);
constexpr Color kFireHot = rgb(0xFFD36B);
constexpr Color kGlim = rgb(0x8FF3E0);
constexpr Color kThreat = rgb(0xFF5C74);
constexpr Color kWhite = rgb(0xFFFFFF);

const Biome kBiomes[World::kRegions + 1] = {
    {"Mosswood Hollows", rgb(0x153A34), rgb(0x22544A), rgb(0x13271E), rgb(0x081410), rgb(0x78C24C),
     rgb(0xB5EE7A), rgb(0x2B4A2E), rgb(0x050C0A), rgb(0x1C4527), rgb(0x3D8A3C), rgb(0xA6E05C),
     rgb(0xF3ECFF), rgb(0xFF93C0), rgb(0x7DF5C8), rgb(0x2F6A55), rgb(0xC8FFB0)},
    {"Crystal Veins", rgb(0x131C42), rgb(0x263670), rgb(0x191F47), rgb(0x0C1028), rgb(0x7F9BFF),
     rgb(0x86E6FF), rgb(0x333E7C), rgb(0x060817), rgb(0x222C62), rgb(0x4A66C4), rgb(0xA8E6FF),
     rgb(0x86E6FF), rgb(0xD59CFF), rgb(0x6FD8FF), rgb(0x2C3F80), rgb(0x9FC8FF)},
    {"Ember Forge", rgb(0x2A1211), rgb(0x55231A), rgb(0x22110E), rgb(0x140807), rgb(0xD0622C),
     rgb(0xFFC15A), rgb(0x4A2A20), rgb(0x0B0403), rgb(0x2E1611), rgb(0x6E3424), rgb(0xFF9A3C),
     rgb(0xFFD36B), rgb(0xFF6A2A), rgb(0xFF7A30), rgb(0x7A2C14), rgb(0xFF9A50)},
    {"The Cold Heart", rgb(0x180A28), rgb(0x34174E), rgb(0x1B0F2E), rgb(0x0F081C), rgb(0xA653D6),
     rgb(0xF0A6FF), rgb(0x3A2158), rgb(0x07030E), rgb(0x2C1140), rgb(0x672886), rgb(0xD77BFF),
     rgb(0xF0A6FF), rgb(0xFF5C9A), rgb(0xC86BFF), rgb(0x3E1858), rgb(0xD890FF)},
};

void triangle(Renderer& r, Vec2 a, Vec2 b, Vec2 c, Color color) {
    const Vec2 points[3] = {a, b, c};
    r.polygon(points, 3, color);
}

void eyes(Renderer& r, Vec2 at, float gap, float size, float look, Color color) {
    r.ellipse({at.x - gap + look, at.y}, size, size * 1.25f, color);
    r.ellipse({at.x + gap + look, at.y}, size, size * 1.25f, color);
}

}  // namespace

const Biome& biome(int region) { return kBiomes[std::max(0, std::min(region, World::kRegions))]; }

// --- Scenery -------------------------------------------------------------------

void drawFlame(Renderer& r, Vec2 base, float size, float time, Color outer, Color inner) {
    const float sway = std::sin(time * 9.0f + base.x * 0.05f) * size * 0.16f;
    const float tall = size * (1.0f + 0.1f * std::sin(time * 13.0f + base.y));
    const Vec2 tip{base.x + sway, base.y - tall * 1.35f};
    r.ellipse({base.x, base.y - tall * 0.42f}, size * 0.46f, size * 0.44f, outer);
    triangle(r, {base.x - size * 0.43f, base.y - tall * 0.56f}, tip,
             {base.x + size * 0.43f, base.y - tall * 0.56f}, outer);
    r.ellipse({base.x, base.y - tall * 0.34f}, size * 0.25f, size * 0.3f, inner);
    triangle(r, {base.x - size * 0.23f, base.y - tall * 0.42f}, {base.x + sway * 0.6f, base.y - tall * 0.86f},
             {base.x + size * 0.23f, base.y - tall * 0.42f}, inner);
}

void drawHeart(Renderer& r, Vec2 c, float size, Color color) {
    const float s = size * 0.5f;
    r.ellipse({c.x - s * 0.45f, c.y - s * 0.25f}, s * 0.55f, s * 0.55f, color);
    r.ellipse({c.x + s * 0.45f, c.y - s * 0.25f}, s * 0.55f, s * 0.55f, color);
    triangle(r, {c.x - s * 0.97f, c.y - s * 0.06f}, {c.x + s * 0.97f, c.y - s * 0.06f},
             {c.x, c.y + s * 0.95f}, color);
}

void drawFeatures(Renderer& r, const EmberGame& game, Vec2 camera, float time) {
    const World& world = game.world();
    const float x0 = camera.x - 4.0f, y0 = camera.y - 4.0f;
    const float x1 = camera.x + Renderer::kWidth / T + 4.0f, y1 = camera.y + Renderer::kHeight / T + 4.0f;
    auto visible = [&](float x, float y) { return x > x0 && x < x1 && y > y0 && y < y1; };

    for (int i = 0; i < static_cast<int>(world.vents().size()); ++i) {
        const Vent& v = world.vents()[i];
        if (!visible(v.x, v.y)) continue;
        const float x = (v.x + 0.5f) * T, floor = (v.y + 1.0f) * T;
        const bool ready = game.ventWait(i) <= 0.0f;
        switch (v.kind) {
            case VentKind::Spore: {
                const float swell = ready ? 1.0f + 0.07f * std::sin(time * 3.0f + i) : 0.62f;
                r.light({x, floor - 20.0f}, 52.0f, 40.0f, rgb(0xD8FF5A).alpha(ready ? 0.3f : 0.08f));
                r.ellipse({x - 17.0f, floor - 9.0f}, 13.0f, 11.0f, rgb(0x5E7D2A));
                r.ellipse({x + 17.0f, floor - 8.0f}, 11.0f, 9.0f, rgb(0x5E7D2A));
                r.ellipse({x, floor - 20.0f * swell}, 21.0f * swell, 22.0f * swell, rgb(0xC9D94A));
                r.ellipse({x - 7.0f, floor - 27.0f * swell}, 5.0f, 5.0f, rgb(0xFF5C74));
                r.ellipse({x + 8.0f, floor - 20.0f * swell}, 4.0f, 4.0f, rgb(0xFF5C74));
                r.ellipse({x - 2.0f, floor - 11.0f * swell}, 3.0f, 3.0f, rgb(0xFF5C74));
                break;
            }
            case VentKind::Shard: {
                if (!ready) break;  // fallen; it grows back
                const float top = v.y * T;
                // While it trembles, the hazard draws it instead.
                r.light({x, top + 26.0f}, 36.0f, 36.0f, rgb(0xC8D4FF).alpha(0.3f + 0.15f * std::sin(time * 4.0f + i)));
                r.quad({x - 12.0f, top}, {x + 12.0f, top}, {x + 4.0f, top + 35.0f}, {x, top + 57.0f}, rgb(0xF2F6FF));
                r.quad({x - 12.0f, top}, {x, top - 4.0f}, {x, top + 57.0f}, {x - 4.0f, top + 35.0f}, rgb(0x8FA8FF));
                break;
            }
            case VentKind::Geyser: {
                const float ember = 0.5f + 0.5f * std::sin(time * 4.0f + i);
                r.light({x, floor - 6.0f}, 48.0f, 22.0f, kFire.alpha(0.35f + 0.2f * ember));
                r.ellipse({x, floor - 2.0f}, 27.0f, 8.0f, rgb(0x1A0C08));
                r.ellipse({x, floor - 3.0f}, 17.0f, 4.0f, mix(kFire, kFireHot, ember));
                triangle(r, {x - 34.0f, floor}, {x - 24.0f, floor - 13.0f}, {x - 14.0f, floor}, rgb(0x4A2A20));
                triangle(r, {x + 14.0f, floor}, {x + 25.0f, floor - 11.0f}, {x + 34.0f, floor}, rgb(0x4A2A20));
                break;
            }
        }
    }

    for (int i = 0; i < static_cast<int>(world.lanterns().size()); ++i) {
        const Lantern& l = world.lanterns()[i];
        if (!visible(l.x, l.y)) continue;
        const Vec2 foot{(l.x + 0.5f) * T, (l.y + 1.0f) * T};
        const Vec2 lamp{foot.x, foot.y - 78.0f};
        const bool lit = game.lanternLit(i);
        if (lit) r.glow(lamp, 190.0f, kFire.alpha(0.3f + 0.05f * std::sin(time * 5.0f)));
        r.line({foot.x, foot.y - 3.0f}, {foot.x, foot.y - 56.0f}, 9.0f, rgb(0x6B5B45));
        r.roundRect({foot.x - 22.0f, foot.y - 10.0f, 44.0f, 10.0f}, 5.0f, rgb(0x8C7A5A));
        r.roundRect({lamp.x - 24.0f, lamp.y - 26.0f, 48.0f, 50.0f}, 10.0f, kInk);
        r.roundRectOutline({lamp.x - 24.0f, lamp.y - 26.0f, 48.0f, 50.0f}, 10.0f, 5.0f, rgb(0xC2A86F));
        triangle(r, {lamp.x - 30.0f, lamp.y - 24.0f}, {lamp.x + 30.0f, lamp.y - 24.0f},
                 {lamp.x, lamp.y - 46.0f}, rgb(0xC2A86F));
        if (lit) drawFlame(r, {lamp.x, lamp.y + 17.0f}, 30.0f, time, kFire, kFireHot);
    }

    for (int i = 0; i < static_cast<int>(world.chests().size()); ++i) {
        const Chest& c = world.chests()[i];
        if (!visible(c.x, c.y)) continue;
        const Vec2 foot{(c.x + 0.5f) * T, (c.y + 1.0f) * T};
        const bool open = game.chestOpen(i);
        const bool power = c.loot != Loot::Perk && c.loot != Loot::Vigor;
        const Color trim = c.loot == Loot::Slam || c.loot == Loot::Dash ? kGlim
                           : c.loot == Loot::Ward                      ? artColor(Art::Ward)
                           : c.loot == Loot::Hush                      ? artColor(Art::Hush)
                           : c.loot == Loot::Lance                     ? artColor(Art::Lance)
                           : c.loot == Loot::Vigor                     ? kThreat
                                                                       : theme::kGold;
        if (!open) r.glow({foot.x, foot.y - 30.0f}, power ? 170.0f : 90.0f, trim.alpha(power ? 0.4f : 0.25f));
        const float bob = std::sin(time * 2.5f + i) * 6.0f;
        if (power) {  // a shrine: what it teaches floats over a plinth
            r.roundRect({foot.x - 38.0f, foot.y - 22.0f, 76.0f, 22.0f}, 6.0f, rgb(0x5B6478));
            if (!open) {
                const Vec2 at{foot.x, foot.y - 80.0f + bob};
                r.ellipse(at, 44.0f, 44.0f, trim);
                r.ellipse(at, 39.0f, 39.0f, kInk);
                drawLootIcon(r, c.loot, at, 60.0f, time);
            }
            continue;
        }
        const Color wood = open ? rgb(0x4A3A30) : rgb(0x8A5A3C);
        r.roundRect({foot.x - 28.0f, foot.y - 30.0f, 56.0f, 30.0f}, 7.0f, wood);
        if (open) {
            r.roundRect({foot.x - 30.0f, foot.y - 58.0f, 60.0f, 14.0f}, 6.0f, wood);
        } else {
            r.roundRect({foot.x - 30.0f, foot.y - 48.0f, 60.0f, 20.0f}, 10.0f, wood);
            r.rect({foot.x - 30.0f, foot.y - 32.0f, 60.0f, 6.0f}, trim);
            r.ellipse({foot.x, foot.y - 26.0f}, 8.0f, 9.0f, trim);
            // A heart or an upgrade arrow says what waits inside.
            drawLootIcon(r, c.loot, {foot.x, foot.y - 78.0f + bob}, c.loot == Loot::Vigor ? 48.0f : 40.0f, time);
        }
    }

    // An arrow over the lantern at hand when there are gems enough to upgrade.
    if (game.atLantern() && game.glim() >= game.kindleCost()) {
        for (const Lantern& l : world.lanterns()) {
            if (std::fabs(l.x + 0.5f - game.hero().position.x) > 2.0f ||
                std::fabs(l.y + 1.0f - game.hero().position.y) > 1.5f) {
                continue;
            }
            drawUpBadge(r, {(l.x + 0.5f) * T, (l.y + 1.0f) * T - 156.0f + std::sin(time * 5.0f) * 7.0f}, 24.0f);
            break;
        }
    }

    const Shade& shade = game.shade();
    if (shade.glim > 0 && visible(shade.position.x, shade.position.y)) {
        const Vec2 at = px(shade.position) + Vec2{0.0f, -34.0f + std::sin(time * 2.2f) * 8.0f};
        r.glow(at, 110.0f, kGlim.alpha(0.4f));
        drawFlame(r, {at.x, at.y + 24.0f}, 42.0f, time * 0.6f, rgb(0x6F8FA8).alpha(0.85f), kGlim.alpha(0.9f));
        eyes(r, {at.x, at.y + 8.0f}, 7.0f, 4.0f, 0.0f, kInk);
        char text[16];
        std::snprintf(text, sizeof(text), "%d", shade.glim);
        drawGem(r, {at.x - 26.0f, at.y - 52.0f}, 24.0f);
        r.text(TextStyle::Caption, text, at.x - 8.0f, at.y - 52.0f, kGlim);
    }
}

// --- The hero ------------------------------------------------------------------

void drawHero(Renderer& r, Vec2 feet, const HeroPose& pose, float time) {
    constexpr Color kOutline = rgb(0x3A2230);
    constexpr Color kRim = rgb(0xFFFBF0);
    constexpr Color kScarfShade = rgb(0xD9512F);
    constexpr Color kShoe = rgb(0x9A4E3C);
    constexpr Color kCheek = rgb(0xFF7F93);

    r.push();
    r.fade(pose.opacity);
    const float f = static_cast<float>(pose.facing);
    const float squash = clampf(pose.squash, -0.3f, 0.35f);
    const float w = 42.0f * (1.0f + squash * 0.7f);
    const float h = 45.0f * (1.0f - squash * 0.7f);
    const bool walking = pose.grounded && std::fabs(std::sin(pose.run)) > 0.01f;
    // Standing still, it breathes.
    const float breath = pose.grounded && !walking ? std::sin(time * 2.6f) * 0.9f : 0.0f;
    const float bob = pose.grounded ? std::fabs(std::sin(pose.run)) * 4.0f : 0.0f;
    const float bottom = feet.y - 7.0f - bob;
    const float top = bottom - h - breath;
    const float cx = feet.x + pose.lean;
    const Rect body{cx - w * 0.5f, top, w, bottom - top};
    const float flame = pose.flare ? 33.0f : 26.0f;

    if (pose.ghost) {
        r.roundRect(body, 18.0f, kWax);
        drawFlame(r, {cx, top - 2.0f}, flame, time, kFire, kFireHot);
        r.pop();
        return;
    }

    // Little shoes.
    const float stride = pose.grounded ? std::sin(pose.run) * 9.0f : 4.0f * f;
    for (float side : {-1.0f, 1.0f}) {
        const Vec2 foot{feet.x + side * (10.0f - stride), feet.y - (pose.grounded ? 5.0f : 3.0f)};
        r.ellipse(foot, 11.0f, 8.0f, kOutline);
        r.ellipse(foot, 8.5f, 5.5f, kShoe);
        r.ellipse({foot.x + f * 2.0f, foot.y - 2.0f}, 3.5f, 1.8f, kWhite.alpha(0.45f));
    }

    // Scarf tails, streaming out from behind.
    const float flutter = std::sin(time * 11.0f) * (pose.grounded ? 2.5f : 5.0f);
    const float lift = pose.grounded ? 0.0f : clampf(pose.rise, -12.0f, 12.0f) * 0.9f;
    const Vec2 knot{cx - f * w * 0.46f, bottom - 8.0f};
    const float reach = walking || pose.dashing || !pose.grounded ? 30.0f : 22.0f;
    for (int i = 0; i < 2; ++i) {
        const float sway = i ? -flutter : flutter;
        const Vec2 end{knot.x - f * (reach - i * 6.0f), knot.y + 1.0f + i * 9.0f + sway + lift};
        triangle(r, {knot.x, knot.y - 8.0f}, {knot.x, knot.y + 8.0f}, {end.x - f * 3.5f, end.y}, kOutline);
        triangle(r, {knot.x, knot.y - 5.0f}, {knot.x, knot.y + 5.0f}, end, i ? kScarfShade : kFire);
    }

    // The candle: outline first, then wax over it.
    r.roundRect(body.inset(-3.0f), 20.0f, kOutline);
    r.ellipse({cx, bottom - 5.0f}, w * 0.55f + 3.0f, 9.0f, kOutline);
    r.ellipse({cx, bottom - 5.0f}, w * 0.55f, 6.5f, kWax);  // wax pooling at the foot
    r.roundRect(body, 18.0f, kWax);
    const float back = cx - f * (w * 0.5f - 4.0f);
    r.roundRect({back - 4.0f, top + 10.0f, 8.0f, h - 18.0f}, 4.0f, kWaxShade.alpha(0.8f));
    r.roundRect({cx + f * (w * 0.5f - 6.0f) - 2.0f, top + 13.0f, 4.0f, 8.0f}, 2.0f, kWhite.alpha(0.85f));

    // The melted rim, with drips running over the edge.
    r.ellipse({cx, top + 3.0f}, w * 0.5f, 7.0f, kRim);
    r.roundRect({cx - f * w * 0.36f - 4.5f, top + 3.0f, 9.0f, 17.0f}, 4.5f, kRim);
    r.roundRect({cx - f * w * 0.12f - 3.5f, top + 3.0f, 7.0f, 9.0f}, 3.5f, kRim);
    r.roundRect({cx + f * w * 0.36f - 3.5f, top + 3.0f, 7.0f, 11.0f}, 3.5f, kRim);
    r.ellipse({cx, top + 2.0f}, w * 0.27f, 3.5f, kWaxShade);

    // Face: big shining eyes, rosy cheeks and a small mouth.
    const float eyeY = top + h * 0.44f;
    const float faceX = cx + f * 4.0f;
    const bool blink = std::fmod(time, 3.3f) < 0.13f;
    for (float side : {-1.0f, 1.0f}) {
        const Vec2 eye{faceX + side * 8.5f, eyeY};
        if (pose.content) {  // ^ ^
            r.line({eye.x - 4.5f, eye.y + 2.0f}, {eye.x, eye.y - 3.0f}, 2.8f, kInk);
            r.line({eye.x, eye.y - 3.0f}, {eye.x + 4.5f, eye.y + 2.0f}, 2.8f, kInk);
        } else if (pose.hurt) {  // > <
            r.line({eye.x + side * 4.0f, eye.y - 4.0f}, {eye.x - side * 3.0f, eye.y}, 2.8f, kInk);
            r.line({eye.x - side * 3.0f, eye.y}, {eye.x + side * 4.0f, eye.y + 4.0f}, 2.8f, kInk);
        } else if (blink) {
            r.line({eye.x - 4.0f, eye.y + 1.0f}, {eye.x + 4.0f, eye.y + 1.0f}, 2.8f, kInk);
        } else {
            r.ellipse(eye, 5.4f, 6.8f, kInk);
            r.ellipse({eye.x + f * 1.5f, eye.y - 2.5f}, 2.4f, 2.6f, kWhite);
            r.ellipse({eye.x - f * 1.8f, eye.y + 2.8f}, 1.2f, 1.2f, kWhite.alpha(0.85f));
        }
        r.ellipse({faceX + side * w * 0.29f, eyeY + 8.0f}, 4.4f, 2.8f, kCheek.alpha(0.7f));
    }
    const Vec2 mouth{faceX, eyeY + 8.0f};
    if (pose.hurt || (!pose.grounded && !pose.dashing)) {  // "o!"
        const float open = pose.hurt || pose.rise > 6.0f ? 3.6f : 2.7f;
        r.ellipse(mouth, open, open + 0.6f, kInk);
        r.ellipse({mouth.x, mouth.y + open * 0.45f}, open * 0.6f, open * 0.45f, kCheek);
    } else {
        r.arc({mouth.x, mouth.y - 2.0f}, 3.6f, 2.2f, 0.45f, kPi - 0.9f, kInk, true);
    }

    // The scarf wrapped round, with its knot.
    r.roundRect({cx - w * 0.5f - 4.0f, bottom - 12.5f, w + 8.0f, 11.0f}, 5.5f, kOutline);
    r.roundRect({cx - w * 0.5f - 2.0f, bottom - 10.5f, w + 4.0f, 7.0f}, 3.5f, kFire);
    r.rect({cx - w * 0.5f + 2.0f, bottom - 6.0f, w - 4.0f, 2.0f}, kScarfShade);
    r.ellipse(knot, 6.5f, 6.5f, kOutline);
    r.ellipse(knot, 4.5f, 4.5f, kFire);

    // Stubby hands: swinging when walking, flung up in the air.
    for (float side : {-1.0f, 1.0f}) {
        const float swing = walking ? std::sin(pose.run) * 4.0f * side : 0.0f;
        const Vec2 hand{cx + side * (w * 0.5f + (pose.grounded ? 1.0f : 5.0f) + swing * 0.6f),
                        pose.grounded ? bottom - 12.0f : bottom - 22.0f + lift * 0.35f};
        r.ellipse(hand, 7.0f, 6.5f, kOutline);
        r.ellipse(hand, 4.8f, 4.3f, kWax);
    }

    // Wick, flame and the odd rising spark.
    r.line({cx, top + 2.0f}, {cx, top - 5.0f}, 3.5f, kInk);
    r.glow({cx, top - 16.0f}, flame * 1.1f, kFireHot.alpha(0.4f));
    drawFlame(r, {cx, top - 3.0f}, flame, time, kFire, kFireHot);
    for (int i = 0; i < 2; ++i) {
        const float t = std::fmod(time * 0.8f + i * 0.5f, 1.0f);
        const Vec2 spark{cx + std::sin(time * 3.0f + i * 2.5f) * 9.0f - f * t * 6.0f, top - flame - t * 20.0f};
        r.ellipse(spark, 2.6f * (1.0f - t), 2.6f * (1.0f - t), kFireHot);
    }
    r.pop();
}

// --- Creatures -------------------------------------------------------------------

void drawFoe(Renderer& r, const Enemy& e, int region, float time) {
    const Vec2 c = px(e.position);
    const float w = e.halfW() * T, h = e.halfH() * T;
    const int f = e.facing;
    static const Color kSkins[4] = {rgb(0xD9A441), rgb(0x8C7BE8), rgb(0xD9604C), rgb(0xA04FC4)};
    Color skin = kSkins[std::max(0, std::min(region, 3))];
    if (e.slow > 0.0f) skin = mix(skin, rgb(0x9FE3FF), 0.55f);
    if (e.flash > 0.0f) skin = mix(skin, kWhite, 0.8f);
    const Color dark = mix(skin, kInk, 0.55f);
    const Color eye = rgb(0xFFF2B0);
    if (e.elite) {
        r.glow(c, w * 2.6f, theme::kGold.alpha(0.3f));
        triangle(r, {c.x - 16.0f, c.y - h - 4.0f}, {c.x - 8.0f, c.y - h - 24.0f}, {c.x, c.y - h - 6.0f}, theme::kGold);
        triangle(r, {c.x, c.y - h - 6.0f}, {c.x + 8.0f, c.y - h - 24.0f}, {c.x + 16.0f, c.y - h - 4.0f}, theme::kGold);
    }

    switch (e.foe) {
        case Foe::Crawler: {
            const float step = std::sin(time * 12.0f + e.index * 3.0f) * 6.0f;
            for (float lx : {-0.6f, 0.0f, 0.6f}) {
                r.line({c.x + lx * w, c.y + h * 0.3f}, {c.x + lx * w * 1.25f + step, c.y + h - 2.0f}, 5.0f, dark);
            }
            r.ellipse({c.x, c.y + 2.0f}, w, h * 0.85f, skin);
            r.ellipse({c.x - f * w * 0.2f, c.y - h * 0.18f}, w * 0.62f, h * 0.45f, dark);
            eyes(r, {c.x + f * w * 0.62f, c.y}, 6.0f, 4.0f, 0.0f, eye);
            break;
        }
        case Foe::Hopper: {
            const float stretch = e.grounded ? 0.0f : clampf(-e.velocity.y * 0.012f, -0.2f, 0.2f);
            r.ellipse({c.x, c.y}, w * (1.0f - stretch), h * (1.0f + stretch), skin);
            r.ellipse({c.x - w * 0.55f, c.y + h * 0.75f}, w * 0.34f, h * 0.24f, dark);
            r.ellipse({c.x + w * 0.55f, c.y + h * 0.75f}, w * 0.34f, h * 0.24f, dark);
            triangle(r, {c.x - w * 0.6f, c.y - h * 0.6f}, {c.x - w * 0.75f, c.y - h * 1.35f}, {c.x - w * 0.15f, c.y - h * 0.9f}, dark);
            triangle(r, {c.x + w * 0.6f, c.y - h * 0.6f}, {c.x + w * 0.75f, c.y - h * 1.35f}, {c.x + w * 0.15f, c.y - h * 0.9f}, dark);
            eyes(r, {c.x + f * 6.0f, c.y - 4.0f}, 9.0f, 5.0f, 0.0f, eye);
            break;
        }
        case Foe::Flyer: {
            const float flap = std::sin(time * 16.0f + e.index * 2.0f) * h * 1.2f;
            triangle(r, {c.x - w * 0.3f, c.y - 4.0f}, {c.x - w * 2.0f, c.y - flap}, {c.x - w * 0.6f, c.y + h * 0.7f}, dark);
            triangle(r, {c.x + w * 0.3f, c.y - 4.0f}, {c.x + w * 2.0f, c.y - flap}, {c.x + w * 0.6f, c.y + h * 0.7f}, dark);
            r.ellipse(c, w * 0.72f, h, skin);
            eyes(r, {c.x + f * 4.0f, c.y - 3.0f}, 7.0f, 4.0f, 0.0f, eye);
            break;
        }
        case Foe::Spitter: {
            const float ready = saturate(1.0f - e.timer * 1.6f);
            r.roundRect({c.x - 8.0f, c.y, 16.0f, h}, 6.0f, dark);
            r.ellipse({c.x - w * 0.5f, c.y + h - 6.0f}, w * 0.55f, 8.0f, dark);
            r.ellipse({c.x + w * 0.5f, c.y + h - 6.0f}, w * 0.55f, 8.0f, dark);
            r.ellipse({c.x, c.y - h * 0.3f}, w * (1.0f + 0.15f * ready), h * 0.72f, skin);
            r.ellipse({c.x + f * w * 0.62f, c.y - h * 0.22f}, 9.0f + 7.0f * ready, 9.0f + 7.0f * ready, kInk);
            eyes(r, {c.x + f * 6.0f, c.y - h * 0.62f}, 9.0f, 4.0f, 0.0f, eye);
            break;
        }
        case Foe::Charger: {
            const bool angry = e.state == 1 || e.state == 2;
            const float shake = e.state == 1 ? std::sin(time * 60.0f) * 4.0f : 0.0f;
            const Vec2 b{c.x + shake, c.y};
            r.roundRect({b.x - w, b.y - h * 0.85f, w * 2.0f, h * 1.6f}, 20.0f, skin);
            r.roundRect({b.x - w * 0.8f, b.y - h, w * 1.6f, h * 0.6f}, 14.0f, dark);
            r.roundRect({b.x - w * 0.75f, b.y + h * 0.55f, 16.0f, h * 0.45f}, 4.0f, dark);
            r.roundRect({b.x + w * 0.75f - 16.0f, b.y + h * 0.55f, 16.0f, h * 0.45f}, 4.0f, dark);
            triangle(r, {b.x + f * w * 0.75f, b.y - 2.0f}, {b.x + f * w * 1.5f, b.y - h * 0.55f}, {b.x + f * w * 0.95f, b.y + h * 0.35f}, kWax);
            eyes(r, {b.x + f * w * 0.45f, b.y - 6.0f}, 9.0f, 4.5f, 0.0f, angry ? kThreat : eye);
            if (e.state == 3) {
                for (int i = 0; i < 3; ++i) {
                    r.ellipse(b + fromAngle(time * 6.0f + i * kTau / 3.0f) * 26.0f + Vec2{0.0f, -h - 14.0f}, 5.0f, 5.0f, theme::kGold);
                }
            }
            break;
        }
        case Foe::Wisp: {
            const float pulse = 1.0f + 0.12f * std::sin(time * 6.0f + e.chunk);
            const Color glow = e.flash > 0.0f ? kWhite : rgb(0x8FD8FF);
            r.glow(c, w * 3.0f, glow.alpha(0.45f));
            r.ellipse(c, w * 0.85f * pulse, h * 0.85f * pulse, glow.alpha(0.85f));
            for (int i = 1; i <= 3; ++i) {
                const Vec2 back = c - e.velocity * (i * 5.0f);
                r.ellipse(back, w * 0.5f / i + 4.0f, h * 0.5f / i + 4.0f, glow.alpha(0.3f));
            }
            eyes(r, c, 7.0f, 4.5f, f * 3.0f, kInk);
            break;
        }
        case Foe::Count: break;
    }
    if (e.hp < e.maxHp && (e.elite || e.foe == Foe::Charger)) {
        const float y = c.y - h - (e.elite ? 34.0f : 16.0f);
        r.rect({c.x - 30.0f, y, 60.0f, 6.0f}, kInk);
        r.rect({c.x - 30.0f, y, 60.0f * saturate(e.hp / e.maxHp), 6.0f}, kThreat);
    }
}

// --- Guardians ------------------------------------------------------------------

// --- Attacks ---------------------------------------------------------------------

namespace {

// Chevrons pointing in from the side an attack is about to come from.
void incoming(Renderer& r, Vec2 from, float dir, float warn, float time) {
    r.glow(from, 130.0f, kThreat.alpha(0.25f + 0.3f * warn));
    for (int i = 0; i < 3; ++i) {
        const float wave = 0.5f + 0.5f * std::sin(time * 12.0f - i * 1.5f);
        const float x = from.x + dir * (i * 34.0f);
        const Color color = theme::kGold.alpha(0.3f + 0.7f * wave);
        r.line({x - dir * 14.0f, from.y - 26.0f}, {x + dir * 12.0f, from.y}, 10.0f, color);
        r.line({x + dir * 12.0f, from.y}, {x - dir * 14.0f, from.y + 26.0f}, 10.0f, color);
    }
}

}  // namespace

void drawHazard(Renderer& r, const Hazard& h, float time) {
    if (!h.alive) return;
    const Vec2 p = px(h.position);
    const float size = h.size * T;
    const bool active = h.active();
    const float warn = h.warn > 0.0f ? saturate(h.age / h.warn) : 1.0f;
    const float blink = 0.55f + 0.45f * std::sin(time * 22.0f);
    const float ending = saturate((h.warn + h.life - h.age) * 6.0f);

    switch (h.kind) {
        case HazardKind::Spore:
            if (!active) {  // the pod's reach, marked before it bursts
                r.ring(p, size * (0.55f + 0.45f * warn), 4.0f, kThreat.alpha(0.25f + 0.5f * blink * warn));
            } else {
                const float t = saturate((h.age - h.warn) / h.life);
                r.light(p, size * 1.5f, size * 1.5f, rgb(0xB8F060).alpha(0.6f * (1.0f - t)));
                for (int i = 0; i < 11; ++i) {
                    const Vec2 at = p + fromAngle(i * 2.4f) * (size * (0.25f + 0.75f * easeOutCubic(t)) * (0.6f + 0.1f * (i % 5)));
                    const float blob = (22.0f - (i % 3) * 5.0f) * (1.0f - t * 0.5f);
                    r.ellipse(at, blob, blob, rgb(i % 2 ? 0xC6E85A : 0x8BBF3C).alpha(0.85f * (1.0f - t * t)));
                }
            }
            break;
        case HazardKind::Geyser:
            if (!active) {
                r.light({p.x, p.y - 8.0f}, 46.0f, 20.0f + 60.0f * warn, kFire.alpha(0.3f + 0.4f * blink * warn));
                for (int i = 0; i < 4; ++i) {
                    const float t = std::fmod(time * 2.2f + i * 0.25f, 1.0f);
                    r.ellipse({p.x + (i - 1.5f) * 11.0f, p.y - t * 60.0f * warn}, 4.0f, 4.0f, kFireHot.alpha(warn * (1.0f - t)));
                }
            } else {
                const float tall = 3.0f * T * saturate((h.age - h.warn) * 9.0f) * ending;
                r.light({p.x, p.y - tall * 0.5f}, 70.0f, tall * 0.62f + 20.0f, kFire.alpha(0.65f * ending));
                const float wag = std::sin(time * 31.0f);
                drawFlame(r, {p.x, p.y}, 52.0f * ending, time * 2.0f, kFire, kFireHot);
                const Vec2 outer[3] = {{p.x - 24.0f, p.y - 16.0f}, {p.x + wag * 9.0f, p.y - tall}, {p.x + 24.0f, p.y - 16.0f}};
                r.polygon(outer, 3, kFire.alpha(0.92f));
                const Vec2 inner[3] = {{p.x - 11.0f, p.y - 14.0f}, {p.x - wag * 6.0f, p.y - tall * 0.75f}, {p.x + 11.0f, p.y - 14.0f}};
                r.polygon(inner, 3, kFireHot);
            }
            break;
        case HazardKind::Shard: {
            const float wobble = active ? 0.0f : std::sin(time * 55.0f) * 4.0f * warn;
            if (!active) r.light({p.x, p.y + 6.0f}, 34.0f, 34.0f, kThreat.alpha(0.5f * blink));
            const Vec2 c{p.x + wobble, p.y};
            r.quad({c.x - 12.0f, c.y - 24.0f}, {c.x + 12.0f, c.y - 24.0f}, {c.x + 4.0f, c.y + 8.0f}, {c.x, c.y + 30.0f},
                   rgb(0xF2F6FF));
            r.quad({c.x - 12.0f, c.y - 24.0f}, {c.x, c.y - 30.0f}, {c.x, c.y + 30.0f}, {c.x - 4.0f, c.y + 8.0f},
                   rgb(0x8FA8FF));
            break;
        }
        case HazardKind::Root:
            if (!active) {
                r.rect({p.x - size, p.y - 7.0f, size * 2.0f, 7.0f}, kThreat.alpha(0.4f + 0.6f * blink * warn));
                for (int i = 0; i < 3; ++i) {
                    r.ellipse({p.x - 22.0f + i * 22.0f, p.y - 8.0f - warn * 22.0f * blink}, 5.0f, 5.0f, kThreat);
                }
            } else {
                const float rise = saturate((h.age - h.warn) * 10.0f) * ending;
                for (int i = -1; i <= 1; ++i) {
                    const float x = p.x + i * size * 0.6f;
                    const float tall = 3.0f * T * rise * (i == 0 ? 1.0f : 0.72f);
                    triangle(r, {x - 17.0f, p.y}, {x + 17.0f, p.y}, {x + i * 9.0f, p.y - tall}, rgb(0x6FA85A));
                    triangle(r, {x - 5.0f, p.y}, {x + 7.0f, p.y}, {x + i * 9.0f, p.y - tall}, rgb(0xD1527C));
                }
            }
            break;
        case HazardKind::Vine: {
            const float dir = h.speed > 0 ? 1.0f : -1.0f;
            if (!active) {
                incoming(r, p, dir, warn, time);
                for (int i = 0; i < 14; ++i) {
                    r.rect({p.x + dir * i * 2.0f * T + (dir > 0 ? 0.0f : -40.0f), p.y - 3.0f, 40.0f, 6.0f},
                           kThreat.alpha(0.25f + 0.55f * blink));
                }
            } else {
                r.line({p.x - size, p.y}, {p.x + size, p.y}, 30.0f, rgb(0x5E9C4E));
                for (int i = 0; i < 4; ++i) {
                    const float x = p.x - size + 22.0f + i * size * 0.5f;
                    triangle(r, {x - 9.0f, p.y - 12.0f}, {x + dir * 8.0f, p.y - 30.0f}, {x + 9.0f, p.y - 12.0f}, rgb(0xD1527C));
                    triangle(r, {x - 9.0f, p.y + 12.0f}, {x + dir * 8.0f, p.y + 30.0f}, {x + 9.0f, p.y + 12.0f}, rgb(0xD1527C));
                }
            }
            break;
        }
        case HazardKind::Beam: {
            const Vec2 end = p + fromAngle(h.angle) * size;
            if (!active) {
                r.line(p, end, 4.0f + 6.0f * warn, kThreat.alpha(0.3f + 0.4f * blink));
            } else {
                r.line(p, end, 44.0f * ending, kThreat.alpha(0.3f));
                r.line(p, end, 22.0f * ending, rgb(0xFF9BE8));
                r.line(p, end, 8.0f * ending, kWhite);
            }
            break;
        }
        case HazardKind::Wave: {
            if (!active) {
                r.ellipse({p.x, p.y - 8.0f}, size, 10.0f, kThreat.alpha(blink));
                if (h.warn > 0.3f) incoming(r, {p.x, p.y - 34.0f}, h.speed > 0 ? 1.0f : -1.0f, warn, time);
                break;
            }
            const float dir = h.speed > 0 ? 1.0f : -1.0f;
            r.glow({p.x, p.y - 30.0f}, 90.0f, kFire.alpha(0.5f));
            for (int i = 0; i < 3; ++i) {
                const float x = p.x - dir * i * 24.0f;
                const float tall = (68.0f - i * 16.0f) * (0.9f + 0.1f * std::sin(time * 30.0f + i * 2.0f));
                triangle(r, {x - 20.0f, p.y}, {x + 20.0f, p.y}, {x + dir * 14.0f, p.y - tall}, i == 0 ? kFireHot : kFire);
            }
            break;
        }
        case HazardKind::Pool: {
            if (!active) {
                r.rect({p.x - size, p.y - 6.0f, size * 2.0f, 6.0f}, kThreat.alpha(blink));
                break;
            }
            r.glow({p.x, p.y - 14.0f}, size * 1.3f, kFire.alpha(0.45f * ending));
            r.roundRect({p.x - size, p.y - 14.0f, size * 2.0f, 14.0f}, 7.0f, kFire.alpha(ending));
            for (int i = 0; i < 4; ++i) {
                const float t = std::fmod(time * 1.6f + i * 0.27f, 1.0f);
                r.ellipse({p.x - size + (i + 0.5f) * size * 0.5f, p.y - 14.0f - t * 22.0f}, 7.0f * (1.0f - t), 7.0f * (1.0f - t), kFireHot.alpha(ending));
            }
            break;
        }
        case HazardKind::Blast: {
            if (!active) {
                r.ellipse(p, size * warn, size * warn, kThreat.alpha(0.18f));
                r.ring(p, size, 5.0f, kThreat.alpha(0.35f + 0.5f * blink));
                if (h.angle > 0.5f) {  // a crystal on its way down
                    const float y = p.y - (1.0f - warn * warn) * 9.0f * T - 12.0f;
                    r.quad({p.x, y - 40.0f}, {p.x + 13.0f, y - 8.0f}, {p.x, y + 20.0f}, {p.x - 13.0f, y - 8.0f}, rgb(0x9FB0FF));
                }
            } else {
                const float t = saturate((h.age - h.warn) / h.life);
                r.glow(p, size * 1.5f, kFireHot.alpha(1.0f - t));
                r.ellipse(p, size, size, kWhite.alpha(0.75f * (1.0f - t)));
            }
            break;
        }
    }
}

void drawProjectile(Renderer& r, const Projectile& p, float time) {
    const Vec2 c = px(p.position);
    const float radius = p.radius * T;
    const float angle = std::atan2(p.velocity.y, p.velocity.x);
    switch (p.kind) {
        case Shot::Bolt:
            r.glow(c, radius * 3.0f, kFire.alpha(0.55f));
            r.ellipse(c - p.velocity * 1.1f, radius * 1.4f, radius * 0.6f, kFire.alpha(0.6f), angle);
            r.ellipse(c, radius * 1.1f, radius * 0.8f, kFireHot, angle);
            break;
        case Shot::Bomb:
            r.ellipse(c, radius * 1.15f, radius * 1.15f, kInk);
            r.ellipse(c, radius, radius, rgb(0x4A4466));
            r.ellipse(c + Vec2{-radius * 0.35f, -radius * 0.35f}, radius * 0.25f, radius * 0.25f, kWhite.alpha(0.8f));
            drawFlame(r, {c.x + radius * 0.5f, c.y - radius * 0.8f}, 14.0f, time, kFire, kFireHot);
            break;
        case Shot::Spit:
            r.glow(c, radius * 2.6f, kThreat.alpha(0.5f));
            r.ellipse(c, radius, radius, kThreat);
            r.ellipse(c, radius * 0.45f, radius * 0.45f, kWhite);
            break;
        case Shot::Seed:
            r.ellipse(c, radius * 1.2f, radius * 0.85f, rgb(0xD1527C), time * 7.0f);
            r.ellipse(c, radius * 0.5f, radius * 0.4f, rgb(0xFFD0DC), time * 7.0f);
            break;
        case Shot::Shard:
            r.glow(c, radius * 2.4f, rgb(0x7F8CFF).alpha(0.5f));
            r.ellipse(c, radius * 1.8f, radius * 0.55f, rgb(0xD5DCFF), angle);
            break;
        case Shot::Anvil:
            r.glow(c, radius * 2.4f, kFire.alpha(0.5f));
            r.roundRect({c.x - radius, c.y - radius * 0.6f, radius * 2.0f, radius * 1.2f}, 9.0f, rgb(0x4A3A44));
            r.rect({c.x - radius * 0.7f, c.y - 4.0f, radius * 1.4f, 8.0f}, kFire);
            break;
        case Shot::Orb:
            r.glow(c, radius * 2.8f, rgb(0xB45CE0).alpha(0.6f));
            r.ellipse(c, radius, radius, rgb(0x2B1445));
            r.ring(c, radius, 5.0f, rgb(0xF0A6FF));
            break;
    }
}

void drawPickup(Renderer& r, const Pickup& p, float time) {
    const Vec2 c = px(p.position);
    if (p.heart) {
        r.glow(c, 46.0f, kThreat.alpha(0.5f));
        drawHeart(r, c, 34.0f + 3.0f * std::sin(time * 6.0f), kThreat);
        return;
    }
    const float s = p.value >= 8 ? 13.0f : 9.0f;
    r.glow(c, s * 2.6f, kGlim.alpha(0.35f));
    r.quad({c.x, c.y - s}, {c.x + s * 0.7f, c.y}, {c.x, c.y + s}, {c.x - s * 0.7f, c.y}, kGlim);
}

}  // namespace ember
