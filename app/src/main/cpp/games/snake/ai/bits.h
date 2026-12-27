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

// One set per cell, plus an empty one at kNoCell, so a flood can add "maybe a
// cell" without branching or going through the stack.
constexpr int kNoCell = kCells;
struct CellSets {
    Bits of[kCells + 1];

    constexpr CellSets() : of{} {
        for (int i = 0; i < kCells; ++i) of[i].w[i >> 5] = 1u << (i & 31);
    }
};
alignas(16) inline constexpr CellSets kCellSets{};

// Whether each of two sets has any cell.
struct Hits {
    bool first, second;
};

inline constexpr Bits kAllCells = Bits::boardCells();
inline constexpr Bits kNotLeftColumn = Bits::boardCells(0);
inline constexpr Bits kNotRightColumn = Bits::boardCells(kBoardSize - 1);

#if defined(__ARM_NEON)

struct Vec {
    uint64x2_t v;

    static Vec zero() { return {vdupq_n_u64(0)}; }
    static Vec load(const Bits& b) { return {vreinterpretq_u64_u32(vld1q_u32(b.w))}; }
    static Vec cell(int i) { return load(kCellSets.of[i]); }

    friend Vec operator|(Vec a, Vec b) { return {vorrq_u64(a.v, b.v)}; }
    friend Vec operator&(Vec a, Vec b) { return {vandq_u64(a.v, b.v)}; }
    Vec without(Vec b) const { return {vbicq_u64(v, b.v)}; }
    bool any() const { return vget_lane_u64(vorr_u64(vget_low_u64(v), vget_high_u64(v)), 0) != 0; }
    int count() const {
        const uint64x1_t n = total();
        return static_cast<int>(vget_lane_u64(n, 0));
    }
    // The pair forms cross from the vector unit once, which is slow on in-order cores.
    static Hits any(Vec a, Vec b) {
        // Saturating narrows keep "non-zero" per lane and hide the OR from the compiler,
        // which otherwise moves it to core registers and back.
        const uint32x2_t m = vpmax_u32(vqmovn_u64(a.v), vqmovn_u64(b.v));
        const uint64_t bits = vget_lane_u64(vreinterpret_u64_u32(m), 0);
        return {static_cast<uint32_t>(bits) != 0, (bits >> 32) != 0};
    }
    static void count(Vec a, Vec b, int& first, int& second) {
        const uint32x2_t n = vpadd_u32(vreinterpret_u32_u64(a.total()), vreinterpret_u32_u64(b.total()));
        const uint64_t both = vget_lane_u64(vreinterpret_u64_u32(n), 0);
        // Each half holds a count in its low word; the high words are zero.
        first = static_cast<int>(static_cast<uint32_t>(both));
        second = static_cast<int>(both >> 32);
    }

    // Orthogonal neighbours of every set cell; may set bits past the last row.
    // Shifts within the two 64-bit lanes, then patches what crosses between them;
    // written this way because a 128-bit lane shuffle costs more.
    Vec neighbors(Vec notLeft, Vec notRight) const {
        const uint64x2_t left = vshrq_n_u64(vandq_u64(v, notLeft.v), 1);
        const uint64x2_t right = vshlq_n_u64(vandq_u64(v, notRight.v), 1);
        const uint64x2_t vertical = vorrq_u64(vshlq_n_u64(v, kBoardSize), vshrq_n_u64(v, kBoardSize));
        const uint64x2_t within = vorrq_u64(vertical, vorrq_u64(left, right));

        const uint64x1_t low = vget_low_u64(v), high = vget_high_u64(v);
        // Cell 63 (bit 63 of the low lane) is in neither edge column.
        const uint64x1_t up = vorr_u64(vshr_n_u64(low, 64 - kBoardSize), vshr_n_u64(low, 63));
        const uint64x1_t down = vorr_u64(vshl_n_u64(high, 64 - kBoardSize), vshl_n_u64(high, 63));
        return {vorrq_u64(within, vcombine_u64(down, up))};
    }

private:
    // Number of set bits, as one 64-bit lane.
    uint64x1_t total() const {
        const uint64x2_t n = vpaddlq_u32(vpaddlq_u16(vpaddlq_u8(vcntq_u8(vreinterpretq_u8_u64(v)))));
        return vadd_u64(vget_low_u64(n), vget_high_u64(n));
    }
};

#else

struct Vec {
    Bits v;

    static Vec zero() { return {}; }
    static Vec load(const Bits& b) { return {b}; }
    static Vec cell(int i) { return {kCellSets.of[i]}; }

    friend Vec operator|(Vec a, Vec b) { return {a.v | b.v}; }
    friend Vec operator&(Vec a, Vec b) { return {a.v & b.v}; }
    Vec without(Vec b) const { return {v.without(b.v)}; }
    bool any() const { return v.any(); }
    int count() const {
        return __builtin_popcount(v.w[0]) + __builtin_popcount(v.w[1]) + __builtin_popcount(v.w[2]) +
               __builtin_popcount(v.w[3]);
    }
    static Hits any(Vec a, Vec b) { return {a.any(), b.any()}; }
    static void count(Vec a, Vec b, int& first, int& second) {
        first = a.count();
        second = b.count();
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
