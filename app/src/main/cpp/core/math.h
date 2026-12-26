#pragma once

#include <algorithm>
#include <cmath>

constexpr float kPi = 3.14159265358979f;
constexpr float kTau = 2.0f * kPi;

struct Vec2 {
    float x = 0.0f;
    float y = 0.0f;

    Vec2 operator+(Vec2 o) const { return {x + o.x, y + o.y}; }
    Vec2 operator-(Vec2 o) const { return {x - o.x, y - o.y}; }
    Vec2 operator*(float s) const { return {x * s, y * s}; }
};

inline float dot(Vec2 a, Vec2 b) { return a.x * b.x + a.y * b.y; }
inline float cross(Vec2 a, Vec2 b) { return a.x * b.y - a.y * b.x; }
inline float length(Vec2 v) { return std::sqrt(dot(v, v)); }
inline Vec2 fromAngle(float radians) { return {std::cos(radians), std::sin(radians)}; }

inline Vec2 normalize(Vec2 v) {
    const float len = length(v);
    return len > 1e-5f ? v * (1.0f / len) : Vec2{1.0f, 0.0f};
}

inline float clampf(float v, float lo, float hi) { return std::max(lo, std::min(hi, v)); }
inline float saturate(float v) { return clampf(v, 0.0f, 1.0f); }
inline float lerp(float a, float b, float t) { return a + (b - a) * t; }
inline Vec2 lerp(Vec2 a, Vec2 b, float t) { return {lerp(a.x, b.x, t), lerp(a.y, b.y, t)}; }

// Frame-rate independent exponential approach: higher rate converges faster.
inline float approach(float current, float target, float rate, float dt) {
    return current + (target - current) * (1.0f - std::exp(-rate * dt));
}

// Wraps an angle difference into [-pi, pi].
inline float wrapAngle(float a) { return std::remainder(a, kTau); }

inline float easeOutCubic(float t) {
    const float u = 1.0f - saturate(t);
    return 1.0f - u * u * u;
}
