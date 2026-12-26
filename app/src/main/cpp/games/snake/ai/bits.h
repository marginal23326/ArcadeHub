#pragma once

#include <cstdint>
#if defined(__ARM_NEON)
#include <arm_neon.h>
#endif

#include "games/snake/snake_game.h"

// Board sets as bit masks, bit i = cell i. `Bits` lives in core registers (cheap
// single-bit access on 32-bit ARM); `Vec` is the same set in a vector register for
// flood fills.
namespace snake::ai {

static_assert(kCells <= 128 && kBoardSize < 32);

struct Bits {
    uint32_t w[4] = {0, 0, 0, 0};

    void set(int i) { w[i >> 5] |= 1u << (i & 31); }
    void reset(int i) { w[i >> 5] &= ~(1u << (i & 31)); }
    bool test(int i) const { return (w[i >> 5] >> (i & 31)) & 1u; }
    bool any() const { return (w[0] | w[1] | w[2] | w[3]) != 0; }

    friend Bits operator|(const Bits& a, const Bits& b) {
        return {{a.w[0] | b.w[0], a.w[1] | b.w[1], a.w[2] | b.w[2], a.w[3] | b.w[3]}};
    }
    friend Bits operator&(const Bits& a, const Bits& b) {
        return {{a.w[0] & b.w[0], a.w[1] & b.w[1], a.w[2] & b.w[2], a.w[3] & b.w[3]}};
    }
    Bits without(const Bits& b) const {
        return {{w[0] & ~b.w[0], w[1] & ~b.w[1], w[2] & ~b.w[2], w[3] & ~b.w[3]}};
    }

    // Ascending cell order.
    template <typename F>
    void forEach(F&& f) const {
        for (int i = 0; i < 4; ++i) {
            for (uint32_t bits = w[i]; bits != 0; bits &= bits - 1) f(i * 32 + __builtin_ctz(bits));
        }
    }

    static constexpr Bits boardCells(int skipColumn = -1) {
        Bits b{};
        for (int i = 0; i < kCells; ++i) {
            if (i % kBoardSize != skipColumn) b.w[i >> 5] |= 1u << (i & 31);
        }
        return b;
    }
};

inline constexpr Bits kAllCells = Bits::boardCells();
inline constexpr Bits kNotLeftColumn = Bits::boardCells(0);
inline constexpr Bits kNotRightColumn = Bits::boardCells(kBoardSize - 1);

#if defined(__ARM_NEON)

struct Vec {
    uint64x2_t v;

    static Vec zero() { return {vdupq_n_u64(0)}; }
    static Vec load(const Bits& b) { return {vreinterpretq_u64_u32(vld1q_u32(b.w))}; }
    Bits store() const {
        Bits b;
        vst1q_u32(b.w, vreinterpretq_u32_u64(v));
        return b;
    }

    friend Vec operator|(Vec a, Vec b) { return {vorrq_u64(a.v, b.v)}; }
    friend Vec operator&(Vec a, Vec b) { return {vandq_u64(a.v, b.v)}; }
    Vec without(Vec b) const { return {vbicq_u64(v, b.v)}; }
    bool any() const { return vget_lane_u64(vorr_u64(vget_low_u64(v), vget_high_u64(v)), 0) != 0; }
    int count() const {
        const uint64x2_t n = vpaddlq_u32(vpaddlq_u16(vpaddlq_u8(vcntq_u8(vreinterpretq_u8_u64(v)))));
        return static_cast<int>(vgetq_lane_u64(n, 0) + vgetq_lane_u64(n, 1));
    }

    // Orthogonal neighbours of every set cell; may set bits past the last row.
    Vec neighbors(Vec notLeft, Vec notRight) const {
        const uint64x2_t none = vdupq_n_u64(0);
        const uint64x2_t l = vandq_u64(v, notLeft.v);
        const uint64x2_t r = vandq_u64(v, notRight.v);
        const uint64x2_t up = vsraq_n_u64(vshlq_n_u64(v, kBoardSize), vextq_u64(none, v, 1), 64 - kBoardSize);
        const uint64x2_t down = vsliq_n_u64(vshrq_n_u64(v, kBoardSize), vextq_u64(v, none, 1), 64 - kBoardSize);
        const uint64x2_t left = vsliq_n_u64(vshrq_n_u64(l, 1), vextq_u64(l, none, 1), 63);
        const uint64x2_t right = vsraq_n_u64(vshlq_n_u64(r, 1), vextq_u64(none, r, 1), 63);
        return {vorrq_u64(vorrq_u64(up, down), vorrq_u64(left, right))};
    }
};

#else

struct Vec {
    Bits v;

    static Vec zero() { return {}; }
    static Vec load(const Bits& b) { return {b}; }
    Bits store() const { return v; }

    friend Vec operator|(Vec a, Vec b) { return {a.v | b.v}; }
    friend Vec operator&(Vec a, Vec b) { return {a.v & b.v}; }
    Vec without(Vec b) const { return {v.without(b.v)}; }
    bool any() const { return v.any(); }
    int count() const {
        return __builtin_popcount(v.w[0]) + __builtin_popcount(v.w[1]) + __builtin_popcount(v.w[2]) +
               __builtin_popcount(v.w[3]);
    }

    Vec neighbors(Vec notLeft, Vec notRight) const {
        constexpr int n = kBoardSize;
        const uint32_t* a = v.w;
        const Bits l = v & notLeft.v;
        const Bits r = v & notRight.v;
        Bits out;
        for (int i = 0; i < 4; ++i) {
            const uint32_t below = i > 0 ? a[i - 1] >> (32 - n) : 0;
            const uint32_t above = i < 3 ? a[i + 1] << (32 - n) : 0;
            const uint32_t left = (l.w[i] >> 1) | (i < 3 ? l.w[i + 1] << 31 : 0);
            const uint32_t right = (r.w[i] << 1) | (i > 0 ? r.w[i - 1] >> 31 : 0);
            out.w[i] = (a[i] << n) | below | (a[i] >> n) | above | left | right;
        }
        return {out};
    }
};

#endif

}  // namespace snake::ai
