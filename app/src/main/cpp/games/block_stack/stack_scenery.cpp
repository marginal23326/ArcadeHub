#include "games/block_stack/stack_scenery.h"

#include <cmath>
#include <cstdint>

#include "games/block_stack/block_stack_game.h"

namespace stack {

namespace {

constexpr float W = Renderer::kWidth;
constexpr float H = Renderer::kHeight;

const Zone kZones[BlockStackGame::kZoneStyles] = {
    {"SEA",
     rgb(0x1B2150), rgb(0x6B4273), rgb(0xF08C6A), rgb(0xFFB070), rgb(0xFFE3A3), 10.0f, 2.6f, 0.60f, 0.93f},
    {"CLOUDS",
     rgb(0x123A7A), rgb(0x2F6DB8), rgb(0x8CC4EC), rgb(0x8FE3FF), rgb(0xFFF4C4), 188.0f, 3.0f, 0.40f, 0.97f},
    {"SUNSET",
     rgb(0x35174F), rgb(0xA23E66), rgb(0xF7A84A), rgb(0xFFD15C), rgb(0xFFF0B0), 336.0f, 3.4f, 0.54f, 0.98f},
    {"STORM",
     rgb(0x0A0F1E), rgb(0x1D2945), rgb(0x46587A), rgb(0x9DB8FF), rgb(0xFFD36B), 222.0f, 2.4f, 0.38f, 0.80f},
    {"NIGHT",
     rgb(0x030716), rgb(0x0A1E38), rgb(0x12545A), rgb(0x6CF2C2), rgb(0xD6FFF0), 152.0f, 3.2f, 0.46f, 0.88f},
    {"SPACE",
     rgb(0x01020A), rgb(0x071034), rgb(0x1B3E86), rgb(0x8AB4FF), rgb(0xFFB45C), 214.0f, 1.6f, 0.20f, 0.92f},
    {"GALAXY",
     rgb(0x0C0319), rgb(0x2A0A45), rgb(0x66165C), rgb(0xFF8AE2), rgb(0x9FF6FF), 278.0f, 4.0f, 0.55f, 0.96f},
};

float wrap(float v, float span) {
    const float m = std::fmod(v, span);
    return m < 0.0f ? m + span : m;
}

void band(Renderer& r, float y0, float y1, Color top, Color bottom) {
    if (y1 <= 0.0f || y0 >= H) return;
    r.verticalGradient({0.0f, y0, W, y1 - y0}, top, bottom);
}

void flatQuad(Renderer& r, Vec2 a, Vec2 b, Vec2 c, Vec2 d, Color color) {
    const Vec2 p[4] = {a, b, c, d};
    const Color k[4] = {color, color, color, color};
    r.shadedQuad(p, k);
}

void stars(Renderer& r, float altitude, float time, int count, float strength) {
    for (int i = 0; i < count; ++i) {
        const float x = hash01(i * 7 + 1) * W;
        const float y = wrap(hash01(i * 7 + 2) * H + altitude * (0.02f + 0.03f * hash01(i * 7 + 3)), H);
        const float twinkle = 0.55f + 0.45f * std::sin(time * (1.0f + 2.0f * hash01(i * 7 + 4)) + i);
        const float size = i % 11 == 0 ? 5.0f : 3.0f;
        r.rect({x, y, size, size}, rgb(0xDDE8FF).alpha(twinkle * strength));
    }
}

void cloud(Renderer& r, float x, float y, float size, Color color) {
    r.ellipse({x, y}, size, size * 0.34f, color);
    r.ellipse({x - size * 0.45f, y - size * 0.12f}, size * 0.48f, size * 0.34f, color);
    r.ellipse({x + size * 0.12f, y - size * 0.26f}, size * 0.56f, size * 0.42f, color);
    r.ellipse({x + size * 0.62f, y + size * 0.02f}, size * 0.44f, size * 0.26f, color);
}

void clouds(Renderer& r, float altitude, float time, int count, int seed, Color color, float scale) {
    for (int i = 0; i < count; ++i) {
        const int s = seed + i * 13;
        const float depth = 0.5f + hash01(s) * 0.5f;
        const float x = wrap(hash01(s + 1) * (W + 500.0f) + time * 18.0f * depth, W + 500.0f) - 250.0f;
        const float y = wrap(hash01(s + 2) * 1300.0f + altitude * 0.3f * depth, 1300.0f) - 140.0f;
        cloud(r, x, y, (90.0f + hash01(s + 3) * 90.0f) * depth * scale, color.alpha(depth));
    }
}

// A row of buildings standing on `base`.
void skyline(Renderer& r, float base, float scale, int seed, Color body, Color light, float time) {
    float x = -20.0f;
    for (int i = 0; x < W; ++i) {
        const int s = seed + i * 17;
        const float width = (50.0f + hash01(s) * 70.0f) * scale;
        const float height = (60.0f + hash01(s + 1) * 200.0f) * scale;
        r.rect({x, base - height, width, height}, body);
        if (i % 3 == 0) r.rect({x + width * 0.42f, base - height - 28.0f * scale, 6.0f, 28.0f * scale}, body);
        for (int k = 0; k < 5; ++k) {
            const int w = s + 40 + k * 3;
            if (hash01(w) < 0.45f) continue;
            const float wx = x + 8.0f + hash01(w + 1) * (width - 24.0f);
            const float wy = base - height + 12.0f + hash01(w + 2) * (height - 30.0f);
            const float blink = hash01(w) > 0.93f ? 0.5f + 0.5f * std::sin(time * 2.0f + w) : 1.0f;
            r.rect({wx, wy, 8.0f * scale, 11.0f * scale}, light.alpha(blink * 0.75f));
        }
        x += width + 4.0f;
    }
}

void harbor(Renderer& r, float altitude, float time, bool ground) {
    const float sunY = 700.0f + altitude * 0.12f;
    if (sunY < H + 300.0f) {
        r.light({1520.0f, sunY}, 330.0f, 300.0f, rgb(0xFF9A5A).alpha(0.45f));
        r.circle({1520.0f, sunY}, 96.0f, rgb(0xFFD9A0));
    }
    clouds(r, altitude, time, 4, 300, rgb(0xF2A28C).alpha(0.35f), 0.9f);
    stars(r, altitude, time, 24, 0.45f);
    if (!ground) return;
    const float far = 870.0f + altitude * 0.35f;
    if (far - 300.0f < H) skyline(r, far, 1.0f, 11, rgb(0x67416B), rgb(0xFFCE94), time);
    const float near = 930.0f + altitude * 0.6f;
    if (near - 200.0f < H) skyline(r, near, 0.62f, 97, rgb(0x3B2852), rgb(0xFFE0A8), time);
    const float water = 930.0f + altitude * 0.6f;
    if (water < H) {
        band(r, water, H, rgb(0x52355F), rgb(0x1C1A3E));
        for (int i = 0; i < 26; ++i) {
            const float y = water + 10.0f + hash01(i * 5 + 2) * 140.0f;
            const float x = wrap(hash01(i * 5 + 3) * W + time * (10.0f + i % 5 * 4.0f), W + 200.0f) - 100.0f;
            const bool glint = std::fabs(x - 1520.0f) < 160.0f;
            r.rect({x, y, 40.0f + hash01(i * 5 + 4) * 70.0f, 4.0f},
                   glint ? rgb(0xFFD9A0).alpha(0.7f) : rgb(0xF2A28C).alpha(0.3f));
        }
    }
}

void cloudline(Renderer& r, float altitude, float time) {
    r.light({260.0f, 190.0f}, 240.0f, 240.0f, rgb(0xFFF6D0).alpha(0.35f));
    r.circle({260.0f, 190.0f}, 62.0f, rgb(0xFFF8DC));
    clouds(r, altitude, time, 9, 500, rgb(0xF4FAFF).alpha(0.5f), 1.15f);
    // Birds in a loose flight.
    for (int i = 0; i < 5; ++i) {
        const float x = wrap(time * 46.0f + i * 47.0f + 500.0f, W + 300.0f) - 150.0f;
        const float y = 270.0f + (i % 3) * 36.0f + std::sin(time * 1.3f + i) * 12.0f;
        const float flap = std::sin(time * 7.0f + i * 1.7f) * 8.0f;
        const Color ink = rgb(0x14305E).alpha(0.7f);
        r.line({x - 16.0f, y - flap}, {x, y}, 5.0f, ink);
        r.line({x, y}, {x + 16.0f, y - flap}, 5.0f, ink);
    }
}

void goldenHour(Renderer& r, float altitude, float time, bool ground) {
    // A great low sun, cut into stripes.
    const Vec2 sun{1500.0f, 620.0f + std::fmin(altitude * 0.05f, 250.0f)};
    r.light(sun, 420.0f, 380.0f, rgb(0xFF8A4A).alpha(0.4f));
    constexpr float radius = 200.0f;
    // Fine slices round the crown; broad stripes, with widening gaps, below.
    const auto slice = [&](float y, float y1) {
        const float a = std::sqrt(std::fmax(0.0f, radius * radius - y * y));
        const float b = std::sqrt(std::fmax(0.0f, radius * radius - y1 * y1));
        const Color top = mix(rgb(0xFFF1B0), rgb(0xFF6A5C), (y + radius) / (2.0f * radius));
        flatQuad(r, sun + Vec2{-a, y}, sun + Vec2{a, y}, sun + Vec2{b, y1}, sun + Vec2{-b, y1}, top);
    };
    // Even steps in angle keep the top round.
    constexpr int kCrown = 18;
    for (int i = 0; i < kCrown; ++i) {
        slice(-radius * std::cos(i * kPi * 0.5f / kCrown), -radius * std::cos((i + 1) * kPi * 0.5f / kCrown));
    }
    for (float y = 0.0f; y < radius; y += 22.0f) {
        const float gap = y > 0.0f ? 3.0f + y / radius * 11.0f : 0.0f;
        slice(y, std::fmin(y + 22.0f - gap, radius));
    }
    // Hot-air balloons.
    for (int i = 0; i < 3; ++i) {
        const float x = 180.0f + i * 310.0f + std::sin(time * 0.25f + i * 2.0f) * 50.0f + (i == 2 ? 700.0f : 0.0f);
        const float y = wrap(260.0f + i * 230.0f + altitude * 0.22f, 1400.0f) - 100.0f + std::sin(time + i) * 8.0f;
        const float size = 46.0f - i * 8.0f;
        const Color cloth = hsv(350.0f + i * 34.0f, 0.62f, 0.92f);
        r.ellipse({x, y}, size, size * 1.08f, cloth);
        r.ellipse({x, y}, size * 0.42f, size * 1.08f, rgb(0xFFE7B5));
        r.line({x - size * 0.5f, y + size * 0.85f}, {x - 8.0f, y + size * 1.55f}, 3.0f, rgb(0x3A1C40));
        r.line({x + size * 0.5f, y + size * 0.85f}, {x + 8.0f, y + size * 1.55f}, 3.0f, rgb(0x3A1C40));
        r.rect({x - 11.0f, y + size * 1.5f, 22.0f, 16.0f}, rgb(0x3A1C40));
    }
    clouds(r, altitude, time, 4, 700, rgb(0xFFB38A).alpha(0.38f), 1.2f);
    if (!ground) return;
    // Far mountains, for climbs that start here.
    const float base = 1000.0f + altitude * 0.4f;
    for (int i = 0; i < 7 && base - 320.0f < H; ++i) {
        const float x = i * 320.0f - 100.0f;
        const Vec2 peak[3] = {{x - 240.0f, base + 80.0f}, {x, base - 160.0f - hash01(i + 60) * 150.0f}, {x + 240.0f, base + 80.0f}};
        r.polygon(peak, 3, rgb(0x6B2A58));
    }
}

void storm(Renderer& r, float altitude, float time) {
    for (int i = 0; i < 8; ++i) {
        const float x = wrap(i * 290.0f + time * (22.0f + i % 3 * 9.0f), W + 500.0f) - 250.0f;
        const float y = 30.0f + hash01(i + 900) * 130.0f + std::fmin(altitude * 0.01f, 80.0f);
        cloud(r, x, y, 190.0f + hash01(i + 910) * 80.0f, rgb(0x2A3654).alpha(0.9f));
    }
    // Lightning, every few seconds.
    const float period = 5.5f;
    const int beat = static_cast<int>(time / period);
    const float since = time - beat * period;
    if (since < 0.45f && beat > 0) {
        const float flash = (1.0f - since / 0.45f) * (since > 0.1f && since < 0.18f ? 0.2f : 1.0f);
        r.rect({0.0f, 0.0f, W, H}, rgb(0xBFD0FF).alpha(flash * 0.16f));
        Vec2 p{200.0f + hash01(beat * 3) * (W - 400.0f), 120.0f};
        for (int i = 0; i < 7; ++i) {
            const Vec2 q = p + Vec2{(hash01(beat * 31 + i) - 0.5f) * 150.0f, 70.0f + hash01(beat * 37 + i) * 40.0f};
            r.line(p, q, 7.0f - i * 0.8f, rgb(0xEAF0FF).alpha(flash));
            p = q;
        }
    }
    const Color rain = rgb(0xA9C1F0).alpha(0.3f);
    for (int i = 0; i < 70; ++i) {
        const float y = wrap(hash01(i * 3 + 5) * 1200.0f + time * (1100.0f + i % 7 * 70.0f), 1200.0f) - 60.0f;
        const float x = wrap(hash01(i * 3 + 6) * 2200.0f - y * 0.22f, 2000.0f) - 40.0f;
        flatQuad(r, {x, y}, {x + 2.5f, y}, {x - 8.5f, y + 50.0f}, {x - 11.0f, y + 50.0f}, rain);
    }
}

void aurora(Renderer& r, float altitude, float time) {
    stars(r, altitude, time, 70, 0.9f);
    r.light({1640.0f, 170.0f}, 190.0f, 190.0f, rgb(0xC8F4FF).alpha(0.25f));
    r.circle({1640.0f, 170.0f}, 54.0f, rgb(0xE8FBFF));
    r.circle({1662.0f, 156.0f}, 46.0f, rgb(0x06122A));  // crescent
    // Curtains of light: bright along a waving line, fading above and below.
    constexpr int kSegments = 20;
    const Color tints[3] = {rgb(0x4CF2B0), rgb(0x3FD0F0), rgb(0x9C7BFF)};
    for (int k = 0; k < 3; ++k) {
        Vec2 previous{};
        float tall = 0.0f;
        for (int i = 0; i <= kSegments; ++i) {
            const float x = i * W / kSegments;
            const Vec2 p{x, 300.0f + k * 120.0f + std::sin(x * 0.0038f + time * (0.35f + k * 0.1f) + k * 2.1f) * 80.0f +
                                std::sin(x * 0.011f - time * 0.5f + k) * 24.0f};
            const float h = 150.0f + std::sin(x * 0.007f + time * 0.8f + k * 4.0f) * 60.0f;
            if (i > 0) {
                const Color line = tints[k].alpha(0.24f - k * 0.04f);
                const Color none = tints[k].alpha(0.0f);
                const Vec2 up[4] = {{previous.x, previous.y - tall}, {p.x, p.y - h}, p, previous};
                const Color upColors[4] = {none, none, line, line};
                r.shadedQuad(up, upColors);
                const Vec2 down[4] = {previous, p, {p.x, p.y + 36.0f}, {previous.x, previous.y + 36.0f}};
                const Color downColors[4] = {line, line, none, none};
                r.shadedQuad(down, downColors);
            }
            previous = p;
            tall = h;
        }
    }
}

void stratosphere(Renderer& r, float altitude, float time) {
    stars(r, altitude, time, 100, 1.0f);
    // The curve of the world, far below.
    constexpr float radius = 2400.0f;
    constexpr int kSegments = 24;
    const float top = 900.0f + std::fmin(altitude * 0.02f, 90.0f);
    const Vec2 center{960.0f, top + radius};
    Vec2 previous{};
    for (int i = 0; i <= kSegments; ++i) {
        const float x = i * W / kSegments;
        const float dx = x - center.x;
        const Vec2 p{x, center.y - std::sqrt(radius * radius - dx * dx)};
        if (i > 0) {
            const Color air = rgb(0x6FB7FF);
            const Vec2 glow[4] = {{previous.x, previous.y - 90.0f}, {p.x, p.y - 90.0f}, p, previous};
            const Color glowColors[4] = {air.alpha(0.0f), air.alpha(0.0f), air.alpha(0.5f), air.alpha(0.5f)};
            r.shadedQuad(glow, glowColors);
            const Vec2 sea[4] = {previous, p, {p.x, H}, {previous.x, H}};
            const Color seaColors[4] = {rgb(0x2667B0), rgb(0x2667B0), rgb(0x0B1C40), rgb(0x0B1C40)};
            r.shadedQuad(sea, seaColors);
        }
        previous = p;
    }
    for (int i = 0; i < 6; ++i) {
        const float x = wrap(hash01(i + 40) * 2100.0f + time * 6.0f, 2100.0f) - 90.0f;
        const float dx = x - center.x;
        const float y = center.y - std::sqrt(std::fmax(0.0f, radius * radius - dx * dx)) + 40.0f + hash01(i + 50) * 60.0f;
        r.ellipse({x, y}, 90.0f + hash01(i + 45) * 80.0f, 12.0f, rgb(0xDDEBFF).alpha(0.25f));
    }
    // A satellite ticking by.
    const Vec2 s{wrap(time * 55.0f, W + 600.0f) - 300.0f, 220.0f + std::sin(time * 0.2f) * 60.0f};
    r.rect({s.x - 52.0f, s.y - 9.0f, 34.0f, 18.0f}, rgb(0x3C6FD8));
    r.rect({s.x + 18.0f, s.y - 9.0f, 34.0f, 18.0f}, rgb(0x3C6FD8));
    r.rect({s.x - 18.0f, s.y - 3.0f, 36.0f, 6.0f}, rgb(0x9AA8C0));
    r.roundRect({s.x - 12.0f, s.y - 15.0f, 24.0f, 30.0f}, 6.0f, rgb(0xD7DEEA));
}

void nebula(Renderer& r, float altitude, float time) {
    r.light({420.0f, 330.0f + std::sin(time * 0.3f) * 30.0f}, 480.0f, 340.0f, rgb(0x8B2FD0).alpha(0.4f));
    r.light({1500.0f, 620.0f + std::cos(time * 0.23f) * 40.0f}, 520.0f, 380.0f, rgb(0xD0308A).alpha(0.34f));
    r.light({1150.0f, 130.0f}, 380.0f, 240.0f, rgb(0x2F7BD0).alpha(0.3f));
    stars(r, altitude, time, 80, 0.95f);
    for (int i = 0; i < 9; ++i) {
        const float x = hash01(i + 70) * W;
        const float y = wrap(hash01(i + 80) * 1300.0f + altitude * 0.25f, 1300.0f) - 100.0f +
                        std::sin(time * 0.8f + i) * 14.0f;
        const float s = 14.0f + hash01(i + 90) * 26.0f;
        const Vec2 left[3] = {{x, y - s * 1.7f}, {x, y + s * 1.7f}, {x - s * 0.7f, y}};
        const Vec2 right[3] = {{x, y - s * 1.7f}, {x + s * 0.7f, y}, {x, y + s * 1.7f}};
        r.polygon(left, 3, rgb(0xC77BFF).alpha(0.6f));
        r.polygon(right, 3, rgb(0x7D3FC0).alpha(0.6f));
    }
    // A shooting star.
    const float since = std::fmod(time, 3.7f);
    if (since < 0.7f) {
        const int beat = static_cast<int>(time / 3.7f);
        const Vec2 from{300.0f + hash01(beat) * 1300.0f, 60.0f + hash01(beat + 9) * 260.0f};
        const Vec2 head = from + Vec2{620.0f, 260.0f} * since;
        r.line(head - Vec2{110.0f, 46.0f}, head, 4.0f, rgb(0xFFFFFF).alpha((0.7f - since) * 1.2f));
    }
}

void scenery(Renderer& r, int style, float altitude, float time, bool ground) {
    switch (style) {
        case 0: harbor(r, altitude, time, ground); break;
        case 1: cloudline(r, altitude, time); break;
        case 2: goldenHour(r, altitude, time, ground); break;
        case 3: storm(r, altitude, time); break;
        case 4: aurora(r, altitude, time); break;
        case 5: stratosphere(r, altitude, time); break;
        default: nebula(r, altitude, time); break;
    }
}

}  // namespace

const Zone& zone(int style) { return kZones[style]; }

float hash01(int seed) {
    uint32_t x = static_cast<uint32_t>(seed) * 0x9E3779B1u + 0x85EBCA6Bu;
    x ^= x >> 15;
    x *= 0x2C1B3C6Du;
    x ^= x >> 13;
    return static_cast<float>(x >> 8) * (1.0f / 16777216.0f);
}

void drawBackdrop(Renderer& r, int from, int to, float blend, float altitude, float time,
                  bool ground) {
    const Zone& a = kZones[from];
    const Zone& b = kZones[to];
    const float t = from == to ? 0.0f : saturate(blend);
    const Color top = mix(a.skyTop, b.skyTop, t);
    const Color middle = mix(a.skyMiddle, b.skyMiddle, t);
    const Color bottom = mix(a.skyBottom, b.skyBottom, t);
    r.verticalGradient({-4.0f, -4.0f, W + 8.0f, H * 0.55f + 4.0f}, top, middle);
    r.verticalGradient({-4.0f, H * 0.55f, W + 8.0f, H * 0.45f + 4.0f}, middle, bottom);

    if (t < 1.0f) {
        r.push();
        r.fade(1.0f - t);
        scenery(r, from, altitude, time, ground);
        r.pop();
    }
    if (t > 0.0f) {
        r.push();
        r.fade(t);
        scenery(r, to, altitude, time, ground);
        r.pop();
    }
}

}  // namespace stack
