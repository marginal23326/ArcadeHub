#pragma once

#include <cstdio>

#include "core/rng.h"
#include "gfx/renderer.h"

// Sparks, tumbling shards, shockwave rings and floating score text in fixed
// pools, so nothing is allocated while playing.
class Fx {
public:
    void clear() {
        for (Bit& b : bits_) b.life = 0.0f;
        for (Wave& w : waves_) w.life = 0.0f;
        for (Popup& p : popups_) p.life = 0.0f;
    }

    void burst(Rng& rng, Vec2 at, Color color, int count, float speed, float gravity = 0.0f,
               bool shards = false) {
        for (int i = 0; i < count; ++i) {
            const Vec2 dir = fromAngle(rng.range(0.0f, kTau));
            const float life = rng.range(0.35f, 0.8f);
            bits_[nextBit_++ % kBits] = {at, dir * rng.range(speed * 0.25f, speed), life, life,
                                         rng.range(5.0f, 12.0f), gravity, rng.range(0.0f, kTau),
                                         rng.range(-12.0f, 12.0f), color, shards};
        }
    }

    // A single spark with a chosen velocity: trails, dust, exhaust.
    void emit(Vec2 at, Vec2 velocity, Color color, float size, float life, float gravity = 0.0f) {
        bits_[nextBit_++ % kBits] = {at, velocity, life, life, size, gravity, 0.0f, 0.0f, color, false};
    }

    void wave(Vec2 at, Color color, float from, float to, float life = 0.4f, float width = 8.0f) {
        waves_[nextWave_++ % kWaves] = {at, from, to, life, life, width, color};
    }

    void popup(Vec2 at, const char* text, Color color, float size = 1.0f) {
        Popup& p = popups_[nextPopup_++ % kPopups];
        p.at = at;
        p.life = 1.0f;
        p.size = size;
        p.color = color;
        std::snprintf(p.text, sizeof(p.text), "%s", text);
    }

    void update(float dt) {
        const float drag = std::exp(-2.6f * dt);
        for (Bit& b : bits_) {
            if (b.life <= 0.0f) continue;
            b.life -= dt;
            b.at = b.at + b.velocity * dt;
            b.velocity = b.velocity * drag;
            b.velocity.y += b.gravity * dt;
            b.angle += b.spin * dt;
        }
        for (Wave& w : waves_) w.life -= w.life > 0.0f ? dt : 0.0f;
        for (Popup& p : popups_) {
            if (p.life <= 0.0f) continue;
            p.life -= dt * 1.1f;
            p.at.y -= 90.0f * dt * p.life;
        }
    }

    void draw(Renderer& r) const {
        for (const Wave& w : waves_) {
            if (w.life <= 0.0f) continue;
            const float left = w.life / w.total;
            r.ring(w.at, lerp(w.to, w.from, left * left), w.width * left + 1.0f, w.color.alpha(left));
        }
        for (const Bit& b : bits_) {
            if (b.life <= 0.0f) continue;
            const float left = b.life / b.total;
            const Color color = b.color.alpha(saturate(left * 1.7f));
            const float size = b.size * (0.4f + 0.6f * left);
            if (b.shard) {
                const Vec2 a = fromAngle(b.angle) * (size * 1.7f);
                const Vec2 c = fromAngle(b.angle + 2.4f) * size;
                const Vec2 d = fromAngle(b.angle - 2.4f) * size;
                const Vec2 points[3] = {b.at + a, b.at + c, b.at + d};
                r.polygon(points, 3, color);
            } else {
                r.ellipse(b.at, size * 0.55f, size * 0.55f, color);
            }
        }
    }

    // Drawn apart from the rest so that shake and camera need not move the text.
    void drawPopups(Renderer& r) const {
        for (const Popup& p : popups_) {
            if (p.life <= 0.0f) continue;
            const float pop = 1.0f + std::max(0.0f, p.life - 0.85f) * 2.0f;
            r.text(TextStyle::Label, p.text, p.at.x + 3.0f, p.at.y + 3.0f,
                   Color{0, 0, 0}.alpha(p.life * 1.4f), Align::Center, p.size * pop);
            r.text(TextStyle::Label, p.text, p.at.x, p.at.y, p.color.alpha(p.life * 2.0f),
                   Align::Center, p.size * pop);
        }
    }

private:
    struct Bit {
        Vec2 at, velocity;
        float life = 0.0f, total = 1.0f, size = 0.0f, gravity = 0.0f, angle = 0.0f, spin = 0.0f;
        Color color;
        bool shard = false;
    };
    struct Wave {
        Vec2 at;
        float from = 0.0f, to = 0.0f, life = 0.0f, total = 1.0f, width = 0.0f;
        Color color;
    };
    struct Popup {
        Vec2 at;
        float life = 0.0f, size = 1.0f;
        Color color;
        char text[40] = {};
    };

    static constexpr unsigned kBits = 160;
    static constexpr unsigned kWaves = 8;
    static constexpr unsigned kPopups = 8;
    Bit bits_[kBits]{};
    Wave waves_[kWaves]{};
    Popup popups_[kPopups]{};
    unsigned nextBit_ = 0, nextWave_ = 0, nextPopup_ = 0;
};
