#pragma once

#include "core/rng.h"
#include "gfx/renderer.h"

// A small fixed pool of round sparks. No allocation during play.
class Particles {
public:
    void clear() {
        for (Spark& s : sparks_) s.life = 0.0f;
    }

    void burst(Rng& rng, Vec2 at, Color color, int count, float speed) {
        for (int i = 0; i < count; ++i) {
            Spark& s = sparks_[next_++ % kCapacity];
            const Vec2 direction = fromAngle(rng.range(0.0f, kTau));
            s = {at, direction * rng.range(speed * 0.3f, speed), rng.range(0.35f, 0.8f), 0.8f,
                 rng.range(7.0f, 15.0f), color};
        }
    }

    void update(float dt) {
        const float drag = std::exp(-3.0f * dt);
        for (Spark& s : sparks_) {
            if (s.life <= 0.0f) continue;
            s.life -= dt;
            s.position = s.position + s.velocity * dt;
            s.velocity = s.velocity * drag;
        }
    }

    void draw(Renderer& r) const {
        for (const Spark& s : sparks_) {
            if (s.life <= 0.0f) continue;
            const float left = s.life / s.total;
            r.circle(s.position, s.size * (0.25f + 0.3f * left), s.color.alpha(saturate(left * 1.6f)));
        }
    }

private:
    struct Spark {
        Vec2 position, velocity;
        float life = 0.0f, total = 1.0f, size = 0.0f;
        Color color;
    };

    static constexpr unsigned kCapacity = 96;
    Spark sparks_[kCapacity]{};
    unsigned next_ = 0;
};
