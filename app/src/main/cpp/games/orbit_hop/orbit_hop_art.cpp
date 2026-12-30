#include "games/orbit_hop/orbit_hop_art.h"

#include <algorithm>
#include <cmath>

namespace orbitart {
namespace {

constexpr float kW = Renderer::kWidth;
constexpr float kH = Renderer::kHeight;
constexpr Color kWhite = rgb(0xFFFFFF);

using Type = OrbitPlanet::Type;

struct Sky {
    Color top, bottom, cloudA, cloudB;
};
constexpr Sky kSkies[OrbitHopGame::kZones] = {
    {rgb(0x050A20), rgb(0x12315C), rgb(0x2D6CDF), rgb(0x35C7C7)},  // low orbit
    {rgb(0x0C0810), rgb(0x2E1D1E), rgb(0xC77B3A), rgb(0x8A4A5C)},  // asteroid belt
    {rgb(0x0D0520), rgb(0x2A0F45), rgb(0xE0489F), rgb(0x25D0B0)},  // nebula
    {rgb(0x040206), rgb(0x1E0710), rgb(0xD6422A), rgb(0x5A1E78)},  // event horizon
    {rgb(0x0A0A24), rgb(0x2B1E58), rgb(0xFFC76B), rgb(0x6F8CFF)},  // galaxy core
};

float noise(uint32_t i, uint32_t salt) {
    uint32_t h = i * 2654435761u + salt * 40503u;
    h ^= h >> 15;
    h *= 2246822519u;
    h ^= h >> 13;
    return static_cast<float>(h & 0xFFFF) / 65536.0f;
}

float wrap(float v, float span) {
    v = std::fmod(v, span);
    return v < 0.0f ? v + span : v;
}

void rock(Renderer& r, Vec2 c, float radius, float angle, uint32_t seed, Color fill) {
    constexpr int kSides = 9;
    Vec2 p[kSides];
    for (int i = 0; i < kSides; ++i) {
        p[i] = c + fromAngle(angle + i * kTau / kSides) * (radius * (0.82f + noise(seed, i + 1) * 0.3f));
    }
    r.polygon(p, kSides, fill);
}

// A segment of a tilted ellipse, drawn as short strokes: a ring around a planet.
void ellipseArc(Renderer& r, Vec2 c, float rx, float ry, float tilt, float from, float to, float width,
                Color color) {
    const Vec2 ax = fromAngle(tilt), ay{-ax.y, ax.x};
    const auto at = [&](float a) { return c + ax * (std::cos(a) * rx) + ay * (std::sin(a) * ry); };
    constexpr int kSteps = 14;
    Vec2 previous = at(from);
    for (int i = 1; i <= kSteps; ++i) {
        const Vec2 next = at(lerp(from, to, static_cast<float>(i) / kSteps));
        const Vec2 n = normalize({previous.y - next.y, next.x - previous.x}) * (width * 0.5f);
        r.quad(previous + n, next + n, next - n, previous - n, color);
        previous = next;
    }
}

void sphere(Renderer& r, Vec2 c, float radius, Color base) {
    r.circle(c, radius, shade(base, 0.55f));
    r.ellipse(c + Vec2{-radius * 0.12f, -radius * 0.12f}, radius * 0.86f, radius * 0.86f, base);
}

void shine(Renderer& r, Vec2 c, float radius) {
    r.glow(c + Vec2{-radius * 0.35f, -radius * 0.38f}, radius * 0.75f, kWhite.alpha(0.45f));
}

void terra(Renderer& r, const OrbitPlanet& p, Vec2 c, float time) {
    static constexpr Color kSeas[5] = {rgb(0x2E8BFF), rgb(0xD9623E), rgb(0x9A6BEB), rgb(0x2FB7A0), rgb(0xE6A23C)};
    static constexpr Color kLands[5] = {rgb(0x58D68D), rgb(0xF2A65A), rgb(0xD7B8FF), rgb(0xC9F27C), rgb(0xFFE19A)};
    const int look = static_cast<int>(p.seed % 5);
    constexpr float radius = 40.0f;
    r.glow(c, radius * 2.3f, kSeas[look].alpha(0.45f));
    sphere(r, c, radius, kSeas[look]);
    for (int i = 0; i < 3; ++i) {
        // Continents drift round with the planet's turning.
        const float u = wrap(noise(p.seed, i + 20) + time * 0.06f, 1.0f);
        const float x = std::cos(u * kPi) * -radius * 0.62f;
        const float y = (i - 1) * radius * 0.46f;
        const float squash = std::sin(u * kPi);
        r.ellipse(c + Vec2{x, y}, 15.0f * squash + 2.0f, 9.0f + noise(p.seed, i + 30) * 5.0f, kLands[look]);
    }
    shine(r, c, radius);
}

void giant(Renderer& r, const OrbitPlanet& p, Vec2 c) {
    static constexpr Color kBases[3] = {rgb(0xE8B06A), rgb(0x7FA8FF), rgb(0xF07FA8)};
    const Color base = kBases[p.seed % 3];
    constexpr float radius = 62.0f;
    const float tilt = -0.35f + noise(p.seed, 3) * 0.3f;
    const Color ring = mix(base, kWhite, 0.5f);
    r.glow(c, radius * 2.0f, base.alpha(0.35f));
    ellipseArc(r, c, 100.0f, 30.0f, tilt, kPi, kTau, 10.0f, ring.alpha(0.55f));
    sphere(r, c, radius, base);
    for (int i = 0; i < 4; ++i) {
        const float y = -34.0f + i * 22.0f + noise(p.seed, i + 4) * 8.0f;
        const float half = std::sqrt(std::max(0.0f, radius * radius - y * y)) - 7.0f;
        r.line(c + Vec2{-half, y}, c + Vec2{half, y}, 8.0f, (i & 1 ? shade(base, 0.7f) : mix(base, kWhite, 0.3f)).alpha(0.8f));
    }
    shine(r, c, radius);
    ellipseArc(r, c, 100.0f, 30.0f, tilt, 0.0f, kPi, 10.0f, ring.alpha(0.9f));
}

void dwarf(Renderer& r, Vec2 c, float time) {
    const Color core = rgb(0xBFE8FF);
    const float pulse = 1.0f + std::sin(time * 9.0f) * 0.08f;
    for (int i = 0; i < 2; ++i) {
        const float a = time * 2.4f + i * kPi;
        const Vec2 tip = c + fromAngle(a) * 118.0f;
        const Vec2 beam[3] = {c, tip + fromAngle(a + kPi * 0.5f) * 14.0f, tip - fromAngle(a + kPi * 0.5f) * 14.0f};
        r.polygon(beam, 3, core.alpha(0.3f));
    }
    r.glow(c, 80.0f * pulse, rgb(0x5BA8FF).alpha(0.8f));
    r.circle(c, 22.0f * pulse, core);
    r.circle(c, 12.0f, kWhite);
}

void crumble(Renderer& r, const OrbitPlanet& p, Vec2 c, float crack) {
    const Color stone = rgb(0x9C8575);
    const Vec2 jitter = crack > 0.5f
                            ? Vec2{std::sin(crack * 190.0f), std::cos(crack * 230.0f)} * ((crack - 0.5f) * 8.0f)
                            : Vec2{};
    c = c + jitter;
    rock(r, c, 46.0f, 0.0f, p.seed, shade(stone, 0.65f));
    rock(r, c + Vec2{-4, -5}, 38.0f, 0.3f, p.seed + 1, stone);
    r.ellipse(c + Vec2{-12, -8}, 9, 7, shade(stone, 0.6f));
    r.ellipse(c + Vec2{14, 10}, 12, 10, shade(stone, 0.6f));
    r.ellipse(c + Vec2{8, -17}, 5, 4, shade(stone, 0.6f));
    // Cracks spread while the ship lingers.
    const Color lava = mix(rgb(0x5A2A20), rgb(0xFF8A3D), crack);
    for (int i = 0; i < 4; ++i) {
        if (crack * 4.0f <= i * 0.7f) continue;
        const float a = i * 1.7f + noise(p.seed, i + 7);
        const Vec2 mid = c + fromAngle(a) * 22.0f + fromAngle(a + 1.5f) * 8.0f;
        r.line(c, mid, 4.0f, lava);
        r.line(mid, c + fromAngle(a + 0.15f) * 44.0f, 3.0f, lava);
    }
}

void reverser(Renderer& r, Vec2 c, float time, float spin) {
    const Color body = rgb(0xB46BFF);
    r.glow(c, 86.0f, body.alpha(0.5f));
    sphere(r, c, 36.0f, body);
    r.ring(c, 21.0f, 4.0f, kWhite.alpha(0.75f));
    for (int i = 0; i < 3; ++i) {
        const float a = time * 2.0f * spin + i * kTau / 3.0f;
        const Vec2 at = c + fromAngle(a) * 52.0f;
        const Vec2 ahead = fromAngle(a + kPi * 0.5f * spin);
        const Vec2 side = fromAngle(a);
        const Vec2 arrow[3] = {at + ahead * 13.0f, at - ahead * 5.0f + side * 10.0f, at - ahead * 5.0f - side * 10.0f};
        r.polygon(arrow, 3, rgb(0xFFD0FF));
    }
}

void sling(Renderer& r, Vec2 c, float time) {
    const Color body = rgb(0x6DF27A);
    r.glow(c, 90.0f, body.alpha(0.45f));
    sphere(r, c, 34.0f, rgb(0x1F9E66));
    for (int i = 0; i < 3; ++i) {
        const float x = wrap(time * 46.0f + i * 14.0f, 42.0f) - 24.0f;
        const float alpha = 1.0f - std::fabs(x) / 26.0f;
        r.line(c + Vec2{x - 7, -13}, c + Vec2{x + 7, 0}, 6.0f, body.alpha(alpha));
        r.line(c + Vec2{x + 7, 0}, c + Vec2{x - 7, 13}, 6.0f, body.alpha(alpha));
    }
}

void wormhole(Renderer& r, Vec2 c, float time) {
    r.glow(c, 110.0f, rgb(0x9B5CFF).alpha(0.7f));
    r.circle(c, 46.0f, rgb(0x120428));
    static constexpr Color kArms[3] = {rgb(0x5BE3FF), rgb(0xC07BFF), rgb(0xFF6AD5)};
    for (int i = 0; i < 9; ++i) {
        const float radius = 50.0f - i * 4.6f;
        r.arc(c, radius, 5.0f - i * 0.3f, time * (1.6f + i * 0.45f) + i * 2.1f, 2.0f, kArms[i % 3]);
    }
    r.circle(c, 9.0f, kWhite);
}

}  // namespace

const char* zoneName(int zone) {
    static constexpr const char* kNames[OrbitHopGame::kZones] = {
        "Low Orbit", "Asteroid Belt", "Nebula", "Event Horizon", "Galaxy Core"};
    return kNames[zone];
}

void backdrop(Renderer& r, int zone, int from, float fade, float cameraY, float time) {
    const Sky& a = kSkies[from];
    const Sky& b = kSkies[zone];
    r.rect({-400, -400, kW + 800, 400}, mix(a.top, b.top, fade));
    r.verticalGradient({-40, 0, kW + 80, kH + 40}, mix(a.top, b.top, fade), mix(a.bottom, b.bottom, fade));
    const Color cloudA = mix(a.cloudA, b.cloudA, fade), cloudB = mix(a.cloudB, b.cloudB, fade);
    const float strength = zone == 2 ? 0.34f : 0.18f;
    for (int i = 0; i < 5; ++i) {
        const float y = wrap(noise(i, 70) * 1500.0f - cameraY * 0.05f, 1500.0f) - 210.0f;
        const float x = noise(i, 71) * kW + std::sin(time * 0.07f + i) * 60.0f;
        r.light({x, y}, 300.0f + noise(i, 72) * 240.0f, 150.0f + noise(i, 73) * 120.0f,
                (i & 1 ? cloudA : cloudB).alpha(strength));
    }
    // Two layers of stars.
    for (int i = 0; i < 90; ++i) {
        const float depth = 0.05f + (i % 3) * 0.06f;
        const float y = wrap(noise(i, 80) * kH - cameraY * depth, kH);
        const float size = 2.0f + (i % 3) * 1.4f;
        const float twinkle = i % 7 == 0 ? 0.3f * std::sin(time * 3.0f + i) : 0.0f;
        r.rect({noise(i, 81) * kW, y, size, size}, kWhite.alpha(0.18f + (i % 3) * 0.16f + twinkle));
    }

    r.push();
    r.fade(fade < 0.5f ? 1.0f - fade * 2.0f : fade * 2.0f - 1.0f);
    switch (fade < 0.5f ? from : zone) {
        case 0: {
            // Home, sinking away below.
            const float sink = std::max(0.0f, -cameraY - 720.0f);
            const float top = 930.0f + sink * 0.12f;
            if (top < kH + 60.0f) {
                const Vec2 home{960.0f, top + 1500.0f};
                r.light({960.0f, top + 30.0f}, 1100.0f, 130.0f, rgb(0x4FB8FF).alpha(0.55f));
                r.circle(home, 1500.0f, rgb(0x123E7A));
                r.ring(home, 1497.0f, 8.0f, rgb(0x8FE3FF).alpha(0.9f));
                for (int i = 0; i < 9; ++i) {
                    r.ellipse({120.0f + i * 215.0f, top + 80.0f + noise(i, 90) * 110.0f + std::fabs(i - 4.0f) * 9.0f},
                              60.0f + noise(i, 91) * 90.0f, 16.0f + noise(i, 92) * 14.0f,
                              (i & 1 ? rgb(0x2C8C6A) : rgb(0x3A6FB5)).alpha(0.85f));
                }
            }
            break;
        }
        case 1:
            for (int i = 0; i < 26; ++i) {
                const float depth = 0.12f + (i % 3) * 0.1f;
                const float y = wrap(noise(i, 95) * 1300.0f - cameraY * depth, 1300.0f) - 110.0f;
                const float x = wrap(noise(i, 96) * kW + time * (6.0f + (i % 3) * 6.0f), kW + 100.0f) - 50.0f;
                rock(r, {x, y}, 10.0f + (i % 3) * 13.0f, time * (noise(i, 97) - 0.5f), i,
                     mix(rgb(0x2A1D1C), rgb(0x5A4038), (i % 3) / 2.0f));
            }
            break;
        case 2:
            for (int i = 0; i < 16; ++i) {
                const float y = wrap(noise(i, 100) * 1200.0f - cameraY * 0.14f, 1200.0f) - 60.0f;
                const Vec2 c{noise(i, 101) * kW, y};
                const float s = 7.0f + noise(i, 102) * 12.0f;
                const float alpha = 0.35f + 0.35f * std::sin(time * 1.6f + i * 2.0f);
                r.line(c + Vec2{-s, 0}, c + Vec2{s, 0}, 2.5f, kWhite.alpha(alpha));
                r.line(c + Vec2{0, -s}, c + Vec2{0, s}, 2.5f, kWhite.alpha(alpha));
            }
            break;
        case 3: {
            // A great black hole far behind everything, kept hazy so that it is
            // never taken for one of the deadly ones.
            const Vec2 c{1500.0f, 300.0f};
            r.light(c, 520.0f, 300.0f, rgb(0xFF5A2A).alpha(0.22f));
            for (int i = 0; i < 3; ++i) {
                ellipseArc(r, c, 330.0f - i * 62.0f, 92.0f - i * 17.0f, -0.24f, kPi, kTau, 10.0f,
                           rgb(0xFF8A3D).alpha(0.06f + i * 0.04f));
            }
            r.circle(c, 92.0f, rgb(0x000000).alpha(0.45f));
            r.glow(c, 170.0f, rgb(0xFF8A3D).alpha(0.12f));
            for (int i = 0; i < 3; ++i) {
                ellipseArc(r, c, 330.0f - i * 62.0f, 92.0f - i * 17.0f, -0.24f, 0.0f, kPi, 10.0f,
                           rgb(0xFF8A3D).alpha(0.08f + i * 0.05f));
            }
            break;
        }
        default: {
            const Vec2 c{960.0f, 520.0f};
            r.light(c, 520.0f, 360.0f, rgb(0xFFD08A).alpha(0.3f));
            for (int i = 0; i < 150; ++i) {
                const float d = 30.0f + (i / 3) * 14.0f;
                const float angle = d * 0.0085f + (i % 3) * kTau / 3.0f + time * 0.06f + noise(i, 110) * 0.5f;
                const float size = 2.0f + noise(i, 111) * 4.0f;
                r.ellipse(c + Vec2{std::cos(angle) * d * 1.25f, std::sin(angle) * d * 0.7f}, size, size,
                          (i % 3 ? rgb(0xFFE6BD) : rgb(0x9FB4FF)).alpha(0.4f));
            }
            break;
        }
    }
    r.pop();
}

void rails(Renderer& r, float cameraY, float time, float left, float right) {
    for (int side = 0; side < 2; ++side) {
        const float x = side ? OrbitHopGame::kRailRight : OrbitHopGame::kRailLeft;
        const float flash = side ? right : left;
        const Color color = mix(kAim, kWhite, flash);
        r.light({x, kH * 0.5f}, 26.0f + flash * 50.0f, kH * 0.75f, color.alpha(0.2f + flash * 0.6f));
        r.rect({x - 1.5f, 0.0f, 3.0f, kH}, color.alpha(0.22f + flash * 0.6f));
        const float offset = wrap(-cameraY + time * (side ? -60.0f : 60.0f), 90.0f);
        for (float y = offset - 90.0f; y < kH; y += 90.0f) {
            r.rect({x - 4.0f, y, 8.0f, 30.0f}, color.alpha(0.4f + flash * 0.5f));
        }
    }
}

void planet(Renderer& r, const OrbitPlanet& p, Vec2 at, Focus focus, float time, float spin, float crack) {
    r.push();
    if (focus == Focus::Passed) r.fade(0.42f);
    switch (p.type) {
        case Type::Terra: terra(r, p, at, time); break;
        case Type::Giant: giant(r, p, at); break;
        case Type::Dwarf: dwarf(r, at, time); break;
        case Type::Crumble: crumble(r, p, at, crack); break;
        case Type::Reverser: reverser(r, at, time, spin); break;
        case Type::Sling: sling(r, at, time); break;
        case Type::Wormhole: wormhole(r, at, time); break;
    }
    // The orbit: a ring of turning dots.
    const Color color = focus == Focus::Current ? kWhite : p.type == Type::Sling ? rgb(0x8CFF96) : kAim;
    const int dots = static_cast<int>(p.orbit * 0.24f);
    const float turn = time * (focus == Focus::Current ? spin * 0.5f : 0.25f);
    for (int i = 0; i < dots; ++i) {
        r.ellipse(at + fromAngle(turn + i * kTau / dots) * p.orbit, 3.0f, 3.0f,
                  color.alpha(focus == Focus::Ahead ? 0.75f : 0.35f));
    }
    r.pop();
}

void hazard(Renderer& r, const OrbitHazard& h, Vec2 at, float time) {
    switch (h.kind) {
        case OrbitHazard::Kind::Asteroid: {
            const auto seed = static_cast<uint32_t>(h.phase * 1000.0f);
            r.glow(at, h.radius * 2.0f, rgb(0xFF9A5A).alpha(0.25f));
            rock(r, at, h.radius * 1.08f, time * 0.8f, seed, rgb(0x6E5248));
            rock(r, at + Vec2{-4, -4}, h.radius * 0.75f, time * 0.8f, seed, rgb(0x9A7660));
            r.ellipse(at + fromAngle(time * 0.8f) * 12.0f, 7, 7, rgb(0x5A4038));
            break;
        }
        case OrbitHazard::Kind::BlackHole:
            r.glow(at, 190.0f, rgb(0xFF6A2A).alpha(0.4f));
            // Rings falling inwards show the pull.
            for (int i = 0; i < 3; ++i) {
                const float u = 1.0f - wrap(time * 0.6f + i / 3.0f, 1.0f);
                r.ring(at, h.radius + u * 130.0f, 2.5f, rgb(0xFFB07A).alpha(0.35f * (1.0f - u)));
            }
            for (int i = 0; i < 5; ++i) {
                r.arc(at, h.radius + 9.0f + i * 4.0f, 4.0f, time * (5.0f - i * 0.7f) + i * 1.3f, 3.4f,
                      mix(rgb(0xFFE0A0), rgb(0xFF3A2A), i / 4.0f));
            }
            r.circle(at, h.radius, rgb(0x000000));
            break;
        case OrbitHazard::Kind::Comet: {
            if (at.x < -40.0f) {
                // Warn of one coming in from the left.
                if (at.x > -420.0f && std::fmod(time, 0.3f) < 0.18f) {
                    const float x = OrbitHopGame::kRailLeft + 46.0f;
                    const Vec2 sign[3] = {{x, at.y - 24}, {x + 26, at.y + 20}, {x - 26, at.y + 20}};
                    r.polygon(sign, 3, rgb(0xFF6A6A));
                    r.rect({x - 3, at.y - 10, 6, 17}, rgb(0x200808));
                    r.rect({x - 3, at.y + 11, 6, 6}, rgb(0x200808));
                }
                break;
            }
            const Vec2 back = normalize({-3200.0f, -160.0f});
            for (int i = 6; i >= 1; --i) {
                r.circle(at + back * (i * 20.0f), h.radius * (1.0f - i * 0.12f),
                         rgb(0x7FD8FF).alpha(0.5f - i * 0.065f));
            }
            r.glow(at, 70.0f, rgb(0x9FE8FF).alpha(0.8f));
            r.circle(at, h.radius * 0.75f, kWhite);
            break;
        }
        case OrbitHazard::Kind::None: break;
    }
}

void moon(Renderer& r, const OrbitPlanet& p, Vec2 centre, Vec2 m) {
    r.ring(centre, p.moonRadius(), 1.5f, rgb(0xFF8A8A).alpha(0.25f));
    r.glow(m, 40.0f, rgb(0xFF8A8A).alpha(0.4f));
    sphere(r, m, 20.0f, rgb(0xC9C4D6));
    r.ellipse(m + Vec2{4, 3}, 5, 5, rgb(0x8E889F));
    r.ellipse(m + Vec2{-7, -4}, 3, 3, rgb(0x8E889F));
}

void mote(Renderer& r, Vec2 at, float time) {
    const float s = 13.0f + std::sin(time * 5.0f + at.x) * 2.5f;
    r.glow(at, 28.0f, kPerfect.alpha(0.45f));
    const Vec2 tall[4] = {{at.x, at.y - s}, {at.x + s * 0.3f, at.y}, {at.x, at.y + s}, {at.x - s * 0.3f, at.y}};
    const Vec2 wide[4] = {{at.x - s, at.y}, {at.x, at.y - s * 0.3f}, {at.x + s, at.y}, {at.x, at.y + s * 0.3f}};
    r.polygon(tall, 4, kPerfect);
    r.polygon(wide, 4, kPerfect);
}

void supernova(Renderer& r, float top, float time) {
    if (top > kH + 340.0f) return;
    if (top > kH) {
        // Not yet in view: a glow that warns of it.
        const float near = 1.0f - (top - kH) / 340.0f;
        r.verticalGradient({0, kH - 160.0f, kW, 160.0f}, rgb(0xFF5A2A).alpha(0.0f), rgb(0xFF5A2A).alpha(0.45f * near));
        return;
    }
    constexpr float step = 96.0f;
    const auto wave = [&](float x) {
        return top + std::sin(x * 0.013f + time * 3.1f) * 16.0f + std::sin(x * 0.031f - time * 4.7f) * 9.0f;
    };
    r.verticalGradient({0, top - 150.0f, kW, 150.0f}, rgb(0xFF7A2A).alpha(0.0f), rgb(0xFF7A2A).alpha(0.4f));
    for (float x = 0.0f; x < kW; x += step) {
        const float y0 = wave(x), y1 = wave(x + step);
        const Vec2 rim[4] = {{x, y0}, {x + step, y1}, {x + step, y1 + 60.0f}, {x, y0 + 60.0f}};
        const Color hot[4] = {rgb(0xFFF3C0), rgb(0xFFF3C0), rgb(0xFF6A1F), rgb(0xFF6A1F)};
        r.shadedQuad(rim, hot);
        const float floor = std::max(kH + 60.0f, std::max(y0, y1) + 61.0f);
        const Vec2 body[4] = {{x, y0 + 60.0f}, {x + step, y1 + 60.0f}, {x + step, floor}, {x, floor}};
        const Color deep[4] = {rgb(0xFF6A1F), rgb(0xFF6A1F), rgb(0x5A0A1E), rgb(0x5A0A1E)};
        r.shadedQuad(body, deep);
    }
    for (int i = 0; i < 22; ++i) {
        const float u = wrap(time * (0.5f + noise(i, 120)) + noise(i, 121), 1.0f);
        const Vec2 at{noise(i, 122) * kW, wave(noise(i, 122) * kW) - u * 120.0f};
        const float size = 7.0f * (1.0f - u);
        r.ellipse(at, size, size, rgb(0xFFC76B).alpha(1.0f - u));
    }
}

const char* shipName(int ship) {
    static constexpr const char* kNames[kShips] = {"Scout", "Dart", "Saucer", "Comet", "Phoenix"};
    return kNames[ship];
}

Color trailColor(int ship, float time) {
    switch (ship) {
        case 1: return rgb(0xFF5F8F);
        case 2: return rgb(0x8CFF96);
        case 3: return rgb(0xC9A2FF);
        case 4: return mix(rgb(0xFF4A2A), rgb(0xFFD45C), 0.5f + 0.5f * std::sin(time * 9.0f));
        default: return kAim;
    }
}

void ship(Renderer& r, int which, Vec2 at, Vec2 heading, float time, float scale) {
    const Vec2 f = normalize(heading), s{-f.y, f.x};
    const auto p = [&](float along, float across) { return at + f * (along * scale) + s * (across * scale); };
    const Color trail = trailColor(which, time);
    const float flame = 12.0f + std::sin(time * 40.0f) * 4.0f;
    r.glow(at, 46.0f * scale, trail.alpha(0.55f));
    switch (which) {
        case 1: {
            r.quad(p(-10, -5), p(-10, 5), p(-10 - flame, 1), p(-10 - flame, -1), trail);
            const Vec2 wing[3] = {p(24, 0), p(-15, 17), p(-7, 0)};
            const Vec2 other[3] = {p(24, 0), p(-7, 0), p(-15, -17)};
            r.polygon(wing, 3, rgb(0xFF9AB8));
            r.polygon(other, 3, kWhite);
            break;
        }
        case 2:
            r.ellipse(p(0, 0), 25.0f * scale, 11.0f * scale, rgb(0xB8C4D9), std::sin(time * 4.0f) * 0.12f);
            r.circle(at + Vec2{0, -7 * scale}, 10.0f * scale, rgb(0x8CFFD0));
            for (int i = -1; i <= 1; ++i) {
                r.circle(at + Vec2{i * 14.0f * scale, 3 * scale}, 3.0f * scale,
                         hsv(time * 300.0f + i * 90.0f + 360.0f, 0.7f, 1.0f));
            }
            break;
        case 3:
            for (int i = 0; i < 3; ++i) {
                r.circle(p(0, 0) + fromAngle(time * 7.0f + i * kTau / 3.0f) * (17.0f * scale), 4.5f * scale, trail);
            }
            r.circle(at, 12.0f * scale, kWhite);
            break;
        case 4: {
            const float flap = std::sin(time * 12.0f) * 5.0f;
            const Vec2 left[3] = {p(8, -3), p(-18, -22 - flap), p(-6, -2)};
            const Vec2 right[3] = {p(8, 3), p(-6, 2), p(-18, 22 + flap)};
            const Vec2 tail[3] = {p(-6, -5), p(-14 - flame * 1.3f, 0), p(-6, 5)};
            r.polygon(tail, 3, rgb(0xFF4A2A));
            r.polygon(left, 3, rgb(0xFF9A2A));
            r.polygon(right, 3, rgb(0xFF9A2A));
            r.line(p(-8, 0), p(14, 0), 11.0f * scale, rgb(0xFFE08A));
            const Vec2 beak[3] = {p(25, 0), p(15, -5), p(15, 5)};
            r.polygon(beak, 3, kWhite);
            break;
        }
        default: {
            const Vec2 fire[3] = {p(-10, -6), p(-12 - flame, 0), p(-10, 6)};
            r.polygon(fire, 3, rgb(0xFFB04A));
            const Vec2 finA[3] = {p(-2, -7), p(-14, -15), p(-11, -5)};
            const Vec2 finB[3] = {p(-2, 7), p(-11, 5), p(-14, 15)};
            r.polygon(finA, 3, rgb(0xFF5A6A));
            r.polygon(finB, 3, rgb(0xFF5A6A));
            r.line(p(-6, 0), p(9, 0), 18.0f * scale, kWhite);
            const Vec2 nose[3] = {p(22, 0), p(10, -8), p(10, 8)};
            r.polygon(nose, 3, rgb(0xFF5A6A));
            r.circle(p(3, 0), 4.5f * scale, rgb(0x2A6CD6));
            break;
        }
    }
}

}  // namespace orbitart
