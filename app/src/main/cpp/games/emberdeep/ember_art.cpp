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

const Biome kBiomes[kRegionCount] = {
    {"Mosswood Hollows", rgb(0x153A34), rgb(0x22544A), rgb(0x13271E), rgb(0x081410), rgb(0x78C24C),
     rgb(0xB5EE7A), rgb(0x2B4A2E), rgb(0x050C0A), rgb(0x1C4527), rgb(0x3D8A3C), rgb(0xA6E05C),
     rgb(0xF3ECFF), rgb(0xFF93C0), rgb(0x7DF5C8), rgb(0x2F6A55), rgb(0xC8FFB0)},
    {"Glowcap Fens", rgb(0x251B3D), rgb(0x3F2F62), rgb(0x1F1832), rgb(0x0E0A18), rgb(0xC77DB8),
     rgb(0xF2B8E8), rgb(0x3D2E52), rgb(0x08060F), rgb(0x2C2650), rgb(0x54508C), rgb(0x8FE6D0),
     rgb(0xFFB0E0), rgb(0xFF6FB5), rgb(0x8FFFE0), rgb(0x57407C), rgb(0xE0B0FF)},
    {"Skyroot Heights", rgb(0x4F7FB0), rgb(0x7DAACE), rgb(0x364257), rgb(0x1C2232), rgb(0xD8E6B0),
     rgb(0xFFF6D8), rgb(0x55667E), rgb(0x1C2334), rgb(0x3F5F62), rgb(0x6E9C84), rgb(0xD2E69C),
     rgb(0xFFE6A0), rgb(0xFFB36B), rgb(0xFFF2C0), rgb(0xBFDDEE), rgb(0xFFF4D0)},
    {"Sunken Halls", rgb(0x0F2C34), rgb(0x1F4A52), rgb(0x1A2B31), rgb(0x0A1317), rgb(0x6FB3B0),
     rgb(0xA8E0D8), rgb(0x30505A), rgb(0x050C10), rgb(0x16363C), rgb(0x2C6668), rgb(0x8AD8C8),
     rgb(0xBFF6FF), rgb(0x5FD0E0), rgb(0x7FE8FF), rgb(0x1F5862), rgb(0x9FF0F0)},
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

const Biome& biome(int region) { return kBiomes[std::max(0, std::min(region, kRegionCount - 1))]; }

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

namespace {

// The wind of the Heights: a fan in the floor, and everything it throws up.
void drawDrafts(Renderer& r, const World& world, Vec2 camera, float time) {
    constexpr Color kAir = rgb(0xF4FCFF), kIron = rgb(0x4B5A6E), kIronLit = rgb(0x7B8EA6), kBrassRim = rgb(0xD9A94F);
    const float viewTop = camera.y * T, viewBottom = viewTop + Renderer::kHeight;
    for (const Draft& d : world.drafts()) {
        if (d.x + 2.0f < camera.x - 2.0f || d.x > camera.x + Renderer::kWidth / T + 2.0f) continue;
        const float cx = (d.x + 1.0f) * T, floor = (d.floor + 1.0f) * T, rim = floor - 34.0f;
        const float top = d.top * T, tall = rim - top;
        if (floor < viewTop - 64.0f || top > viewBottom + 64.0f) continue;

        // The body of the gust, thinning as it climbs.
        for (float half : {64.0f, 36.0f}) {
            const Vec2 q[4] = {{cx - half - 8.0f, top}, {cx + half + 8.0f, top}, {cx + half - 6.0f, rim}, {cx - half + 6.0f, rim}};
            const Color c[4] = {kAir.alpha(0.0f), kAir.alpha(0.0f), kAir.alpha(0.17f), kAir.alpha(0.17f)};
            r.shadedQuad(q, c);
        }
        // Streaks run the whole height, each on its own path.
        const int streaks = static_cast<int>(tall / 30.0f) + 4;
        for (int i = 0; i < streaks; ++i) {
            const float lane = std::fmod(i * 0.618f, 1.0f) - 0.5f;
            const float t = std::fmod(time * (330.0f + 90.0f * std::fmod(i * 0.41f, 1.0f)) / tall + i * 0.754877f, 1.0f);
            const float y = rim - t * tall;
            const float length = std::min({46.0f, y - top, rim - y + 14.0f});
            if (length < 4.0f || y < viewTop - 60.0f || y > viewBottom + 60.0f) continue;
            auto bend = [&](float at) { return cx + lane * 104.0f + std::sin(at * 0.028f + time * 2.0f + i) * 7.0f; };
            const float alpha = 0.75f * std::sqrt(std::max(0.0f, std::sin(t * kPi)));
            r.line({bend(y), y}, {bend(y - length * 0.5f), y - length * 0.5f}, 2.0f, kAir.alpha(alpha * 0.5f));
            r.line({bend(y - length * 0.5f), y - length * 0.5f}, {bend(y - length), y - length}, 3.5f, kAir.alpha(alpha));
        }
        // Curls of air, and leaves caught up in it.
        for (int i = 0; i < 3; ++i) {
            const float t = std::fmod(time * 180.0f / tall + i / 3.0f + d.x * 0.13f, 1.0f);
            const Vec2 at{cx + std::sin(t * 17.0f + i * 2.0f) * 34.0f, rim - t * tall};
            const float alpha = std::sin(t * kPi);
            r.arc({cx + (i - 1) * 24.0f, rim - std::fmod(t + 0.5f, 1.0f) * tall}, 13.0f, 3.0f, time * 5.0f + i, 4.0f,
                  kAir.alpha(0.5f * std::sin(std::fmod(t + 0.5f, 1.0f) * kPi)), true);
            r.ellipse(at, 9.0f, 4.5f, rgb(0x8FCB6A).alpha(alpha), time * 4.0f + i * 2.1f);
        }

        // The fan: an iron well in the floor with a brass rim and turning blades.
        const Vec2 base[4] = {{cx - 66.0f, rim + 2.0f}, {cx + 66.0f, rim + 2.0f}, {cx + 74.0f, floor}, {cx - 74.0f, floor}};
        r.polygon(base, 4, kIron);
        for (int i = -2; i <= 2; ++i) r.roundRect({cx + i * 25.0f - 6.0f, rim + 12.0f, 12.0f, 16.0f}, 4.0f, kInk.alpha(0.75f));
        for (float side : {-1.0f, 1.0f}) r.ellipse({cx + side * 63.0f, floor - 7.0f}, 4.0f, 4.0f, kIronLit);
        r.ellipse({cx, rim + 1.0f}, 68.0f, 13.0f, kBrassRim);
        r.ellipse({cx, rim}, 60.0f, 10.0f, kInk);
        for (int i = 0; i < 4; ++i) {
            const float a = time * 11.0f + i * kPi * 0.5f;
            const Vec2 tip{cx + std::cos(a) * 55.0f, rim - 3.0f + std::sin(a) * 9.0f};
            const Vec2 lead{cx + std::cos(a + 0.55f) * 46.0f, rim - 3.0f + std::sin(a + 0.55f) * 8.0f};
            r.triangle({cx, rim - 5.0f}, tip, lead, std::sin(a) > 0.0f ? rgb(0xC9DCEA) : kIronLit);
        }
        r.ellipse({cx, rim - 7.0f}, 13.0f, 9.0f, kBrassRim);
        r.ellipse({cx - 3.0f, rim - 10.0f}, 4.0f, 3.0f, kAir.alpha(0.8f));
    }
}

// The mapmaker: an old owl on the road, scratching away at a chart beside a
// pack stuffed with scrolls. `f` is the way it faces; once the map is sold it
// rolls the chart up and beams.
void drawMapmaker(Renderer& r, Vec2 foot, float f, float lookUp, bool sold, float time) {
    constexpr Color kLine = rgb(0x2B1B22), kHide = rgb(0x8A5A3A), kHideLit = rgb(0xB07C50), kBrass = rgb(0xE5B54C),
                    kCloak = rgb(0x2F7A74), kCloakDark = rgb(0x1F5257), kDown = rgb(0xB98258), kCream = rgb(0xFBE8C4),
                    kPaper = rgb(0xF2DFAE), kPaperShade = rgb(0xCFAF74), kRed = rgb(0xC8463C);
    const float bob = std::sin(time * 2.0f + foot.x * 0.01f) * 1.8f;
    auto at = [&](float ahead, float up) { return Vec2{foot.x + f * ahead, foot.y - up}; };
    auto head = [&](float ahead, float up) { return at(ahead, up + bob); };
    auto oval = [&](Vec2 c, float rx, float ry, Color color, float tilt = 0.0f) {
        r.ellipse(c, rx + 2.5f, ry + 2.5f, kLine, f * tilt);
        r.ellipse(c, rx, ry, color, f * tilt);
    };
    auto shape = [&](const Vec2* p, int n, Color color) {
        r.polygon(p, n, color);
        for (int i = 0; i < n; ++i) r.line(p[i], p[(i + 1) % n], 3.0f, kLine);
    };
    r.ellipse(at(-6.0f, 1.0f), 72.0f, 7.0f, kInk.alpha(0.35f));

    // A crooked pole with a lantern swinging from it.
    r.line(at(-44.0f, 8.0f), at(-52.0f, 122.0f), 5.0f, kHide);
    r.line(at(-52.0f, 122.0f), at(-70.0f, 128.0f), 4.0f, kHide);
    const float swing = std::sin(time * 1.7f) * 4.0f;
    const Vec2 lamp{at(-72.0f, 106.0f).x + swing, at(-72.0f, 106.0f).y};
    r.line(at(-70.0f, 128.0f), {lamp.x, lamp.y - 12.0f}, 2.0f, kBrass);
    r.glow(lamp, 70.0f, kFireHot.alpha(0.42f + 0.05f * std::sin(time * 7.0f)));
    r.roundRect({lamp.x - 10.0f, lamp.y - 12.0f, 20.0f, 25.0f}, 7.0f, kLine);
    r.roundRect({lamp.x - 7.0f, lamp.y - 8.0f, 14.0f, 17.0f}, 5.0f, kFireHot);
    drawFlame(r, {lamp.x, lamp.y + 7.0f}, 9.0f, time, kFire, kWhite);
    r.roundRect({lamp.x - 11.0f, lamp.y - 16.0f, 22.0f, 6.0f}, 3.0f, kBrass);
    r.roundRect({lamp.x - 9.0f, lamp.y + 10.0f, 18.0f, 5.0f}, 2.0f, kBrass);

    // The pack: scroll tubes poking out of the top, a bedroll and buckled straps.
    for (int i = 0; i < 3; ++i) {
        const Vec2 low = at(-46.0f + i * 10.0f, 52.0f), high = at(-58.0f + i * 15.0f, 90.0f - (i == 1 ? -8.0f : 0.0f));
        r.line(low, high, 13.0f, kLine);
        r.line(low, high, 9.0f, i == 1 ? kPaper : kPaperShade);
        r.line(low + (high - low) * 0.62f, low + (high - low) * 0.74f, 10.0f, i == 1 ? kCloak : kRed);
        oval(high, 6.0f, 4.0f, kBrass);
    }
    const Vec2 pack[6] = {at(-62.0f, 4.0f), at(-66.0f, 44.0f), at(-52.0f, 62.0f), at(-22.0f, 60.0f), at(-14.0f, 38.0f), at(-18.0f, 4.0f)};
    shape(pack, 6, kHide);
    oval(at(-42.0f, 61.0f), 25.0f, 8.0f, rgb(0xA8485A), -0.06f);
    for (float dx : {-52.0f, -32.0f}) {
        r.line(at(dx, 52.0f), at(dx + 2.0f, 6.0f), 6.0f, kHideLit);
        r.roundRect({at(dx + 1.0f, 30.0f).x - 5.0f, at(dx, 30.0f).y - 4.0f, 10.0f, 9.0f}, 2.0f, kBrass);
    }

    // Talons, tail and the round body under a travelling cloak.
    for (float dx : {-8.0f, 12.0f}) {
        for (float toe : {-5.0f, 0.0f, 6.0f}) r.line(at(dx, 9.0f), at(dx + toe, 1.0f), 4.0f, rgb(0xE8963C));
    }
    oval(at(-18.0f, 13.0f), 13.0f, 6.0f, kDown, 0.5f);
    oval(at(2.0f, 32.0f), 24.0f, 27.0f, kDown);
    oval(at(8.0f, 29.0f), 15.0f, 20.0f, kCream);
    for (int row = 0; row < 3; ++row) {  // speckled breast
        for (int i = 0; i < 3 - (row == 2); ++i) {
            const Vec2 p = at(1.0f + i * 8.0f + (row % 2) * 4.0f, 38.0f - row * 8.0f);
            r.line({p.x - 3.0f, p.y - 2.0f}, {p.x, p.y + 2.0f}, 2.0f, kDown);
            r.line({p.x, p.y + 2.0f}, {p.x + 3.0f, p.y - 2.0f}, 2.0f, kDown);
        }
    }
    const Vec2 cloak[6] = {head(-14.0f, 52.0f), head(8.0f, 50.0f), at(-1.0f, 34.0f), at(-6.0f, 10.0f), at(-30.0f, 8.0f), at(-27.0f, 34.0f)};
    shape(cloak, 6, kCloak);
    r.line(at(-27.0f, 13.0f), at(-7.0f, 15.0f), 4.0f, kBrass);
    r.line(head(-12.0f, 46.0f), at(-22.0f, 20.0f), 3.0f, kCloakDark);
    oval(head(6.0f, 50.0f), 5.0f, 5.0f, kBrass);

    // Head: ear tufts, the heart of a face, great eyes behind brass spectacles.
    for (float side : {-1.0f, 1.0f}) {
        const Vec2 tuft[3] = {head(4.0f + side * 10.0f, 83.0f), head(4.0f + side * 36.0f, 96.0f), head(4.0f + side * 27.0f, 70.0f)};
        shape(tuft, 3, kDown);
    }
    oval(head(4.0f, 70.0f), 29.0f, 24.0f, kDown);
    for (float side : {-1.0f, 1.0f}) r.ellipse(head(6.0f + side * 11.0f, 69.0f), 14.5f, 15.0f, kCream);
    const bool blink = std::fmod(time + foot.x * 0.013f, 3.7f) < 0.13f;
    for (float side : {-1.0f, 1.0f}) {
        const Vec2 eye = head(6.0f + side * 11.5f, 70.0f);
        if (sold) {  // content: ^ ^
            r.line({eye.x - 6.0f, eye.y + 2.0f}, {eye.x, eye.y - 4.0f}, 3.5f, kLine);
            r.line({eye.x, eye.y - 4.0f}, {eye.x + 6.0f, eye.y + 2.0f}, 3.5f, kLine);
        } else if (blink) {
            r.line({eye.x - 6.0f, eye.y}, {eye.x + 6.0f, eye.y}, 3.5f, kLine);
        } else {
            r.ellipse(eye, 8.0f, 8.5f, rgb(0xFFB93C));
            const Vec2 pupil{eye.x + f * 2.0f, eye.y - lookUp * 2.0f};
            r.ellipse(pupil, 4.6f, 5.2f, kLine);
            r.ellipse({pupil.x - 1.5f, pupil.y - 2.0f}, 1.8f, 1.8f, kWhite);
        }
        r.ring(eye, 11.5f, 2.5f, kBrass);
    }
    r.line(head(3.0f, 72.0f), head(9.0f, 72.0f), 2.5f, kBrass);
    r.line(head(-17.0f, 68.0f), head(-8.0f, 50.0f), 1.5f, kBrass);  // spectacle chain
    const Vec2 beak[3] = {head(1.0f, 64.0f), head(12.0f, 64.0f), head(8.0f, 53.0f)};
    shape(beak, 3, rgb(0xF2A63E));

    // A broad surveyor's hat with a plume.
    const float sway = std::sin(time * 2.6f) * 3.0f;
    const Vec2 quillRoot = head(-10.0f, 96.0f), quillTip = head(-36.0f + sway, 118.0f);
    r.line(quillRoot, quillTip, 2.5f, kCream);
    const Vec2 plume = quillRoot + (quillTip - quillRoot) * 0.66f;
    oval(plume, 15.0f, 5.5f, rgb(0x6FE3CF), 0.75f);
    r.line(quillRoot, quillTip, 1.5f, kWhite);
    const Vec2 crown[6] = {head(-15.0f, 90.0f), head(-12.0f, 106.0f), head(-2.0f, 112.0f), head(14.0f, 110.0f), head(22.0f, 103.0f), head(23.0f, 90.0f)};
    shape(crown, 6, kHide);
    r.line(head(-13.0f, 95.0f), head(22.0f, 95.0f), 7.0f, kRed);
    oval(head(8.0f, 95.0f), 4.5f, 4.5f, kBrass);
    oval(head(4.0f, 89.0f), 37.0f, 6.0f, kHideLit, -0.05f);

    if (sold) {  // the chart rolled and tucked under a wing
        r.line(at(-2.0f, 22.0f), at(40.0f, 38.0f), 15.0f, kLine);
        r.line(at(-2.0f, 22.0f), at(40.0f, 38.0f), 11.0f, kPaper);
        r.line(at(17.0f, 29.0f), at(23.0f, 31.5f), 12.0f, kRed);
        oval(at(10.0f, 24.0f), 15.0f, 9.0f, kDown, -0.35f);
        return;
    }
    // The chart, held out below the chin and still being drawn.
    auto low = [&](float ahead, float up) { return at(ahead, up - 5.0f); };
    const Vec2 sheet[4] = {low(18.0f, 50.0f), low(62.0f, 45.0f), low(59.0f, 14.0f), low(16.0f, 18.0f)};
    r.glow(low(39.0f, 32.0f), 48.0f, kGlim.alpha(0.25f));
    shape(sheet, 4, kPaper);
    for (int side : {0, 1}) {  // curled ends
        const Vec2 a = sheet[side ? 1 : 0], b = sheet[side ? 2 : 3];
        r.line(a, b, 10.0f, kLine);
        r.line(a, b, 6.5f, kPaperShade);
    }
    const Vec2 route[6] = {low(23.0f, 25.0f), low(28.0f, 32.0f), low(34.0f, 29.0f), low(39.0f, 37.0f), low(45.0f, 34.0f), low(49.0f, 27.0f)};
    for (int i = 0; i < 5; ++i) r.line(route[i], route[i] + (route[i + 1] - route[i]) * 0.65f, 2.5f, kCloakDark);
    for (float dx : {26.0f, 34.0f}) {  // little mountains
        r.line(low(dx, 38.0f), low(dx + 4.0f, 45.0f), 2.0f, kHide);
        r.line(low(dx + 4.0f, 45.0f), low(dx + 8.0f, 38.0f), 2.0f, kHide);
    }
    r.line(low(48.0f, 24.0f), low(55.0f, 31.0f), 3.5f, kRed);
    r.line(low(48.0f, 31.0f), low(55.0f, 24.0f), 3.5f, kRed);
    r.ring(low(49.0f, 39.0f), 4.5f, 1.5f, kHide);
    oval(low(15.0f, 27.0f), 13.0f, 8.0f, kDown, -0.3f);  // the wing holding it
    // The other wing, scribbling with a quill.
    const float scratch = std::sin(time * 11.0f) * 3.0f * (std::sin(time * 1.9f) > -0.3f ? 1.0f : 0.0f);
    const Vec2 nib = low(44.0f + scratch, 33.0f), end = low(58.0f + scratch * 1.6f, 64.0f);
    r.line(nib, end, 2.5f, kLine);
    oval(nib + (end - nib) * 0.72f, 12.0f, 4.5f, kWhite, -1.1f);
    r.line(nib, end, 1.5f, kPaperShade);
    oval(nib + (end - nib) * 0.28f, 8.0f, 6.0f, kDown);
    // Motes of wet, glowing ink drifting off the page.
    for (int i = 0; i < 4; ++i) {
        const float t = std::fmod(time * 0.55f + i * 0.25f, 1.0f);
        const Vec2 mote = low(26.0f + i * 10.0f + std::sin(t * 7.0f + i) * 5.0f, 44.0f + t * 44.0f);
        r.ellipse(mote, 3.0f * (1.0f - t) + 1.0f, 3.0f * (1.0f - t) + 1.0f, kGlim.alpha(std::sin(t * kPi)));
    }
}

// Bells to ring between, the mapmaker, levers and the trial braziers.
void drawSites(Renderer& r, const EmberGame& game, Vec2 camera, float time) {
    const World& world = game.world();
    auto visible = [&](float x, float y) {
        return x > camera.x - 4.0f && x < camera.x + Renderer::kWidth / T + 4.0f && y > camera.y - 4.0f &&
               y < camera.y + Renderer::kHeight / T + 4.0f;
    };
    for (int i = 0; i < static_cast<int>(world.waystones().size()); ++i) {
        const Site& s = world.waystones()[i];
        if (!visible(s.x, s.y)) continue;
        const Vec2 foot{(s.x + 0.5f) * T, (s.y + 1.0f) * T};
        const bool lit = game.waystoneLit(i);
        const float swing = lit && game.atWaystone() == i ? std::sin(time * 4.0f) * 0.12f : 0.0f;
        const Color stone = rgb(0x6A6478), bronze = lit ? rgb(0xD9A94F) : rgb(0x7A6A52);
        if (lit) r.glow({foot.x, foot.y - 70.0f}, 150.0f, rgb(0xFFD36B).alpha(0.25f));
        for (float side : {-1.0f, 1.0f}) r.roundRect({foot.x + side * 46.0f - 8.0f, foot.y - 118.0f, 16.0f, 118.0f}, 6.0f, stone);
        r.roundRect({foot.x - 62.0f, foot.y - 128.0f, 124.0f, 18.0f}, 8.0f, stone);
        const Vec2 pivot{foot.x, foot.y - 112.0f};
        const Vec2 down = fromAngle(kPi * 0.5f + swing), side{down.y, -down.x};
        const Vec2 bell[4] = {pivot + down * 10.0f - side * 17.0f, pivot + down * 10.0f + side * 17.0f,
                              pivot + down * 66.0f + side * 33.0f, pivot + down * 66.0f - side * 33.0f};
        r.line(pivot, pivot + down * 14.0f, 6.0f, kInk);
        r.ellipse(pivot + down * 20.0f, 19.0f, 16.0f, bronze);
        r.polygon(bell, 4, bronze);
        r.line(bell[3], bell[2], 9.0f, mix(bronze, kWhite, 0.3f));
        r.ellipse(pivot + down * 75.0f, 7.0f, 7.0f, kInk);
        if (lit) drawFlame(r, pivot + down * 52.0f, 16.0f, time, kFire, kFireHot);
    }
    for (const Site& s : world.mapmakers()) {
        if (!visible(s.x, s.y)) continue;
        const bool met = game.mapped(s.region);
        const Vec2 foot{(s.x + 0.5f) * T, (s.y + 1.0f) * T};
        const float bob = std::sin(time * 2.0f + s.x) * 2.0f;
        const Vec2 hero = game.hero().position;
        drawMapmaker(r, foot, hero.x < s.x + 0.5f ? -1.0f : 1.0f, clampf((s.y + 1.0f - hero.y) / 4.0f, -1.0f, 1.0f), met, time);
        if (!met) {  // what the map costs, on a tag over its head
            const Vec2 tag{foot.x, foot.y - 152.0f + bob * 2.0f};
            char price[12];
            std::snprintf(price, sizeof(price), "%d", EmberGame::kMapCost);
            r.roundRect({tag.x - 46.0f, tag.y - 21.0f, 92.0f, 42.0f}, 21.0f, kInk.alpha(0.85f));
            drawGem(r, {tag.x - 22.0f, tag.y}, 30.0f);
            r.text(TextStyle::Caption, price, tag.x + 14.0f, tag.y, kWhite, Align::Center);
        }
    }
    for (int i = 0; i < static_cast<int>(world.levers().size()); ++i) {
        const Lever& l = world.levers()[i];
        if (!visible(l.x, l.y)) continue;
        const Vec2 foot{(l.x + 0.5f) * T, (l.y + 1.0f) * T};
        const bool pulled = game.leverPulled(i);
        const Vec2 knob = foot + Vec2{pulled ? 24.0f : -24.0f, -44.0f};
        r.line(foot + Vec2{0.0f, -10.0f}, knob, 9.0f, rgb(0x8C7A5A));
        r.ellipse(knob, 11.0f, 11.0f, pulled ? kGlim : kThreat);
        r.glow(knob, 36.0f, (pulled ? kGlim : kThreat).alpha(0.4f));
        r.roundRect({foot.x - 24.0f, foot.y - 16.0f, 48.0f, 16.0f}, 6.0f, rgb(0x5B6478));
    }
    for (int i = 0; i < static_cast<int>(world.trials().size()); ++i) {
        const Trial& t = world.trials()[i];
        if (!visible(t.x, t.y)) continue;
        const Vec2 foot{(t.x + 0.5f) * T, (t.y + 1.0f) * T};
        const bool done = game.trialDone(i), live = game.activeTrial() == i;
        const Color iron = rgb(0x4A3F52);
        for (float side : {-1.0f, 0.0f, 1.0f}) r.line({foot.x + side * 10.0f, foot.y - 36.0f}, {foot.x + side * 30.0f, foot.y - 3.0f}, 8.0f, iron);
        r.ellipse({foot.x, foot.y - 46.0f}, 36.0f, 17.0f, iron);
        r.roundRect({foot.x - 42.0f, foot.y - 58.0f, 84.0f, 12.0f}, 5.0f, rgb(0xB08A58));
        const float tall = live ? 70.0f : done ? 30.0f : 16.0f;
        const Color outer = done ? rgb(0x3FB8FF) : kThreat;
        r.glow({foot.x, foot.y - 70.0f}, live ? 190.0f : 90.0f, outer.alpha(0.3f));
        drawFlame(r, {foot.x, foot.y - 58.0f}, tall, time, outer, done ? rgb(0xCFF6FF) : kFireHot);
        if (!done && !live) {  // the prize, hanging over it
            const Vec2 at{foot.x, foot.y - 128.0f + std::sin(time * 2.5f) * 6.0f};
            r.ellipse(at, 34.0f, 34.0f, kThreat);
            r.ellipse(at, 30.0f, 30.0f, kInk);
            drawRelicIcon(r, static_cast<Relic>(t.reward), at, 44.0f, time);
        }
    }
}

}  // namespace

void drawFeatures(Renderer& r, const EmberGame& game, Vec2 camera, float time) {
    const World& world = game.world();
    const float x0 = camera.x - 4.0f, y0 = camera.y - 4.0f;
    const float x1 = camera.x + Renderer::kWidth / T + 4.0f, y1 = camera.y + Renderer::kHeight / T + 4.0f;
    auto visible = [&](float x, float y) { return x > x0 && x < x1 && y > y0 && y < y1; };
    drawDrafts(r, world, camera, time);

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

    drawSites(r, game, camera, time);

    for (int i = 0; i < static_cast<int>(world.chests().size()); ++i) {
        const Chest& c = world.chests()[i];
        if (!visible(c.x, c.y)) continue;
        const Vec2 foot{(c.x + 0.5f) * T, (c.y + 1.0f) * T};
        const bool open = game.chestOpen(i);
        if (c.loot == Loot::Wick) {  // a lost light shut in a jar
            if (!open) r.glow({foot.x, foot.y - 30.0f}, 90.0f, kFire.alpha(0.35f));
            r.roundRect({foot.x - 22.0f, foot.y - 50.0f, 44.0f, 50.0f}, 14.0f, kWhite.alpha(0.16f));
            r.roundRectOutline({foot.x - 22.0f, foot.y - 50.0f, 44.0f, 50.0f}, 14.0f, 3.0f, kWhite.alpha(0.5f));
            r.roundRect({foot.x - 16.0f, foot.y - 58.0f, 32.0f, 10.0f}, 4.0f, rgb(0x8C7A5A));
            if (!open) drawWickIcon(r, {foot.x, foot.y - 24.0f + std::sin(time * 3.0f + i) * 3.0f}, 44.0f, time + i);
            continue;
        }
        const bool power = c.loot != Loot::Perk && c.loot != Loot::Vigor;
        const Color trim = c.loot == Loot::Slam || c.loot == Loot::Dash ? kGlim
                           : c.loot == Loot::Ward                      ? artColor(Art::Ward)
                           : c.loot == Loot::Hush                      ? artColor(Art::Hush)
                           : c.loot == Loot::Lance                     ? artColor(Art::Lance)
                           : c.loot == Loot::Vigor                     ? kThreat
                           : c.loot == Loot::Relic                     ? kFireHot
                                                                       : theme::kGold;
        if (!open) r.glow({foot.x, foot.y - 30.0f}, power ? 170.0f : 90.0f, trim.alpha(power ? 0.4f : 0.25f));
        const float bob = std::sin(time * 2.5f + i) * 6.0f;
        if (power) {  // a shrine: what it teaches floats over a plinth
            r.roundRect({foot.x - 38.0f, foot.y - 22.0f, 76.0f, 22.0f}, 6.0f, rgb(0x5B6478));
            if (!open) {
                const Vec2 at{foot.x, foot.y - 80.0f + bob};
                r.ellipse(at, 44.0f, 44.0f, trim);
                r.ellipse(at, 39.0f, 39.0f, kInk);
                if (c.loot == Loot::Relic) drawRelicIcon(r, static_cast<Relic>(c.extra), at, 56.0f, time);
                else drawLootIcon(r, c.loot, at, 60.0f, time);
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

namespace {

// One feather: a long leaf from `base` along `dir`, outlined, its end dipped in `tip`.
void feather(Renderer& r, Vec2 base, Vec2 dir, float length, float width, Color body, Color tip, Color edge) {
    const Vec2 n{-dir.y, dir.x};
    auto at = [&](float along, float across) { return base + dir * (length * along) + n * (width * across); };
    const Vec2 rim[7] = {at(-0.04f, 0.55f), at(0.4f, 0.7f),   at(0.82f, 0.52f), at(1.06f, 0.0f),
                         at(0.78f, -0.52f), at(0.35f, -0.65f), at(-0.04f, -0.55f)};
    r.polygon(rim, 7, edge);
    const Vec2 fill[6] = {at(0.0f, 0.36f), at(0.42f, 0.5f), at(0.8f, 0.34f),
                          at(0.98f, 0.0f), at(0.72f, -0.36f), at(0.0f, -0.36f)};
    r.polygon(fill, 6, body);
    const Vec2 dipped[5] = {at(0.6f, 0.44f), at(0.8f, 0.34f), at(0.98f, 0.0f), at(0.72f, -0.36f), at(0.52f, -0.4f)};
    r.polygon(dipped, 5, tip);
    r.line(at(0.04f, 0.0f), at(0.78f, 0.0f), 1.8f, kWhite.alpha(0.55f));
}

}  // namespace

void drawWings(Renderer& r, Vec2 middle, float age) {
    if (age >= kWingLife) return;
    // They burst open raised, beat down hard, then ease back and fade.
    const float open = saturate(age / 0.09f);
    const float down = saturate((age - 0.09f) / 0.2f), back = saturate((age - 0.29f) / 0.31f);
    const float lift = 0.95f - 1.35f * down * down * (3.0f - 2.0f * down) + 0.6f * back;
    const float size = 0.45f + 0.55f * open;

    r.push();
    r.fade(saturate((kWingLife - age) / 0.22f));
    r.glow({middle.x, middle.y - 14.0f}, 130.0f * size, kFire.alpha(0.4f));
    constexpr Color kEdge = rgb(0x5A2030);
    for (float side : {-1.0f, 1.0f}) {
        auto aim = [&](float angle) { return Vec2{side * std::cos(angle), -std::sin(angle)}; };
        const Vec2 shoulder{middle.x + side * 14.0f, middle.y - 4.0f};
        const Vec2 elbow = shoulder + aim(lift + 0.45f) * (30.0f * size);
        const Vec2 wrist = elbow + aim(lift * 1.25f - 0.05f) * (28.0f * size);
        // Long flight feathers fan from the outer arm, from the tip inward.
        for (int i = 6; i >= 0; --i) {
            const float t = i / 6.0f;  // 0 inner, 1 the very tip
            const Vec2 root = elbow + (wrist - elbow) * t;
            const float angle = lift * (0.35f + 0.75f * t) - 1.25f * (1.0f - t) - 0.1f;
            feather(r, root, aim(angle), (36.0f + 30.0f * t) * size, 15.0f * size, rgb(0xFFB04A), kThreat, kEdge);
        }
        for (int i = 3; i >= 0; --i) {  // secondaries on the inner arm
            const float t = i / 3.0f;
            feather(r, shoulder + (elbow - shoulder) * t, aim(lift * 0.3f - 1.35f + 0.25f * t),
                    (30.0f + 8.0f * t) * size, 14.0f * size, rgb(0xFFD36B), rgb(0xFF7A45), kEdge);
        }
        for (int i = 4; i >= 0; --i) {  // small soft ones over the roots
            const float t = i / 4.0f;
            const Vec2 root = t < 0.5f ? shoulder + (elbow - shoulder) * (t * 2.0f) : elbow + (wrist - elbow) * (t * 2.0f - 1.0f);
            feather(r, root, aim(lift * 0.6f - 0.95f + 0.4f * t), 21.0f * size, 12.0f * size, rgb(0xFFF3D2),
                    rgb(0xFFE29A), rgb(0xC9703C));
        }
        r.line(shoulder, elbow, 10.0f * size, kEdge);
        r.line(elbow, wrist, 9.0f * size, kEdge);
        r.line(shoulder, elbow, 5.5f * size, rgb(0xFFF3D2));
        r.line(elbow, wrist, 4.5f * size, rgb(0xFFF3D2));
        r.ellipse(wrist, 4.0f * size, 4.0f * size, rgb(0xFFF3D2));
    }
    r.pop();
}

void drawGlider(Renderer& r, Vec2 feet, float open, float tilt, float time) {
    if (open <= 0.01f) return;
    constexpr Color kSkin = rgb(0xCFE6F2), kShade = rgb(0x93B8DA), kSpot = rgb(0x3C5480),
                    kEdge = rgb(0x2E3A5C), kCord = rgb(0xD9A94F);
    const float s = std::sin(tilt), c = std::cos(tilt);
    const Vec2 pivot{feet.x, feet.y - 40.0f};
    // u across from the middle, v down from the wing's spine.
    auto at = [&](float u, float v) {
        const float flutter = std::sin(time * 9.0f + u * 0.05f) * 3.5f * (u * u) / 8100.0f;
        const float x = u * (0.25f + 0.75f * open), y = -66.0f - 22.0f * open + v + flutter;
        return Vec2{pivot.x + x * c - y * s, pivot.y + x * s + y * c};
    };
    r.push();
    r.fade(saturate(open * 2.0f));
    // Air rushing up past both wingtips.
    for (int i = 0; i < 6; ++i) {
        const float t = std::fmod(time * 1.9f + i * 0.37f, 1.0f);
        const float x = feet.x + (i % 2 ? 1.0f : -1.0f) * (52.0f + i * 11.0f);
        const float y = feet.y + 10.0f - t * 150.0f;
        r.line({x, y}, {x, y - 24.0f - i * 2.0f}, 3.0f, kWhite.alpha(0.55f * open * std::sin(t * kPi)));
    }
    r.glow(at(0.0f, -10.0f), 120.0f * open, kSkin.alpha(0.22f));

    // Cords down to a pair of little hands.
    for (float side : {-1.0f, 1.0f}) {
        const Vec2 hand{feet.x + side * 26.0f, feet.y - 34.0f};
        for (float u : {22.0f, 68.0f}) r.line(at(side * u, 2.0f), hand, 2.4f, kCord);
        r.ellipse(hand, 7.5f, 7.0f, rgb(0x3A2230));
        r.ellipse(hand, 5.2f, 4.7f, kWax);
    }

    constexpr int kParts = 6;
    constexpr float kU[kParts + 1] = {0.0f, 18.0f, 36.0f, 54.0f, 70.0f, 84.0f, 94.0f};
    constexpr float kTop[kParts + 1] = {-24.0f, -33.0f, -37.0f, -34.0f, -27.0f, -15.0f, 2.0f};
    constexpr float kLow[kParts + 1] = {8.0f, -2.0f, 3.0f, -3.0f, 5.0f, 3.0f, 8.0f};
    for (float side : {-1.0f, 1.0f}) {
        for (int i = 0; i < kParts; ++i) {
            const Vec2 a = at(side * kU[i], kTop[i]), b = at(side * kU[i + 1], kTop[i + 1]);
            const Vec2 d = at(side * kU[i], kLow[i]), e = at(side * kU[i + 1], kLow[i + 1]);
            r.quad(a, b, e, d, kSkin);
            r.quad(at(side * kU[i], kLow[i] * 0.4f - 5.0f), at(side * kU[i + 1], kLow[i + 1] * 0.4f - 5.0f), e, d, kShade);
        }
        for (float u : {30.0f, 60.0f, 86.0f}) r.line(at(side * 3.0f, -14.0f), at(side * u, u > 80.0f ? 2.0f : 0.0f), 2.0f, kWhite.alpha(0.8f));
        for (int i = 0; i < kParts; ++i) {
            r.line(at(side * kU[i], kTop[i]), at(side * kU[i + 1], kTop[i + 1]), 4.5f, kEdge);
            r.line(at(side * kU[i], kLow[i]), at(side * kU[i + 1], kLow[i + 1]), 3.0f, kEdge);
        }
        const Vec2 eye = at(side * 49.0f, -18.0f);
        r.ellipse(eye, 11.0f * open, 10.0f, kSpot);
        r.ellipse(eye, 6.5f * open, 6.0f, rgb(0xFFD36B));
        r.ellipse(eye, 3.2f * open, 3.0f, kSpot);
        r.ellipse(at(side * 74.0f, -11.0f), 4.0f * open, 4.0f, kSpot);
    }
    // The spine, furred, with its two feelers.
    r.line(at(0.0f, -28.0f), at(0.0f, 10.0f), 11.0f, kEdge);
    r.line(at(0.0f, -26.0f), at(0.0f, 7.0f), 6.0f, rgb(0xF6FBFF));
    for (float side : {-1.0f, 1.0f}) {
        r.line(at(0.0f, -28.0f), at(side * 12.0f, -45.0f), 2.5f, kEdge);
        r.ellipse(at(side * 12.0f, -45.0f), 3.5f, 3.5f, kEdge);
    }
    r.pop();
}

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
    static const Color kSkins[kRegionCount] = {rgb(0xD9A441), rgb(0xE86FB0), rgb(0x6FA8D8), rgb(0x3FB8A0),
                                               rgb(0x8C7BE8), rgb(0xD9604C), rgb(0xA04FC4)};
    Color skin = kSkins[std::max(0, std::min<int>(region, kHeart))];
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
        case Foe::Puffcap: {
            const float swell = e.state == 1 ? saturate(1.0f - e.timer / 0.8f) : 0.0f;
            const float step = e.state == 0 ? std::sin(time * 8.0f + e.index * 2.0f) * 4.0f : 0.0f;
            const float shake = swell * std::sin(time * 50.0f) * 3.0f;
            r.ellipse({c.x - 10.0f + step, c.y + h - 5.0f}, 9.0f, 6.0f, dark);
            r.ellipse({c.x + 10.0f - step, c.y + h - 5.0f}, 9.0f, 6.0f, dark);
            r.roundRect({c.x - w * 0.55f, c.y - 2.0f, w * 1.1f, h - 2.0f}, 11.0f, kWax);
            const Vec2 cap{c.x + shake, c.y - h * 0.34f};
            r.ellipse(cap, w * (1.15f + 0.35f * swell), h * (0.62f + 0.3f * swell), skin);
            r.ellipse({cap.x - w * 0.55f, cap.y - 3.0f}, 6.0f + 3.0f * swell, 5.0f, kWax);
            r.ellipse({cap.x + w * 0.45f, cap.y - 9.0f}, 8.0f + 3.0f * swell, 6.0f, kWax);
            r.ellipse({cap.x + w * 0.1f, cap.y - h * 0.4f}, 5.0f, 4.0f, kWax);
            eyes(r, {c.x + f * 5.0f, c.y + h * 0.28f}, 7.0f, 3.5f, 0.0f, kInk);
            break;
        }
        case Foe::Leaper: {
            const float angle = e.state == 1 ? std::atan2(e.velocity.y, std::fabs(e.velocity.x) + 0.01f) * f : 0.0f;
            const Vec2 along = fromAngle(angle) * static_cast<float>(f), side{-along.y, along.x};
            const float flick = std::sin(time * 14.0f + e.index) * 7.0f;
            const Vec2 tail = c - along * (w * 0.8f);
            triangle(r, tail, tail - along * 22.0f + side * (16.0f + flick), tail - along * 22.0f - side * (16.0f - flick), dark);
            r.ellipse(c, w * 1.05f, h * 0.85f, skin, angle);
            triangle(r, c - side * (h * 0.6f), c - along * 16.0f - side * (h * 1.35f), c - along * 14.0f, dark);
            r.ellipse(c + side * 6.0f, w * 0.7f, h * 0.3f, mix(skin, kWax, 0.55f), angle);
            r.ellipse(c + along * (w * 0.55f) - side * 3.0f, 7.0f, 7.0f, eye);
            r.ellipse(c + along * (w * 0.62f) - side * 3.0f, 3.0f, 3.0f, kInk);
            break;
        }
        case Foe::Diver: {
            const bool stoop = e.state == 2, mark = e.state == 1;
            const float flap = stoop ? -h : std::sin(time * (mark ? 30.0f : 11.0f) + e.index) * h;
            if (mark) {  // where it is about to strike
                const Vec2 aim = px(e.aim);
                for (int i = 1; i < 7; ++i) r.ellipse(lerp(c, aim, i / 7.0f), 4.0f, 4.0f, kThreat.alpha(0.7f));
                r.ring(aim, 16.0f, 4.0f, kThreat);
            }
            for (float side : {-1.0f, 1.0f}) {
                triangle(r, {c.x + side * w * 0.3f, c.y - 6.0f}, {c.x + side * w * 2.1f, c.y - flap - 10.0f},
                         {c.x + side * w * 0.9f, c.y + h * 0.3f}, dark);
            }
            r.ellipse(c, w * 0.7f, h * 0.9f, skin);
            triangle(r, {c.x - 7.0f, c.y + 4.0f}, {c.x + 7.0f, c.y + 4.0f}, {c.x + f * 6.0f, c.y + h + 12.0f}, kFireHot);
            eyes(r, {c.x + f * 3.0f, c.y - 5.0f}, 7.0f, 4.0f, 0.0f, mark ? kThreat : eye);
            break;
        }
        case Foe::Sentry: {
            const float charge = e.state == 1 ? saturate(1.0f - e.timer / 0.7f) : 0.0f;
            const float ground = c.y + h;
            r.glow(c, w * (1.8f + charge), skin.alpha(0.3f + 0.4f * charge));
            triangle(r, {c.x - w, ground}, {c.x - w * 0.95f, c.y - h * 0.5f}, {c.x - w * 0.2f, ground}, dark);
            triangle(r, {c.x + w * 0.2f, ground}, {c.x + w * 0.95f, c.y - h * 0.7f}, {c.x + w, ground}, dark);
            r.quad({c.x, c.y - h * 1.2f}, {c.x + w * 0.62f, c.y - h * 0.1f}, {c.x, ground}, {c.x - w * 0.62f, c.y - h * 0.1f},
                   skin);
            triangle(r, {c.x, c.y - h * 1.2f}, {c.x - w * 0.62f, c.y - h * 0.1f}, {c.x, c.y - h * 0.1f},
                     mix(skin, kWhite, 0.35f));
            r.ellipse({c.x, c.y - h * 0.15f}, 12.0f + 4.0f * charge, 9.0f + 3.0f * charge, kInk);
            r.ellipse({c.x + f * 3.0f, c.y - h * 0.15f}, 5.0f + 3.0f * charge, 5.0f + 3.0f * charge, charge > 0.0f ? kThreat : eye);
            break;
        }
        case Foe::Count: break;
    }
    // No bar: a hurt one cracks open, and a badly hurt one spills and sputters.
    const float harm = 1.0f - saturate(e.hp / e.maxHp);
    if (harm > 0.04f) {
        static constexpr float kCut[4][2] = {{-0.4f, -0.35f}, {0.35f, 0.25f}, {0.15f, -0.55f}, {-0.2f, 0.4f}};
        const int cuts = 1 + static_cast<int>(harm * 3.5f);
        for (int i = 0; i < std::min(cuts, 4); ++i) {
            const Vec2 a = c + Vec2{kCut[i][0] * w, kCut[i][1] * h};
            const Vec2 m = a + Vec2{w * 0.22f, h * 0.2f}, b = m + Vec2{-w * 0.04f, h * 0.24f};
            for (const bool ink : {true, false}) {
                const Color color = ink ? kInk : rgb(0xFFE08A);
                r.line(a, m, ink ? 8.0f : 3.0f, color);
                r.line(m, b, ink ? 7.0f : 2.0f, color);
            }
        }
        if (harm > 0.6f) {
            r.glow(c, w * 1.6f, kThreat.alpha(0.25f + 0.25f * std::sin(time * 14.0f)));
            for (int i = 0; i < 4; ++i) {
                const float t = std::fmod(time * 1.4f + i * 0.27f, 1.0f);
                r.ellipse({c.x + (i - 1.5f) * w * 0.4f, lerp(c.y, c.y + h, t * t)}, 4.0f, 6.0f, kThreat.alpha(1.0f - t * t));
            }
        }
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
        case HazardKind::Snuff:
        case HazardKind::Smoke:
        case HazardKind::Lantern:
        case HazardKind::Rend:
        case HazardKind::Maw:
            drawSnufferHazard(r, h, time);
            break;
        case HazardKind::Cog:
        case HazardKind::Breath:
            drawForgeHazard(r, h, time);
            break;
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
            if (h.angle != 0.0f) drawFissure(r, h, time);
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
        case HazardKind::Vine:
        case HazardKind::Snap:
            drawBrambleHazard(r, h, time);
            break;
        case HazardKind::Beam:
        case HazardKind::Splinter:
        case HazardKind::Spire:
            drawPrismHazard(r, h, time);
            break;
        case HazardKind::Arc: drawArc(r, h, time); break;
        case HazardKind::Wave: {
            if (h.angle > 0.5f && active) {
                drawGrit(r, h, time);
                break;
            }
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
            if (h.angle > 0.5f) {  // a crystal from the Warden's crown
                drawPrismHazard(r, h, time);
            } else if (!active) {
                r.ellipse(p, size * warn, size * warn, kThreat.alpha(0.18f));
                r.ring(p, size, 5.0f, kThreat.alpha(0.35f + 0.5f * blink));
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
        case Shot::Seed: {  // a fanged pod, tumbling
            r.glow(c, radius * 2.6f, rgb(0xC8FF4A).alpha(0.45f));
            r.line(c - p.velocity * 2.5f, c, radius * 0.6f, rgb(0x8BBF3C).alpha(0.5f));
            const float spin = time * 9.0f;
            for (int i = 0; i < 6; ++i) {
                const Vec2 d = fromAngle(spin + i * kTau / 6), n{-d.y, d.x};
                r.quad(c + n * 5.0f, c + d * (radius * 1.7f), c + d * (radius * 1.7f), c - n * 5.0f, rgb(0xD9C9A0));
            }
            r.ellipse(c, radius * 1.15f, radius * 1.15f, kInk);
            r.ellipse(c, radius * 0.95f, radius * 0.95f, rgb(0x6C1435));
            r.ellipse(c, radius * 0.75f, radius * 0.24f, rgb(0xC8FF4A), spin);
            break;
        }
        case Shot::Shard: {  // a sliver of crystal, point first
            const Vec2 d = fromAngle(angle), n{-d.y, d.x};
            const Vec2 tip = c + d * (radius * 2.3f), tail = c - d * (radius * 2.3f);
            r.line(c - p.velocity * 3.0f, c, radius * 0.7f, rgb(0x8A6CF0).alpha(0.4f));
            r.glow(c, radius * 2.8f, rgb(0xB45CE0).alpha(0.55f));
            r.quad(tip + d * 5.0f, c + n * (radius * 0.9f + 4.0f), tail - d * 5.0f, c - n * (radius * 0.9f + 4.0f), kInk);
            r.triangle(tip, c + n * (radius * 0.9f), tail, rgb(0xEEF1FF));
            r.triangle(tip, tail, c - n * (radius * 0.9f), rgb(0x7F8CFF));
            break;
        }
        case Shot::Anvil: drawIngot(r, p, time); break;
        case Shot::Feather: drawQuill(r, c, radius, angle); break;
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
