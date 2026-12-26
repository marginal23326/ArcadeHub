#pragma once

#include <cmath>
#include <cstdint>

#include "core/math.h"

struct Color {
    uint8_t r = 0, g = 0, b = 0, a = 255;

    constexpr Color() = default;
    constexpr Color(uint8_t red, uint8_t green, uint8_t blue, uint8_t alpha = 255)
        : r(red), g(green), b(blue), a(alpha) {}

    Color alpha(float opacity) const {
        return {r, g, b, static_cast<uint8_t>(a * saturate(opacity) + 0.5f)};
    }
};

// 0xRRGGBB
constexpr Color rgb(uint32_t hex) {
    return {static_cast<uint8_t>(hex >> 16), static_cast<uint8_t>(hex >> 8),
            static_cast<uint8_t>(hex)};
}

inline Color mix(Color a, Color b, float t) {
    t = saturate(t);
    auto channel = [t](uint8_t x, uint8_t y) {
        return static_cast<uint8_t>(x + (y - x) * t + 0.5f);
    };
    return {channel(a.r, b.r), channel(a.g, b.g), channel(a.b, b.b), channel(a.a, b.a)};
}

// Multiplies brightness, keeping alpha.
inline Color shade(Color c, float factor) {
    auto channel = [factor](uint8_t x) {
        return static_cast<uint8_t>(clampf(x * factor, 0.0f, 255.0f));
    };
    return {channel(c.r), channel(c.g), channel(c.b), c.a};
}

inline Color hsv(float hueDegrees, float s, float v) {
    const float h = std::fmod(hueDegrees, 360.0f) / 60.0f;
    const float c = v * s;
    const float x = c * (1.0f - std::fabs(std::fmod(h, 2.0f) - 1.0f));
    float r = 0, g = 0, b = 0;
    switch (static_cast<int>(h)) {
        case 0: r = c; g = x; break;
        case 1: r = x; g = c; break;
        case 2: g = c; b = x; break;
        case 3: g = x; b = c; break;
        case 4: r = x; b = c; break;
        default: r = c; b = x; break;
    }
    const float m = v - c;
    auto channel = [m](float x0) { return static_cast<uint8_t>((x0 + m) * 255.0f + 0.5f); };
    return {channel(r), channel(g), channel(b)};
}
