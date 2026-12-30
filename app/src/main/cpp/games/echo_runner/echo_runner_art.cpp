#include "games/echo_runner/echo_runner_art.h"

#include <algorithm>
#include <cmath>

namespace echoart {
namespace {

constexpr float kG = EchoRunnerGame::kGround;
constexpr float kW = Renderer::kWidth;
constexpr Color kWhite = rgb(0xFFFFFF);

using Kind = EchoObstacle::Kind;

struct Palette {
    Color top, horizon, far, near, ground, deep, line, glow;
};

// Per zone: the real world, then its echo.
constexpr Palette kPalettes[EchoRunnerGame::kZones][2] = {
    // Neon Harbor
    {{rgb(0x120F36), rgb(0x6B2F73), rgb(0x3B2060), rgb(0x1C1440), rgb(0x170F33), rgb(0x07050F), rgb(0x6FE8FF), rgb(0xFF8A5C)},
     {rgb(0x07162E), rgb(0x1F5A78), rgb(0x16385C), rgb(0x0C2040), rgb(0x1E0A2E), rgb(0x0A0310), rgb(0xFF6AD5), rgb(0xB06BFF)}},
    // Crystal Caves
    {{rgb(0x041018), rgb(0x0F4A52), rgb(0x0B323C), rgb(0x071F28), rgb(0x08222A), rgb(0x020A0E), rgb(0x57F5D2), rgb(0x7DF9FF)},
     {rgb(0x100518), rgb(0x4A1A5C), rgb(0x301140), rgb(0x1D0A2A), rgb(0x1C0A28), rgb(0x09030E), rgb(0xD77BFF), rgb(0xFF7AE0)}},
    // Ember Dunes
    {{rgb(0x2A1250), rgb(0xE2694A), rgb(0x9C3A52), rgb(0x5A2044), rgb(0x3A1532), rgb(0x12060F), rgb(0xFFB067), rgb(0xFFD98A)},
     {rgb(0x0A1034), rgb(0x2E7A96), rgb(0x23487A), rgb(0x172855), rgb(0x101C40), rgb(0x050914), rgb(0x8AB4FF), rgb(0xC9E4FF)}},
    // Storm Spires
    {{rgb(0x090D1C), rgb(0x34507E), rgb(0x1E3056), rgb(0x0F1932), rgb(0x0E1730), rgb(0x04060D), rgb(0x9CC8FF), rgb(0xDDEBFF)},
     {rgb(0x10081C), rgb(0x553066), rgb(0x331E4A), rgb(0x1D102E), rgb(0x1A0D28), rgb(0x08040D), rgb(0xF29BFF), rgb(0xFFD6FA)}},
    // The Void
    {{rgb(0x020208), rgb(0x171246), rgb(0x141040), rgb(0x0C0A28), rgb(0x07061A), rgb(0x010105), rgb(0x8C7BFF), rgb(0x45EBDD)},
     {rgb(0x0A0208), rgb(0x46103A), rgb(0x300C2C), rgb(0x1E081C), rgb(0x140512), rgb(0x040104), rgb(0xFF6F91), rgb(0xFF55C6)}},
};

Palette blend(const Palette& a, const Palette& b, float t) {
    return {mix(a.top, b.top, t),   mix(a.horizon, b.horizon, t), mix(a.far, b.far, t),
            mix(a.near, b.near, t), mix(a.ground, b.ground, t),   mix(a.deep, b.deep, t),
            mix(a.line, b.line, t), mix(a.glow, b.glow, t)};
}

Palette paletteFor(const Scene& s) {
    Palette p = blend(kPalettes[s.zone][0], kPalettes[s.zone][1], s.echo);
    if (s.zoneFade < 1.0f) {
        p = blend(blend(kPalettes[s.from][0], kPalettes[s.from][1], s.echo), p, s.zoneFade);
    }
    return p;
}

// A repeatable scatter value in [0, 1) for scenery item `i`.
float noise(int i, int salt) {
    uint32_t h = static_cast<uint32_t>(i) * 2654435761u + static_cast<uint32_t>(salt) * 40503u;
    h ^= h >> 15;
    h *= 2246822519u;
    h ^= h >> 13;
    return static_cast<float>(h & 0xFFFF) / 65536.0f;
}

// Calls fn(index, x) for every item of an endless row scrolling at `parallax`.
template <typename Fn>
void scroll(float distance, float parallax, float spacing, Fn fn) {
    const float offset = distance * parallax;
    const int first = static_cast<int>(std::floor(offset / spacing)) - 1;
    const int count = static_cast<int>(kW / spacing) + 3;
    for (int i = first; i < first + count; ++i) fn(i, i * spacing - offset);
}

void triangle(Renderer& r, Vec2 a, Vec2 b, Vec2 c, Color color) {
    const Vec2 p[3] = {a, b, c};
    r.polygon(p, 3, color);
}

void diamond(Renderer& r, Vec2 c, float w, float h, Color color) {
    const Vec2 p[4] = {{c.x, c.y - h}, {c.x + w, c.y}, {c.x, c.y + h}, {c.x - w, c.y}};
    r.polygon(p, 4, color);
}

void neonHarbor(Renderer& r, const Scene& s, const Palette& p) {
    // A banded sun sinking into the city.
    const Vec2 sun{1360.0f, 520.0f};
    constexpr float radius = 230.0f;
    const Color sunTop = mix(rgb(0xFFE38A), rgb(0x9CF6FF), s.echo);
    const Color sunLow = mix(rgb(0xFF3D81), rgb(0x8A4DFF), s.echo);
    r.glow(sun, 420.0f, p.glow.alpha(0.22f));
    for (int i = 0; i < 26; ++i) {
        const float y = sun.y - radius + i * 18.0f;
        const float dy = y + 8.0f - sun.y;
        if (std::fabs(dy) >= radius || y >= kG) continue;
        const float half = std::sqrt(radius * radius - dy * dy);
        const float gap = std::max(0.0f, (i - 10) * 0.8f);
        r.rect({sun.x - half, y, half * 2.0f, 18.5f - gap}, mix(sunTop, sunLow, i / 24.0f));
    }
    scroll(s.distance, 0.07f, 150.0f, [&](int i, float x) {
        const float h = 110.0f + noise(i, 1) * 230.0f;
        r.rect({x, kG - h, 128.0f, h}, p.far);
        if (noise(i, 2) > 0.6f) r.rect({x + 60.0f, kG - h - 46.0f, 4.0f, 46.0f}, p.far);
        for (int w = 0; w < 7; ++w) {
            const float wy = kG - h + 16.0f + w * 30.0f;
            if (noise(i * 8 + w, 3) < 0.55f || wy > kG - 30.0f) continue;
            r.rect({x + 16.0f + noise(i * 8 + w, 4) * 80.0f, wy, 16.0f, 8.0f}, p.glow.alpha(0.55f));
        }
    });
    scroll(s.distance, 0.18f, 250.0f, [&](int i, float x) {
        const float h = 70.0f + noise(i, 5) * 120.0f;
        const float w = 110.0f + noise(i, 6) * 80.0f;
        r.rect({x, kG - h, w, h}, p.near);
        r.rect({x, kG - h, w, 4.0f}, p.line.alpha(0.35f));
        if (noise(i, 7) > 0.55f) {
            const Color sign = (i & 1) ? kEcho : kReal;
            r.rect({x + 14.0f, kG - h + 20.0f, 10.0f, h * 0.45f}, sign.alpha(0.55f));
        }
    });
}

void crystalCaves(Renderer& r, const Scene& s, const Palette& p) {
    scroll(s.distance, 0.06f, 300.0f, [&](int i, float x) {
        const float h = 130.0f + noise(i, 11) * 200.0f;
        triangle(r, {x - 120.0f, kG}, {x + 110.0f, kG - h}, {x + 380.0f, kG}, p.far);
        triangle(r, {x - 60.0f, 0.0f}, {x + 260.0f, 0.0f}, {x + 90.0f, 90.0f + noise(i, 12) * 190.0f}, p.far);
    });
    scroll(s.distance, 0.2f, 330.0f, [&](int i, float x) {
        const float len = 70.0f + noise(i, 13) * 150.0f;
        triangle(r, {x, 0.0f}, {x + 110.0f, 0.0f}, {x + 55.0f, len}, p.near);
        const float size = 30.0f + noise(i, 14) * 56.0f;
        const float cx = x + 180.0f;
        const Color c = noise(i, 15) > 0.5f ? p.glow : p.line;
        r.glow({cx, kG - size * 0.6f}, size * 2.6f, c.alpha(0.2f));
        diamond(r, {cx, kG - size * 0.7f}, size * 0.32f, size, c.alpha(0.6f));
        diamond(r, {cx - size * 0.45f, kG - size * 0.35f}, size * 0.2f, size * 0.6f, c.alpha(0.4f));
        diamond(r, {cx + size * 0.45f, kG - size * 0.3f}, size * 0.18f, size * 0.5f, c.alpha(0.4f));
    });
    for (int i = 0; i < 28; ++i) {
        const float x = std::fmod(noise(i, 16) * 2400.0f - s.distance * 0.12f - s.time * 12.0f, 2000.0f);
        const float y = 120.0f + noise(i, 17) * 580.0f + std::sin(s.time * 1.4f + i) * 22.0f;
        r.ellipse({x < -20.0f ? x + 2000.0f : x, y}, 3.5f, 3.5f,
                  p.glow.alpha(0.35f + 0.3f * std::sin(s.time * 2.0f + i * 1.7f)));
    }
}

void emberDunes(Renderer& r, const Scene& s, const Palette& p) {
    r.glow({1480.0f, 230.0f}, 260.0f, p.glow.alpha(0.3f));
    r.circle({1480.0f, 230.0f}, 92.0f, p.glow);
    r.circle({1452.0f, 206.0f}, 18.0f, p.horizon.alpha(0.25f));
    r.circle({1515.0f, 262.0f}, 26.0f, p.horizon.alpha(0.2f));
    r.circle({520.0f, 300.0f}, 34.0f, p.glow.alpha(0.6f));
    const auto dunes = [&](float parallax, float base, float wave, Color color, float phase) {
        const float offset = s.distance * parallax;
        constexpr float step = 80.0f;
        const float start = -std::fmod(offset, step);
        const auto height = [&](float wx) {
            return base + std::sin(wx * 0.0042f + phase) * wave + std::sin(wx * 0.011f) * wave * 0.3f;
        };
        for (float x = start; x < kW; x += step) {
            const Vec2 q[4] = {{x, kG - height(x + offset)}, {x + step, kG - height(x + step + offset)},
                               {x + step, kG}, {x, kG}};
            const Color c[4] = {color, color, shade(color, 0.75f), shade(color, 0.75f)};
            r.shadedQuad(q, c);
        }
    };
    dunes(0.05f, 190.0f, 80.0f, p.far, 0.0f);
    scroll(s.distance, 0.14f, 520.0f, [&](int i, float x) {
        const float h = 110.0f + noise(i, 21) * 150.0f;
        r.rect({x, kG - h, 44.0f, h}, p.near);
        r.rect({x - 10.0f, kG - h - 14.0f, 64.0f, 18.0f}, p.near);
        if (noise(i, 22) > 0.5f) {
            r.rect({x + 130.0f, kG - h * 0.6f, 40.0f, h * 0.6f}, p.near);
            r.rect({x - 10.0f, kG - h - 34.0f, 130.0f, 22.0f}, p.near);
        }
    });
    dunes(0.25f, 62.0f, 34.0f, p.near, 2.0f);
    for (int i = 0; i < 30; ++i) {
        float x = std::fmod(noise(i, 23) * 2000.0f - s.distance * 0.5f - s.time * 90.0f, 2000.0f);
        if (x < 0.0f) x += 2000.0f;
        r.rect({x, 420.0f + noise(i, 24) * 330.0f, 10.0f, 3.0f}, p.glow.alpha(0.3f));
    }
}

void stormSpires(Renderer& r, const Scene& s, const Palette& p) {
    // Lightning every few seconds.
    const int strike = static_cast<int>(s.time / 3.7f);
    const float since = s.time - strike * 3.7f;
    if (since < 0.22f) {
        const float fade = 1.0f - since / 0.22f;
        r.rect({0, 0, kW, kG}, p.glow.alpha(0.10f * fade));
        Vec2 from{300.0f + noise(strike, 31) * 1400.0f, 0.0f};
        for (int i = 0; i < 7; ++i) {
            const Vec2 to{from.x + (noise(strike * 9 + i, 32) - 0.5f) * 130.0f, from.y + 74.0f};
            r.line(from, to, 6.0f - i * 0.5f, p.glow.alpha(fade));
            from = to;
        }
    }
    scroll(s.distance, 0.03f, 420.0f, [&](int i, float x) {
        const float y = 40.0f + noise(i, 33) * 170.0f;
        r.ellipse({x + 100.0f, y}, 250.0f, 54.0f, p.far.alpha(0.6f));
        r.ellipse({x + 230.0f, y - 26.0f}, 150.0f, 52.0f, p.far.alpha(0.6f));
    });
    scroll(s.distance, 0.1f, 230.0f, [&](int i, float x) {
        const float h = 220.0f + noise(i, 34) * 260.0f;
        triangle(r, {x, kG}, {x + 52.0f, kG - h}, {x + 104.0f, kG}, p.far);
        if (noise(i, 35) > 0.5f) r.ellipse({x + 52.0f, kG - h}, 6.0f, 6.0f, p.line);
    });
    scroll(s.distance, 0.24f, 340.0f, [&](int i, float x) {
        const float h = 100.0f + noise(i, 36) * 170.0f;
        r.rect({x, kG - h, 66.0f, h}, p.near);
        triangle(r, {x - 8.0f, kG - h}, {x + 33.0f, kG - h - 74.0f}, {x + 74.0f, kG - h}, p.near);
        r.rect({x + 27.0f, kG - h + 20.0f, 12.0f, 22.0f}, p.line.alpha(0.7f));
    });
    for (int i = 0; i < 46; ++i) {
        const float y = std::fmod(noise(i, 37) * 800.0f + s.time * (900.0f + noise(i, 38) * 500.0f), 800.0f);
        float x = std::fmod(noise(i, 39) * 2200.0f - y * 0.35f - s.distance * 0.3f, 2000.0f);
        if (x < 0.0f) x += 2000.0f;
        r.line({x, y - 40.0f}, {x - 14.0f, y}, 2.0f, p.glow.alpha(0.22f));
    }
}

void theVoid(Renderer& r, const Scene& s, const Palette& p) {
    for (int i = 0; i < 70; ++i) {
        float x = std::fmod(noise(i, 41) * 1920.0f - s.distance * (0.01f + (i % 3) * 0.012f), 1920.0f);
        if (x < 0.0f) x += 1920.0f;
        const float size = 2.0f + (i % 3) * 1.5f;
        r.rect({x, noise(i, 42) * (kG - 40.0f), size, size},
               kWhite.alpha(0.3f + 0.3f * std::sin(s.time * 1.5f + i)));
    }
    // Aurora ribbons.
    for (int band = 0; band < 2; ++band) {
        const Color c = band ? p.glow : p.line;
        const float base = 170.0f + band * 130.0f;
        constexpr float step = 120.0f;
        const auto wave = [&](float x) {
            return base + std::sin(x * 0.004f + s.time * (0.5f + band * 0.3f) + band * 2.0f) * 70.0f;
        };
        const Color clear = c.alpha(0.0f), lit = c.alpha(0.17f);
        for (float x = 0.0f; x < kW; x += step) {
            const float a = wave(x), b = wave(x + step);
            // Faded at both edges, so the ribbon reads as light and not as a hill.
            const Vec2 upper[4] = {{x, a - 90.0f}, {x + step, b - 90.0f}, {x + step, b}, {x, a}};
            const Color rising[4] = {clear, clear, lit, lit};
            r.shadedQuad(upper, rising);
            const Vec2 lower[4] = {{x, a}, {x + step, b}, {x + step, b + 46.0f}, {x, a + 46.0f}};
            const Color falling[4] = {lit, lit, clear, clear};
            r.shadedQuad(lower, falling);
        }
    }
    // Tumbling wireframe monoliths.
    scroll(s.distance, 0.12f, 430.0f, [&](int i, float x) {
        const Vec2 c{x + 160.0f, 260.0f + noise(i, 43) * 320.0f + std::sin(s.time + i) * 26.0f};
        const float size = 30.0f + noise(i, 44) * 70.0f;
        const float angle = s.time * (noise(i, 45) - 0.5f) + i;
        Vec2 q[4];
        for (int k = 0; k < 4; ++k) q[k] = c + fromAngle(angle + k * kPi * 0.5f) * size;
        r.polygon(q, 4, p.near.alpha(0.8f));
        for (int k = 0; k < 4; ++k) r.line(q[k], q[(k + 1) % 4], 3.0f, p.line.alpha(0.6f));
    });
}

void scenery(Renderer& r, int zone, const Scene& s, const Palette& p) {
    switch (zone) {
        case 0: neonHarbor(r, s, p); break;
        case 1: crystalCaves(r, s, p); break;
        case 2: emberDunes(r, s, p); break;
        case 3: stormSpires(r, s, p); break;
        default: theVoid(r, s, p); break;
    }
}

void dashedRect(Renderer& r, const Rect& box, Color color) {
    for (float y = box.y; y < box.bottom() - 4.0f; y += 36.0f) {
        const float h = std::min(20.0f, box.bottom() - y);
        r.rect({box.x, y, 4.0f, h}, color);
        r.rect({box.right() - 4.0f, y, 4.0f, h}, color);
    }
    for (float x = box.x; x < box.right() - 4.0f; x += 36.0f) {
        const float w = std::min(20.0f, box.right() - x);
        r.rect({x, box.y, w, 4.0f}, color);
        r.rect({x, box.bottom() - 4.0f, w, 4.0f}, color);
    }
}

void wall(Renderer& r, const Rect& box, Color c, bool solid, float time) {
    if (!solid) {
        r.rect(box, c.alpha(0.07f));
        dashedRect(r, box, c.alpha(0.55f));
        return;
    }
    r.light({box.cx(), box.bottom()}, 110.0f, 30.0f, c.alpha(0.5f));
    r.light({box.cx(), box.cy()}, 70.0f, box.h * 0.62f, c.alpha(0.22f));
    const Vec2 q[4] = {{box.x, box.y}, {box.right(), box.y}, {box.right(), box.bottom()}, {box.x, box.bottom()}};
    const Color top = mix(c, kWhite, 0.25f), low = shade(c, 0.45f);
    const Color colors[4] = {top, top, low, low};
    r.shadedQuad(q, colors);
    for (int i = 0; i < 5; ++i) {
        const float y = box.y + std::fmod(i * 56.0f + time * 130.0f, box.h - 8.0f);
        r.rect({box.x + 8.0f, y, box.w - 16.0f, 6.0f}, kWhite.alpha(0.45f));
    }
    r.rect({box.x, box.y, 5.0f, box.h}, kWhite.alpha(0.55f));
    diamond(r, {box.cx(), box.y}, box.w * 0.62f, 20.0f, mix(c, kWhite, 0.55f));
}

void hurdle(Renderer& r, const EchoObstacle& o, int zone, float time) {
    const Rect box{o.x, o.y, o.width, o.height};
    const Color gold = kSolid, dark = rgb(0x4A2A08);
    r.light({box.cx(), box.bottom() - 10.0f}, 74.0f, 54.0f, gold.alpha(0.3f));
    switch (zone) {
        case 0:  // harbour barrier
            r.rect({box.x + 6, box.y + 20, 8, box.h - 20}, shade(gold, 0.6f));
            r.rect({box.right() - 14, box.y + 20, 8, box.h - 20}, shade(gold, 0.6f));
            r.roundRect({box.x, box.y + 8, box.w, 30}, 6.0f, gold);
            for (int i = 0; i < 2; ++i) {
                const float x = box.x + 8 + i * 24;
                r.quad({x + 10, box.y + 10}, {x + 22, box.y + 10}, {x + 12, box.y + 36}, {x, box.y + 36}, dark);
            }
            r.ellipse({box.cx(), box.y + 4}, 7, 7,
                      std::fmod(time, 0.6f) < 0.3f ? rgb(0xFF5A5A) : rgb(0x7A2A2A));
            break;
        case 1:  // golden crystals
            diamond(r, {box.x + 14, box.bottom() - 22}, 14, 30, shade(gold, 0.8f));
            diamond(r, {box.right() - 12, box.bottom() - 18}, 13, 26, shade(gold, 0.65f));
            diamond(r, {box.cx(), box.bottom() - 32}, 18, 34, gold);
            r.line({box.cx() - 5, box.bottom() - 52}, {box.cx() - 9, box.bottom() - 30}, 4.0f, kWhite.alpha(0.8f));
            break;
        case 2:  // spiked ruin
            r.rect({box.x, box.y + 22, box.w, box.h - 22}, shade(gold, 0.7f));
            r.rect({box.x, box.y + 22, box.w, 8}, gold);
            for (int i = 0; i < 3; ++i) {
                const float x = box.x + i * box.w / 3.0f;
                triangle(r, {x, box.y + 24}, {x + box.w / 6.0f, box.y}, {x + box.w / 3.0f, box.y + 24}, gold);
            }
            r.rect({box.x + 10, box.y + 40, box.w - 20, 6}, dark.alpha(0.6f));
            break;
        case 3: {  // lightning coil
            r.quad({box.x, box.bottom()}, {box.x + 12, box.bottom() - 18}, {box.right() - 12, box.bottom() - 18},
                   {box.right(), box.bottom()}, shade(gold, 0.55f));
            r.rect({box.cx() - 9, box.y + 14, 18, box.h - 30}, shade(gold, 0.7f));
            for (int i = 0; i < 3; ++i) {
                const float half = 27.0f - i * 5.0f;
                r.roundRect({box.cx() - half, box.bottom() - 30.0f - i * 11.0f, half * 2.0f, 7}, 3.5f, gold);
            }
            r.glow({box.cx(), box.y + 8}, 44.0f, kWhite.alpha(0.45f));
            r.circle({box.cx(), box.y + 8}, 16.0f, mix(gold, kWhite, 0.45f));
            const int flick = static_cast<int>(time * 18.0f);
            for (int i = 0; i < 3; ++i) {
                const Vec2 from{box.cx(), box.y + 8};
                const Vec2 mid = from + fromAngle(noise(flick + i, 51) * kTau) * 26.0f;
                const Vec2 end = from + fromAngle(noise(flick + i, 52) * kTau) * 42.0f;
                r.line(from, mid, 3.5f, kWhite.alpha(0.9f));
                r.line(mid, end, 2.5f, kWhite.alpha(0.7f));
            }
            break;
        }
        default: {  // tumbling cube
            const Vec2 c{box.cx(), box.bottom() - 34};
            Vec2 q[4], in[4];
            for (int k = 0; k < 4; ++k) {
                q[k] = c + fromAngle(time * 2.0f + k * kPi * 0.5f) * 38.0f;
                in[k] = c + fromAngle(-time * 3.0f + k * kPi * 0.5f) * 18.0f;
            }
            r.polygon(q, 4, gold);
            r.polygon(in, 4, dark);
            break;
        }
    }
}

void beam(Renderer& r, const EchoObstacle& o, float time) {
    const float bottom = o.y + o.height;
    const Color gold = kSolid, dark = rgb(0x3A2207);
    // A curtain of light above the head of the press: no jumping over.
    for (float x = o.x + 10.0f; x < o.x + o.width - 4.0f; x += 30.0f) {
        const float flicker = 0.35f + 0.2f * std::sin(time * 17.0f + x * 0.11f);
        r.verticalGradient({x, o.y - 120.0f, 6.0f, bottom - o.y + 60.0f}, gold.alpha(0.0f), gold.alpha(flicker));
    }
    const Rect head{o.x - 6.0f, bottom - 74.0f, o.width + 12.0f, 62.0f};
    r.light({head.cx(), bottom}, head.w * 0.65f, 44.0f, gold.alpha(0.35f));
    r.roundRect(head, 10.0f, gold);
    for (float x = head.x + 10.0f; x + 30.0f < head.right(); x += 34.0f) {
        r.quad({x + 14, head.y + 8}, {x + 26, head.y + 8}, {x + 12, head.bottom() - 8}, {x, head.bottom() - 8}, dark);
    }
    const int teeth = std::max(2, static_cast<int>(o.width / 24.0f));
    const float w = o.width / teeth;
    for (int i = 0; i < teeth; ++i) {
        const float x = o.x + i * w;
        triangle(r, {x, bottom - 14.0f}, {x + w, bottom - 14.0f}, {x + w * 0.5f, bottom + 2.0f},
                 mix(gold, kWhite, 0.4f));
    }
}

void saw(Renderer& r, const EchoObstacle& o, float time) {
    const Vec2 c{o.x + o.width * 0.5f, o.y + o.height * 0.5f};
    const float spin = -time * 11.0f;
    r.light(c, 66.0f, 66.0f, kSolid.alpha(0.35f));
    for (int i = 0; i < 9; ++i) {
        const float a = spin + i * kTau / 9.0f;
        triangle(r, c + fromAngle(a - 0.3f) * 29.0f, c + fromAngle(a + 0.18f) * 45.0f,
                 c + fromAngle(a + 0.32f) * 29.0f, mix(kSolid, kWhite, 0.35f));
    }
    r.circle(c, 31.0f, kSolid);
    r.circle(c, 17.0f, rgb(0x4A2A08));
    for (int i = 0; i < 3; ++i) {
        r.ellipse(c + fromAngle(spin + i * kTau / 3.0f) * 10.0f, 4.5f, 4.5f, kSolid);
    }
}

void glitch(Renderer& r, const EchoRunnerGame& game, const EchoObstacle& o, float time) {
    const Rect box{o.x, o.y, o.width, o.height};
    const bool settled = o.x - EchoRunnerGame::kRunnerX <= game.speed() * 0.55f;
    wall(r, box, worldColor(o.world), game.solid(o), time);
    if (settled) {
        r.roundRectOutline(box.inset(-8.0f), 12.0f, 5.0f, worldColor(o.world));
        return;
    }
    // Torn slices of the other colour while it is still undecided.
    const int frame = static_cast<int>(time * 16.0f);
    for (int i = 0; i < 5; ++i) {
        const float y = box.y + noise(frame + i * 7, 61) * (box.h - 24.0f);
        const float x = box.x + (noise(frame + i * 7, 62) - 0.5f) * 56.0f;
        r.rect({x, y, box.w, 10.0f + noise(frame + i, 63) * 14.0f}, worldColor(o.world ^ 1).alpha(0.75f));
    }
}

void platform(Renderer& r, const EchoObstacle& o, bool solid) {
    const Color c = worldColor(o.world);
    const Rect slab{o.x, o.y, o.width, o.height};
    if (!solid) {
        dashedRect(r, slab, c.alpha(0.5f));
        return;
    }
    r.light({slab.cx(), slab.y + 8}, slab.w * 0.56f, 30.0f, c.alpha(0.3f));
    r.verticalGradient(slab, shade(c, 0.55f), shade(c, 0.22f));
    r.rect({slab.x, slab.y, slab.w, 6.0f}, mix(c, kWhite, 0.3f));
    for (float x = slab.x + 20.0f; x < slab.right() - 12.0f; x += 62.0f) {
        r.verticalGradient({x, slab.bottom(), 8.0f, 44.0f}, c.alpha(0.35f), c.alpha(0.0f));
        r.rect({x + 14.0f, slab.y + 12.0f, 18.0f, 4.0f}, c.alpha(0.7f));
    }
}

void bridge(Renderer& r, const EchoObstacle& o, bool solid, float time) {
    const Color c = worldColor(o.world);
    if (solid) r.light({o.x + o.width * 0.5f, o.y + 14}, o.width * 0.55f, 46.0f, c.alpha(0.35f));
    int i = 0;
    for (float x = o.x; x < o.x + o.width - 4.0f; x += 42.0f, ++i) {
        const Rect plank{x + 2.0f, o.y + 1.0f, std::min(38.0f, o.x + o.width - x - 2.0f), 20.0f};
        if (solid) {
            r.rect(plank, mix(c, kWhite, 0.2f + 0.2f * std::sin(time * 6.0f - i * 0.7f)));
            r.rect({plank.x, plank.bottom(), plank.w, 8.0f}, shade(c, 0.4f));
        } else {
            dashedRect(r, plank, c.alpha(0.5f));
        }
    }
}

void shard(Renderer& r, const EchoObstacle& o, bool solid, float time) {
    const Vec2 c{o.x + o.width * 0.5f, o.y + o.height * 0.5f + std::sin(time * 4.0f + o.x * 0.013f) * 5.0f};
    const Color color = o.world == EchoObstacle::kBoth ? kWhite : worldColor(o.world);
    const float turn = 0.55f + 0.45f * std::fabs(std::sin(time * 2.6f + o.x * 0.008f));
    if (!solid) {
        const Vec2 p[4] = {{c.x, c.y - 20}, {c.x + 14 * turn, c.y}, {c.x, c.y + 20}, {c.x - 14 * turn, c.y}};
        for (int i = 0; i < 4; ++i) r.line(p[i], p[(i + 1) % 4], 3.0f, color.alpha(0.42f));
        return;
    }
    r.glow(c, 40.0f, color.alpha(0.35f));
    diamond(r, c, 17.0f * turn, 23.0f, color);
    diamond(r, c + Vec2{-3.0f * turn, -5.0f}, 6.0f * turn, 10.0f, kWhite.alpha(0.85f));
}

void power(Renderer& r, const EchoObstacle& o, float time) {
    const Vec2 c{o.x + o.width * 0.5f, o.y + o.height * 0.5f + std::sin(time * 3.0f) * 8.0f};
    r.glow(c, 80.0f, kWhite.alpha(0.35f));
    r.circle(c, 33.0f, rgb(0x241B45).alpha(0.92f));
    r.ring(c, 33.0f, 4.0f, kWhite);
    for (int i = 0; i < 3; ++i) r.arc(c, 43.0f, 4.0f, time * 2.0f + i * kTau / 3.0f, 0.9f, kSolid);
    powerIcon(r, c, static_cast<int>(o.power), 18.0f, kWhite);
}

// Joint positions of the runner for a pose.
struct Skeleton {
    Vec2 hip, neck, head, knee[2], foot[2], elbow[2], hand[2];
};

Skeleton skeleton(const Pose& p) {
    Skeleton s;
    const float cx = p.x + EchoRunnerGame::kRunnerSize * 0.5f;
    const float f = p.feet;
    if (p.sliding) {
        s.hip = {cx + 2, f - 14};
        s.neck = {cx - 20, f - 25};
        s.head = {cx - 29, f - 31};
        for (int i = 0; i < 2; ++i) {
            s.knee[i] = {cx + 20.0f - i * 8, f - 18.0f - i * 8};
            s.foot[i] = {cx + 42.0f - i * 20, f - 5.0f};
            s.elbow[i] = {cx - 8.0f - i * 12, f - 9.0f};
            s.hand[i] = {cx + 6.0f - i * 14, f - 6.0f};
        }
        return s;
    }
    const float bob = p.airborne ? 0.0f : std::fabs(std::sin(p.phase)) * 4.0f;
    s.hip = {cx - 4, f - 30 - bob};
    s.neck = {cx + 6, f - 52 - bob};
    s.head = {cx + 10, f - 63 - bob};
    for (int i = 0; i < 2; ++i) {
        if (p.airborne) {
            const bool front = i == 0;
            const float stretch = clampf(p.velocity / 1200.0f, -1.0f, 1.0f);
            s.knee[i] = s.hip + (front ? Vec2{18, 6 - stretch * 6} : Vec2{-6, 16});
            s.foot[i] = s.knee[i] + (front ? Vec2{-2, 17} : Vec2{-18, 8 - stretch * 6});
            s.elbow[i] = s.neck + (front ? Vec2{14, 6} : Vec2{-14, 2 + stretch * 6});
            s.hand[i] = s.elbow[i] + (front ? Vec2{10, -10} : Vec2{-10, -8});
        } else {
            const float a = p.phase + i * kPi;
            const float swing = std::sin(a), lift = std::max(0.0f, std::cos(a));
            s.foot[i] = {s.hip.x + swing * 26.0f, f - 3.0f - lift * 18.0f};
            s.knee[i] = lerp(s.hip, s.foot[i], 0.5f) + Vec2{8.0f + lift * 7.0f, -lift * 2.0f};
            s.elbow[i] = s.neck + Vec2{-swing * 14.0f, 14.0f};
            s.hand[i] = s.elbow[i] + Vec2{8.0f - swing * 8.0f, 6.0f - std::max(0.0f, -swing) * 10.0f};
        }
    }
    return s;
}

struct Skin {
    const char* name;
    Color suit, trim;
};
constexpr Skin kSkinList[kSkins] = {
    {"Courier", rgb(0xF4F7FF), rgb(0xFF9D3C)},
    {"Ronin", rgb(0x6E639C), rgb(0xFF4B55)},
    {"Kitsune", rgb(0xFF8A3D), rgb(0xFFF4E0)},
    {"Astronaut", rgb(0xE8E4D8), rgb(0x3FA7FF)},
    {"Phantom", rgb(0xB9A8FF), rgb(0x7CFFC4)},
};

// The runner is drawn larger than its hitbox so that it reads from the sofa;
// less so when sliding, to keep its head visibly under the beams.
void enlarge(Renderer& r, const Pose& pose) {
    r.scale(pose.sliding ? 1.08f : 1.22f, {pose.x + EchoRunnerGame::kRunnerSize * 0.5f, pose.feet});
}

}  // namespace

const char* zoneName(int zone) {
    static constexpr const char* kNames[EchoRunnerGame::kZones] = {
        "Neon Harbor", "Crystal Caves", "Ember Dunes", "Storm Spires", "The Void"};
    return kNames[zone];
}

const char* skinName(int skin) { return kSkinList[skin].name; }

void backdrop(Renderer& r, const Scene& s) {
    const Palette p = paletteFor(s);
    r.rect({-400, -400, kW + 800, 400}, p.top);
    r.verticalGradient({-40, 0, kW + 80, 460}, p.top, mix(p.top, p.horizon, 0.45f));
    r.verticalGradient({-40, 460, kW + 80, kG - 460}, mix(p.top, p.horizon, 0.45f), p.horizon);
    r.push();
    if (s.zoneFade < 0.5f) {
        r.fade(1.0f - s.zoneFade * 2.0f);
        scenery(r, s.from, s, p);
    } else {
        r.fade(s.zoneFade * 2.0f - 1.0f);
        scenery(r, s.zone, s, p);
    }
    r.pop();
}

void floor(Renderer& r, const Scene& s, const EchoRunnerGame& game, float shift) {
    const Palette p = paletteFor(s);
    const Color line = s.overdrive > 0.0f ? mix(p.line, hsv(s.time * 260.0f, 0.55f, 1.0f), s.overdrive) : p.line;
    r.verticalGradient({-40, kG, kW + 80, Renderer::kHeight - kG + 60}, p.ground, p.deep);
    // A perspective grid racing underfoot.
    for (int i = 0; i < 5; ++i) {
        const float y = kG + 22.0f + i * i * 14.0f + i * 14.0f;
        r.rect({-40, y, kW + 80, 2.0f + i * 0.5f}, line.alpha(0.09f + i * 0.02f));
    }
    constexpr float spacing = 220.0f;
    const float offset = std::fmod(s.distance, spacing);
    for (int i = -3; i < 13; ++i) {
        const float x = i * spacing - offset;
        const float top = 960.0f + (x - 960.0f) * 0.4f;
        const float low = 960.0f + (x - 960.0f) * 1.1f;
        r.line({top, kG + 4}, {low, Renderer::kHeight + 20}, 3.0f, line.alpha(0.17f));
    }
    r.verticalGradient({-40, kG, kW + 80, 26}, line.alpha(0.30f), line.alpha(0.0f));
    r.rect({-40, kG, kW + 80, 5}, line);
    // Holes are painted over the finished floor.
    for (int i = 0; i < EchoRunnerGame::kMaxObstacles; ++i) {
        const EchoObstacle& o = game.obstacles()[i];
        if (!o.active || o.kind != Kind::Pit) continue;
        const float x = o.x + shift;
        if (x > kW || x + o.width < 0.0f) continue;
        r.verticalGradient({x, kG - 1, o.width, Renderer::kHeight - kG + 60}, rgb(0x010103),
                           mix(rgb(0x010103), line, 0.22f));
        r.rect({x - 5, kG, 7, 90}, line);
        r.rect({x + o.width - 2, kG, 7, 90}, line);
        r.light({x + o.width * 0.5f, 1090.0f}, o.width * 0.6f, 120.0f, line.alpha(0.35f));
    }
}

void obstacle(Renderer& r, const EchoRunnerGame& game, const EchoObstacle& o, int zone, float time) {
    const bool solid = game.solid(o);
    switch (o.kind) {
        case Kind::Wall:
            wall(r, {o.x, o.y, o.width, o.height}, worldColor(o.world), solid, time);
            break;
        case Kind::Glitch: glitch(r, game, o, time); break;
        case Kind::Hurdle: hurdle(r, o, zone, time); break;
        case Kind::Beam: beam(r, o, time); break;
        case Kind::Saw: saw(r, o, time); break;
        case Kind::Platform: platform(r, o, solid); break;
        case Kind::Bridge: bridge(r, o, solid, time); break;
        case Kind::Shard: shard(r, o, solid || game.twin() > 0.0f, time); break;
        case Kind::Power: power(r, o, time); break;
        case Kind::Pit: break;  // part of the floor
    }
}

void runner(Renderer& r, const Pose& pose, int skin, Color world, float time, float opacity) {
    const Skeleton s = skeleton(pose);
    const Skin& look = kSkinList[skin];
    const Color suit = mix(look.suit, world, skin == 4 ? 0.5f : 0.16f);
    const Color back = shade(suit, 0.62f);
    r.push();
    enlarge(r, pose);
    r.fade(opacity);
    r.light(lerp(s.hip, s.neck, 0.5f), 74.0f, 74.0f, world.alpha(0.55f));

    // What streams out behind: a scarf, a tail or a jet.
    const float drift = clampf(pose.velocity * -0.012f, -12.0f, 16.0f);
    if (skin == 2) {
        const Vec2 root = s.hip + Vec2{-6, -2};
        Vec2 from = root;
        for (int i = 1; i <= 4; ++i) {
            const Vec2 to = root + Vec2{-i * 13.0f, -i * 4.0f + std::sin(time * 11.0f - i) * i * 1.5f + drift * i * 0.2f};
            r.line(from, to, 10.0f + (i < 4 ? i * 4.0f : 6.0f), i == 4 ? look.trim : suit);
            from = to;
        }
    } else if (skin == 3) {
        r.roundRect({s.neck.x - 26, s.neck.y - 2, 18, 30}, 6.0f, back);
        const float flame = 18.0f + std::sin(time * 40.0f) * 6.0f + (pose.airborne ? 20.0f : 0.0f);
        const Vec2 nozzle{s.neck.x - 19, s.neck.y + 28};
        triangle(r, nozzle + Vec2{-6, 0}, nozzle + Vec2{6, 0}, nozzle + Vec2{-10, flame}, look.trim);
    } else {
        Vec2 from = s.neck + Vec2{-4, 2};
        const Vec2 root = from;
        for (int i = 1; i <= 6; ++i) {
            const Vec2 to = root + Vec2{-i * 12.0f, std::sin(time * 17.0f - i * 0.9f) * i * 1.5f + drift * i * 0.3f};
            r.line(from, to, 11.0f - i, skin == 0 ? mix(world, look.trim, 0.25f) : look.trim);
            from = to;
        }
    }

    for (int i = 1; i >= 0; --i) {
        const Color c = i ? back : suit;
        if (skin == 4 && !pose.sliding) {
            // The Phantom has wisps for legs.
            r.line(s.hip, s.foot[i] + Vec2{-12, -8}, 9.0f - i * 2.0f, world.alpha(0.5f));
        } else {
            r.line(s.hip, s.knee[i], 11.0f, c);
            r.line(s.knee[i], s.foot[i], 9.0f, c);
            r.line(s.foot[i] + Vec2{-2, 0}, s.foot[i] + Vec2{8, 0}, 8.0f, i ? shade(world, 0.6f) : world);
        }
        if (i == 0) r.line(s.hip, s.neck, 23.0f, suit);  // torso between the far and near limbs
        r.line(s.neck + Vec2{0, 3}, s.elbow[i], 8.0f, c);
        r.line(s.elbow[i], s.hand[i], 7.0f, c);
    }
    r.line(lerp(s.hip, s.neck, 0.35f), lerp(s.hip, s.neck, 0.8f), 6.0f, world);

    const float head = skin == 3 ? 17.0f : 13.5f;
    if (skin == 2) {
        for (int i = 0; i < 2; ++i) {
            const float x = s.head.x - 10.0f + i * 14.0f;
            triangle(r, {x - 6, s.head.y - 6}, {x + 1, s.head.y - 28}, {x + 8, s.head.y - 6}, i ? suit : back);
        }
    }
    r.circle(s.head, head, suit);
    if (skin == 3) r.circle(s.head + Vec2{3, 0}, head - 5.0f, rgb(0x1B2440));
    r.line(s.head + Vec2{1, -2}, s.head + Vec2{head - 2.0f, -2}, 7.0f, world);
    if (skin == 1) {
        triangle(r, s.head + Vec2{-25, -5}, s.head + Vec2{27, -5}, s.head + Vec2{1, -24}, rgb(0xC9A35B));
    }
    if (skin == 4) r.ring(s.head + Vec2{0, -22}, 10.0f, 3.0f, look.trim);
    r.pop();
}

void afterimage(Renderer& r, const Pose& pose, Color color) {
    const Skeleton s = skeleton(pose);
    r.push();
    enlarge(r, pose);
    for (int i = 0; i < 2; ++i) {
        r.line(s.hip, s.knee[i], 9.0f, color);
        r.line(s.knee[i], s.foot[i], 8.0f, color);
    }
    r.line(s.hip, s.neck, 20.0f, color);
    r.ellipse(s.head, 13.0f, 13.0f, color);
    r.pop();
}

void powerIcon(Renderer& r, Vec2 c, int power, float size, Color color) {
    switch (static_cast<EchoObstacle::Power>(power)) {
        case EchoObstacle::Power::Shield: {
            const Vec2 p[5] = {{c.x - size * 0.8f, c.y - size * 0.8f}, {c.x + size * 0.8f, c.y - size * 0.8f},
                               {c.x + size * 0.8f, c.y + size * 0.1f}, {c.x, c.y + size},
                               {c.x - size * 0.8f, c.y + size * 0.1f}};
            r.polygon(p, 5, color);
            break;
        }
        case EchoObstacle::Power::Magnet:
            r.arc(c, size * 0.62f, size * 0.5f, 0.0f, kPi, color);
            for (int side = -1; side <= 1; side += 2) {
                const float x = c.x + side * size * 0.62f - size * 0.25f;
                r.rect({x, c.y - size * 0.55f, size * 0.5f, size * 0.55f}, color);
                r.rect({x, c.y - size * 0.95f, size * 0.5f, size * 0.3f}, kSolid);
            }
            break;
        case EchoObstacle::Power::Twin:
            for (int side = -1; side <= 1; side += 2) {
                const Color tint = side < 0 ? kReal : kEcho;
                r.ellipse({c.x + side * size * 0.45f, c.y - size * 0.45f}, size * 0.32f, size * 0.32f, tint);
                r.line({c.x + side * size * 0.45f, c.y + size * 0.1f}, {c.x + side * size * 0.45f, c.y + size * 0.65f},
                       size * 0.52f, tint);
            }
            break;
    }
}

}  // namespace echoart
