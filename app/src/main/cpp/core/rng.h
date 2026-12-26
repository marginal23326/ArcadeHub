#pragma once

#include <cstdint>

// Small, fast xorshift generator. Good enough for gameplay, deterministic per seed.
class Rng {
public:
    explicit Rng(uint32_t seed = 0x9E3779B9u) { reseed(seed); }

    void reseed(uint32_t seed) { state_ = seed != 0 ? seed : 0x9E3779B9u; }

    uint32_t next() {
        state_ ^= state_ << 13;
        state_ ^= state_ >> 17;
        state_ ^= state_ << 5;
        return state_;
    }

    // [0, 1)
    float unit() { return static_cast<float>(next() >> 8) * (1.0f / 16777216.0f); }
    float range(float lo, float hi) { return lo + (hi - lo) * unit(); }
    // [0, n)
    int below(int n) { return n > 0 ? static_cast<int>(next() % static_cast<uint32_t>(n)) : 0; }
    bool chance(float probability) { return unit() < probability; }

private:
    uint32_t state_;
};
