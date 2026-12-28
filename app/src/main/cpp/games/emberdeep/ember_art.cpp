#include "games/emberdeep/ember_art.h"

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
    {"Mosswood Hollows", rgb(0x0E1A17), rgb(0x14251F), rgb(0x26382E), rgb(0x1C2B23), rgb(0x6FBF73),
     rgb(0x9FDC8A)},
    {"Crystal Veins", rgb(0x0D1022), rgb(0x161B36), rgb(0x272D55), rgb(0x1D2243), rgb(0x7F8CFF),
     rgb(0x86E6FF)},
    {"Ember Forge", rgb(0x170E0F), rgb(0x251516), rgb(0x3A2524), rgb(0x2B1A1A), rgb(0xE8753B),
     rgb(0xFFC15A)},
    {"The Cold Heart", rgb(0x0B0712), rgb(0x160E22), rgb(0x2A1B3D), rgb(0x1F132E), rgb(0xB45CE0),
     rgb(0xF0A6FF)},
};

uint32_t hash(int x, int y) {
    uint32_t h = static_cast<uint32_t>(x) * 374761393u + static_cast<uint32_t>(y) * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}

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

void drawBackdrop(Renderer& r, Vec2 camera, const Biome& from, const Biome& to, float blend,
                  float time) {
    r.rect({-400.0f, -400.0f, Renderer::kWidth + 800.0f, Renderer::kHeight + 800.0f},
           mix(from.sky, to.sky, blend));
    const Color haze = mix(from.haze, to.haze, blend);
    // Rock columns far behind, repeating with the camera at a third of its speed.
    constexpr float kSpan = 420.0f;
    const float shift = camera.x * T * 0.35f;
    const float drop = camera.y * T * 0.2f;
    const int first = static_cast<int>(std::floor(shift / kSpan));
    for (int i = first; i < first + 6; ++i) {
        const uint32_t h = hash(i, 7);
        const float x = i * kSpan - shift + static_cast<float>(h % 160);
        const float w = 70.0f + static_cast<float>((h >> 8) % 90);
        // Lengths swell and shrink as the view sinks; a wave, so none ever snaps.
        const float y = 350.0f + 350.0f * std::sin((static_cast<float>((h >> 4) % 700) - drop) * (kTau / 1400.0f));
        triangle(r, {x - w, -20.0f}, {x + w, -20.0f}, {x, y * 0.55f + 60.0f}, haze);
        triangle(r, {x + kSpan * 0.5f - w, 1100.0f}, {x + kSpan * 0.5f + w, 1100.0f},
                 {x + kSpan * 0.5f, 1060.0f - (700.0f - y) * 0.6f}, haze);
    }
    // Drifting motes.
    const Color mote = mix(from.detail, to.detail, blend).alpha(0.35f);
    for (int i = 0; i < 18; ++i) {
        const uint32_t h = hash(i, 91);
        float x = static_cast<float>(h % 1920) - camera.x * T * 0.55f + std::sin(time * 0.6f + i) * 30.0f;
        float y = static_cast<float>((h >> 11) % 1080) - camera.y * T * 0.55f - time * (8.0f + i % 5 * 4.0f);
        x = x - std::floor(x / 1920.0f) * 1920.0f;
        y = y - std::floor(y / 1080.0f) * 1080.0f;
        const float size = 2.5f + static_cast<float>(h % 3);
        r.ellipse({x, y}, size, size, mote);
    }
}

void drawTiles(Renderer& r, const World& world, Vec2 camera, float time, int embers) {
    const int x0 = static_cast<int>(std::floor(camera.x)) - 1;
    const int y0 = static_cast<int>(std::floor(camera.y)) - 1;
    const int x1 = x0 + static_cast<int>(Renderer::kWidth / T) + 3;
    const int y1 = y0 + static_cast<int>(Renderer::kHeight / T) + 3;

    // Walks each row once, handing back runs of tiles that pass `test`.
    auto runs = [&](auto&& test, auto&& draw) {
        int start = x0;
        bool open = false;
        for (int x = x0; x <= x1 + 1; ++x) {
            const bool on = x <= x1 && test(x);
            if (on && !open) {
                start = x;
                open = true;
            } else if (!on && open) {
                draw(start * T, (x - start) * T);
                open = false;
            }
        }
    };
    auto rock = [&](int x, int y) { return world.at(x, y) == Tile::Rock; };

    for (int y = y0; y <= y1; ++y) {
        const Biome& b = biome(World::regionOfTile(std::max(0, y)));
        const float top = y * T;
        runs([&](int x) { return rock(x, y); },
             [&](float x, float w) { r.rect({x, top, w, T}, b.rock); });
        // Lit edges where rock meets open air.
        runs([&](int x) { return rock(x, y) && !rock(x, y - 1); },
             [&](float x, float w) { r.rect({x, top, w, 9.0f}, b.edge); });
        runs([&](int x) { return rock(x, y) && !rock(x, y + 1); },
             [&](float x, float w) { r.rect({x, top + T - 8.0f, w, 8.0f}, b.shadow); });

        for (int x = x0; x <= x1; ++x) {
            const Tile tile = world.at(x, y);
            const float left = x * T;
            const uint32_t h = hash(x, y);
            switch (tile) {
                case Tile::Rock: {
                    if (!rock(x - 1, y)) r.rect({left, top, 6.0f, T}, b.edge.alpha(0.5f));
                    if (!rock(x + 1, y)) r.rect({left + T - 6.0f, top, 6.0f, T}, b.edge.alpha(0.5f));
                    if (h % 5 == 0) {
                        r.rect({left + 8.0f + h % 28, top + 16.0f + (h >> 6) % 28, 18.0f, 9.0f}, b.shadow);
                    }
                    if (!rock(x, y - 1) && h % 3 == 0) {  // tufts, shards or cinders
                        const float gx = left + 10.0f + (h >> 3) % 36;
                        const float tall = 10.0f + (h >> 9) % 14;
                        triangle(r, {gx - 6.0f, top + 2.0f}, {gx + 6.0f, top + 2.0f},
                                 {gx + static_cast<float>((h >> 5) % 9) - 4.0f, top - tall},
                                 b.detail.alpha(0.75f));
                    }
                    break;
                }
                case Tile::Cracked: {
                    r.rect({left + 1.0f, top + 1.0f, T - 2.0f, T - 2.0f}, mix(b.rock, b.detail, 0.2f));
                    const Color crack = kInk.alpha(0.8f);
                    const Vec2 mid{left + 22.0f + h % 16, top + 22.0f + (h >> 4) % 16};
                    r.line(mid, {left + 4.0f, top + 6.0f + (h >> 8) % 20}, 4.0f, crack);
                    r.line(mid, {left + T - 6.0f, top + 10.0f + (h >> 12) % 30}, 4.0f, crack);
                    r.line(mid, {left + 14.0f + (h >> 16) % 30, top + T - 4.0f}, 4.0f, crack);
                    break;
                }
                case Tile::Spikes: {
                    for (int i = 0; i < 3; ++i) {
                        const float sx = left + i * 20.0f;
                        triangle(r, {sx + 1.0f, top + T}, {sx + 19.0f, top + T},
                                 {sx + 10.0f, top + 26.0f + (i == 1 ? -6.0f : 0.0f)}, rgb(0xD9DCE8));
                    }
                    break;
                }
                case Tile::Veil: {
                    const float pulse = 0.5f + 0.5f * std::sin(time * 3.0f + y * 0.9f);
                    r.rect({left + 8.0f, top, T - 16.0f, T}, rgb(0x9B7CFF).alpha(0.18f + 0.12f * pulse));
                    for (int i = 0; i < 2; ++i) {
                        const float phase = time * 4.0f + y * 1.7f + i * 2.4f;
                        const float cx = left + 30.0f;
                        r.line({cx + std::sin(phase) * 16.0f, top},
                               {cx + std::sin(phase + 1.7f) * 16.0f, top + T}, 5.0f,
                               rgb(0xCBB8FF).alpha(0.75f));
                    }
                    break;
                }
                case Tile::Door: {
                    r.rect({left, top, T, T}, kInk);
                    for (int i = 0; i < 3; ++i) {
                        r.rect({left + 8.0f + i * 18.0f, top, 9.0f, T}, rgb(0x8C7A5A));
                    }
                    r.rect({left, top + 26.0f, T, 8.0f}, rgb(0xC2A86F));
                    break;
                }
                case Tile::Seal: {
                    r.rect({left, top, T, T}, rgb(0x2A1B3D));
                    r.rect({left + 4.0f, top + 4.0f, T - 8.0f, 8.0f}, rgb(0xB45CE0));
                    break;
                }
                default: break;
            }
        }

        // Ledges, one rounded plank per run.
        runs([&](int x) { return world.at(x, y) == Tile::Platform; },
             [&](float x, float w) {
                 r.roundRect({x + 1.0f, top, w - 2.0f, 16.0f}, 8.0f, mix(b.rock, b.edge, 0.55f));
                 r.rect({x + 6.0f, top + 1.0f, w - 12.0f, 5.0f}, b.edge);
                 for (float peg = x + 14.0f; peg < x + w - 10.0f; peg += 56.0f) {
                     triangle(r, {peg, top + 15.0f}, {peg + 16.0f, top + 15.0f}, {peg + 8.0f, top + 32.0f},
                              b.shadow);
                 }
             });
        // Three sockets on the seal, lit by the embers held.
        for (int x = x0; x <= x1; ++x) {
            if (world.at(x, y) == Tile::Seal && world.at(x - 1, y) != Tile::Seal) {
                for (int i = 0; i < World::kRegions; ++i) {
                    const Vec2 at{x * T + 60.0f + i * 60.0f, y * T + 34.0f};
                    r.ellipse(at, 14.0f, 14.0f, kInk);
                    if (i < embers) {
                        r.glow(at, 40.0f, kFire.alpha(0.7f));
                        r.ellipse(at, 9.0f, 9.0f, kFireHot);
                    }
                }
            }
        }
    }
}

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
        const bool power = c.loot == Loot::Slam || c.loot == Loot::Dash;
        const Color trim = power ? kGlim : c.loot == Loot::Vigor ? kThreat : theme::kGold;
        if (!open) r.glow({foot.x, foot.y - 30.0f}, power ? 170.0f : 90.0f, trim.alpha(power ? 0.4f : 0.25f));
        if (power) {  // a shrine: a floating stone over a plinth
            r.roundRect({foot.x - 38.0f, foot.y - 22.0f, 76.0f, 22.0f}, 6.0f, rgb(0x5B6478));
            if (!open) {
                const float y = foot.y - 62.0f + std::sin(time * 2.5f) * 7.0f;
                r.quad({foot.x, y - 30.0f}, {foot.x + 20.0f, y}, {foot.x, y + 30.0f}, {foot.x - 20.0f, y}, trim);
                r.quad({foot.x, y - 30.0f}, {foot.x + 7.0f, y}, {foot.x, y + 30.0f}, {foot.x - 7.0f, y}, kWhite.alpha(0.6f));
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
        r.text(TextStyle::Caption, text, at.x, at.y - 52.0f, kGlim, Align::Center);
    }
}

// --- The hero ------------------------------------------------------------------

void drawHero(Renderer& r, Vec2 feet, const HeroPose& pose, float time) {
    r.push();
    r.fade(pose.opacity);
    const float squash = clampf(pose.squash, -0.3f, 0.35f);
    const float w = 40.0f * (1.0f + squash * 0.7f);
    const float h = 46.0f * (1.0f - squash * 0.7f);
    const float bob = pose.grounded ? std::fabs(std::sin(pose.run)) * 4.0f : 0.0f;
    const float bottom = feet.y - 8.0f - bob;
    const float cx = feet.x + pose.lean;

    // Feet.
    const float stride = pose.grounded ? std::sin(pose.run) * 9.0f : 5.0f * pose.facing;
    r.ellipse({feet.x - 10.0f + stride, feet.y - 5.0f}, 9.0f, 6.0f, kWaxShade);
    r.ellipse({feet.x + 10.0f - stride, feet.y - 5.0f}, 9.0f, 6.0f, kWaxShade);
    // Wax body with a drip or two.
    r.roundRect({cx - w * 0.5f, bottom - h, w, h}, 16.0f, kWax);
    r.roundRect({cx - pose.facing * w * 0.5f - 5.0f, bottom - h + 8.0f, 10.0f, 22.0f}, 5.0f, kWaxShade);
    r.roundRect({cx + pose.facing * 6.0f - 5.0f, bottom - h - 2.0f, 10.0f, 16.0f}, 5.0f, kWaxShade);
    // Face.
    eyes(r, {cx + pose.facing * 7.0f, bottom - h * 0.52f}, 7.5f, 4.6f, 0.0f, kInk);
    // Scarf trailing behind.
    const float flutter = std::sin(time * 11.0f) * (pose.grounded ? 2.0f : 6.0f);
    r.roundRect({cx - w * 0.5f - 1.0f, bottom - 17.0f, w + 2.0f, 9.0f}, 4.0f, kFire);
    triangle(r, {cx - pose.facing * w * 0.42f, bottom - 17.0f}, {cx - pose.facing * w * 0.42f, bottom - 6.0f},
             {cx - pose.facing * (w * 0.5f + 26.0f), bottom - 10.0f + flutter}, kFire);
    // The flame.
    const Vec2 wick{cx, bottom - h + 1.0f};
    drawFlame(r, wick, pose.flare ? 34.0f : 27.0f, time, kFire, kFireHot);
    r.pop();
}

// --- Creatures -------------------------------------------------------------------

void drawFoe(Renderer& r, const Enemy& e, int region, float time) {
    const Vec2 c = px(e.position);
    const float w = e.halfW() * T, h = e.halfH() * T;
    const int f = e.facing;
    static const Color kSkins[4] = {rgb(0x8FBF5A), rgb(0x8C7BE8), rgb(0xD9604C), rgb(0xA04FC4)};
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

namespace {

void hexagon(Renderer& r, Vec2 c, float radius, float spin, Color color) {
    Vec2 points[6];
    for (int i = 0; i < 6; ++i) points[i] = c + fromAngle(spin + kTau * i / 6) * radius;
    r.polygon(points, 6, color);
}

void prism(Renderer& r, Vec2 c, float radius, float time, Color color, bool real) {
    r.glow(c, radius * 2.2f, color.alpha(0.35f));
    for (int i = 0; i < 4; ++i) {
        const Vec2 at = c + fromAngle(time * 1.4f + kTau * i / 4) * (radius * 1.45f);
        r.quad({at.x, at.y - 18.0f}, {at.x + 10.0f, at.y}, {at.x, at.y + 18.0f}, {at.x - 10.0f, at.y}, color);
    }
    hexagon(r, c, radius, time * 0.5f, mix(color, kInk, 0.35f));
    hexagon(r, c, radius * 0.72f, -time * 0.8f, color);
    hexagon(r, c, radius * 0.38f, time * 1.2f, mix(color, kWhite, 0.55f));
    eyes(r, {c.x, c.y - 4.0f}, radius * 0.2f, radius * 0.08f, 0.0f, kInk);
    if (real) {  // only the true one glints
        const float s = 16.0f + 8.0f * std::sin(time * 8.0f);
        const Vec2 g{c.x + radius * 0.45f, c.y - radius * 0.55f};
        r.quad({g.x, g.y - s}, {g.x + 4.0f, g.y}, {g.x, g.y + s}, {g.x - 4.0f, g.y}, kWhite);
        r.quad({g.x - s, g.y}, {g.x, g.y - 4.0f}, {g.x + s, g.y}, {g.x, g.y + 4.0f}, kWhite);
    }
}

}  // namespace

void drawBoss(Renderer& r, const Boss& b, float time) {
    const Vec2 c = px(b.position);
    const float radius = b.radius * T;
    const bool appearing = b.state == 0;
    r.push();
    if (appearing) {
        const float t = saturate(1.0f - b.timer / 1.8f);
        r.fade(t);
        r.scale(0.6f + 0.4f * easeOutCubic(t), c);
    }
    auto tint = [&](Color color) {
        if (b.flash > 0.0f) return mix(color, kWhite, 0.7f);
        if (b.slow > 0.0f) return mix(color, rgb(0x9FE3FF), 0.35f);
        return color;
    };

    switch (b.index) {
        case 0: {  // Bramble Matron: a thorned bloom
            const Color leaf = tint(rgb(0x4F8F4B)), petal = tint(rgb(0xD1527C)), bulb = tint(rgb(0x7FB45C));
            for (int i = 0; i < 5; ++i) {
                const float a = kPi * (1.0f + (i + 0.5f) / 5.0f) + std::sin(time * 1.5f + i) * 0.12f;
                const Vec2 tip = c + fromAngle(a) * (radius * 1.75f);
                r.line(c, tip, 18.0f, leaf);
                triangle(r, tip + Vec2{-14.0f, 0.0f}, tip + fromAngle(a) * 34.0f, tip + Vec2{14.0f, 0.0f}, leaf);
            }
            r.ellipse({c.x, c.y + radius * 0.25f}, radius, radius * 0.75f, bulb);
            for (int i = 0; i < 5; ++i) {
                const float x = c.x + (i - 2) * radius * 0.42f;
                triangle(r, {x - 26.0f, c.y - radius * 0.2f}, {x + (i - 2) * 9.0f, c.y - radius * (1.05f - 0.1f * std::abs(i - 2))},
                         {x + 26.0f, c.y - radius * 0.2f}, petal);
            }
            r.ellipse({c.x, c.y + radius * 0.2f}, radius * 0.7f, radius * 0.45f, mix(bulb, kInk, 0.5f));
            eyes(r, {c.x, c.y + radius * 0.05f}, radius * 0.26f, 10.0f, 0.0f, theme::kGold);
            for (int i = 0; i < 6; ++i) {  // teeth
                const float x = c.x - radius * 0.45f + i * radius * 0.18f;
                triangle(r, {x - 8.0f, c.y + radius * 0.34f}, {x, c.y + radius * 0.34f + 18.0f}, {x + 8.0f, c.y + radius * 0.34f}, kWax);
            }
            break;
        }
        case 1:
            for (int i = 0; i < b.decoyCount; ++i) prism(r, px(b.decoys[i]), radius, time + i, tint(rgb(0x7F8CFF)), false);
            prism(r, c, radius, time, tint(rgb(0x7F8CFF)), b.decoyCount > 0);
            break;
        case 2: {  // Forge Colossus
            const Color iron = tint(rgb(0x6B5560)), plate = tint(rgb(0x8C6F72));
            const float bob = std::sin(time * 3.0f) * 5.0f;
            r.roundRect({c.x - radius, c.y - radius * 0.7f + bob, radius * 2.0f, radius * 1.35f}, 30.0f, iron);
            r.roundRect({c.x - radius * 0.55f, c.y - radius * 1.15f + bob, radius * 1.1f, radius * 0.65f}, 22.0f, plate);
            eyes(r, {c.x, c.y - radius * 0.86f + bob}, radius * 0.22f, 9.0f, 0.0f, kFireHot);
            r.glow({c.x, c.y + bob}, radius * 1.2f, kFire.alpha(0.6f));
            hexagon(r, {c.x, c.y + bob}, radius * 0.36f, time, kFire);
            hexagon(r, {c.x, c.y + bob}, radius * 0.2f, -time * 2.0f, kFireHot);
            for (float side : {-1.0f, 1.0f}) {
                r.ellipse({c.x + side * radius * 1.08f, c.y + radius * 0.2f - bob}, radius * 0.38f, radius * 0.42f, plate);
                r.roundRect({c.x + side * radius * 0.55f - 22.0f, c.y + radius * 0.6f, 44.0f, radius * 0.4f}, 10.0f, plate);
            }
            break;
        }
        default: {  // The Snuffer: a hungry dark under a snuffing bell
            const Color dark = tint(rgb(0x241338)), rim = tint(rgb(0xB45CE0));
            r.glow(c, radius * 2.6f, rim.alpha(0.3f));
            for (int i = 0; i < 9; ++i) {
                const float a = kTau * i / 9 + time * 0.7f;
                const float reach = radius * (1.05f + 0.18f * std::sin(time * 3.0f + i * 2.0f));
                r.ellipse(c + fromAngle(a) * reach, radius * 0.3f, radius * 0.3f, dark);
            }
            r.ellipse(c, radius * 1.08f, radius * 1.08f, dark);
            const Color brass = tint(rgb(0x9A8250));
            r.quad({c.x - radius * 0.35f, c.y - radius * 1.2f}, {c.x + radius * 0.35f, c.y - radius * 1.2f},
                   {c.x + radius * 0.95f, c.y - radius * 0.25f}, {c.x - radius * 0.95f, c.y - radius * 0.25f}, brass);
            r.roundRect({c.x - radius, c.y - radius * 0.3f, radius * 2.0f, 14.0f}, 7.0f, mix(brass, kWhite, 0.3f));
            r.line({c.x, c.y - radius * 1.2f}, {c.x + radius * 0.8f, c.y - radius * 1.85f}, 13.0f, brass);
            eyes(r, {c.x, c.y + radius * 0.12f}, radius * 0.34f, 12.0f, 0.0f, kWhite);
            triangle(r, {c.x - radius * 0.4f, c.y + radius * 0.45f}, {c.x + radius * 0.4f, c.y + radius * 0.45f},
                     {c.x, c.y + radius * 0.68f}, rim);
            break;
        }
    }
    r.pop();
}

// --- Attacks ---------------------------------------------------------------------

void drawHazard(Renderer& r, const Hazard& h, float time) {
    if (!h.alive) return;
    const Vec2 p = px(h.position);
    const float size = h.size * T;
    const bool active = h.active();
    const float warn = h.warn > 0.0f ? saturate(h.age / h.warn) : 1.0f;
    const float blink = 0.55f + 0.45f * std::sin(time * 22.0f);
    const float ending = saturate((h.warn + h.life - h.age) * 6.0f);

    switch (h.kind) {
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
            r.ellipse(c, radius, radius, kWaxShade);
            drawFlame(r, {c.x, c.y - radius + 4.0f}, 18.0f, time, kFire, kFireHot);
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

// --- Upgrade icons ----------------------------------------------------------------

void drawPerkIcon(Renderer& r, Perk perk, Vec2 c, float size, float time) {
    const float s = size * 0.5f;
    switch (perk) {
        case Perk::Blade:
            r.arc(c, s * 0.75f, s * 0.26f, -2.4f, 3.4f, kFireHot, true);
            r.arc(c, s * 0.4f, s * 0.16f, -1.8f, 2.6f, kFire, true);
            break;
        case Perk::Bolt:
            r.ellipse(c + Vec2{-s * 0.35f, s * 0.35f}, s * 0.7f, s * 0.22f, kFire, -kPi * 0.25f);
            r.ellipse(c + Vec2{s * 0.2f, -s * 0.2f}, s * 0.42f, s * 0.42f, kFireHot);
            break;
        case Perk::Fireflies:
            r.ellipse(c, s * 0.25f, s * 0.25f, kWax);
            for (int i = 0; i < 3; ++i) {
                const Vec2 at = c + fromAngle(time * 2.0f + i * kTau / 3) * (s * 0.7f);
                r.glow(at, s * 0.45f, kFireHot.alpha(0.6f));
                r.ellipse(at, s * 0.16f, s * 0.16f, kFireHot);
            }
            break;
        case Perk::Frost:
            for (int i = 0; i < 3; ++i) {
                const Vec2 d = fromAngle(i * kPi / 3) * (s * 0.8f);
                r.line(c - d, c + d, s * 0.14f, rgb(0x9FE3FF));
            }
            r.ring(c, s * 0.42f, s * 0.1f, rgb(0xD8F4FF));
            break;
        case Perk::Chain: {
            const Vec2 pts[4] = {{c.x + s * 0.3f, c.y - s * 0.85f}, {c.x - s * 0.3f, c.y}, {c.x + s * 0.2f, c.y + s * 0.02f}, {c.x - s * 0.25f, c.y + s * 0.85f}};
            for (int i = 0; i < 3; ++i) r.line(pts[i], pts[i + 1], s * 0.2f, rgb(0xC9B6FF));
            break;
        }
        case Perk::Bombs:
            r.ellipse({c.x, c.y + s * 0.2f}, s * 0.55f, s * 0.55f, kWaxShade);
            drawFlame(r, {c.x, c.y - s * 0.28f}, s * 0.55f, time, kFire, kFireHot);
            break;
        case Perk::Heart:
        case Perk::Mend:
            drawHeart(r, c, size * 0.8f, kThreat);
            if (perk == Perk::Mend) {
                r.rect({c.x - s * 0.08f, c.y - s * 0.35f, s * 0.16f, s * 0.55f}, kWhite);
                r.rect({c.x - s * 0.27f, c.y - s * 0.16f, s * 0.54f, s * 0.16f}, kWhite);
            }
            break;
        case Perk::Might:
            r.quad({c.x, c.y - s * 0.85f}, {c.x + s * 0.2f, c.y + s * 0.2f}, {c.x, c.y + s * 0.4f}, {c.x - s * 0.2f, c.y + s * 0.2f}, kWax);
            r.line({c.x - s * 0.45f, c.y + s * 0.38f}, {c.x + s * 0.45f, c.y + s * 0.38f}, s * 0.18f, theme::kGold);
            r.line({c.x, c.y + s * 0.4f}, {c.x, c.y + s * 0.8f}, s * 0.16f, theme::kGold);
            break;
        case Perk::Haste:
            r.ring(c, s * 0.72f, s * 0.14f, theme::kGold);
            r.line(c, {c.x, c.y - s * 0.45f}, s * 0.14f, kWax);
            r.line(c, {c.x + s * 0.34f, c.y + s * 0.1f}, s * 0.14f, kWax);
            break;
        case Perk::Magnet:
            r.arc({c.x, c.y}, s * 0.5f, s * 0.3f, 0.0f, kPi, kThreat);
            r.rect({c.x - s * 0.65f, c.y - s * 0.55f, s * 0.3f, s * 0.57f}, kThreat);
            r.rect({c.x + s * 0.35f, c.y - s * 0.55f, s * 0.3f, s * 0.57f}, kThreat);
            r.rect({c.x - s * 0.65f, c.y - s * 0.75f, s * 0.3f, s * 0.22f}, kWax);
            r.rect({c.x + s * 0.35f, c.y - s * 0.75f, s * 0.3f, s * 0.22f}, kWax);
            break;
        case Perk::Swift:
            for (int i = 0; i < 2; ++i) {
                const float x = c.x - s * 0.55f + i * s * 0.6f;
                r.line({x, c.y - s * 0.5f}, {x + s * 0.45f, c.y}, s * 0.2f, kGlim);
                r.line({x + s * 0.45f, c.y}, {x, c.y + s * 0.5f}, s * 0.2f, kGlim);
            }
            break;
        case Perk::Kindle:
            r.glow(c, s, kFire.alpha(0.5f));
            drawFlame(r, {c.x, c.y + s * 0.65f}, s * 1.05f, time, kFire, kFireHot);
            break;
        case Perk::Count: break;
    }
}

}  // namespace ember
