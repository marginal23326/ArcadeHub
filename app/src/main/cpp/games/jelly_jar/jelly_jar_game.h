#pragma once

#include <algorithm>
#include <cstdint>

#include "core/math.h"
#include "core/rng.h"

// Rules of Jelly Jar. Jellies are dropped into a jar; two of the same size that
// touch fuse into the next size up. The run ends when a jelly stays above the
// jar's danger line for too long.
//
// Two rules keep mindless tapping from paying off:
//  - A chain only counts merges set off by the latest drop, so multipliers have
//    to be built, not kept alive by dropping again.
//  - Only one jelly can be dropped per second, and mashing the button while the
//    dropper reloads jams it.
//
// Coordinates are local to the jar: x from 0 to kWidth, y downwards, with the
// danger line at y = 0 and the floor at y = kHeight.
struct Jelly {
    Vec2 position;
    Vec2 velocity;
    Vec2 previous;           // position at the start of the current substep
    float radius = 0.0f;     // grows towards tierRadius() right after a merge
    float age = 0.0f;        // seconds since it was dropped or created
    float overTime = 0.0f;   // seconds spent above the danger line
    float wobble = 0.0f;     // squash amplitude, decays on its own
    float wobbleTime = 0.0f;
    int tier = 0;
    bool touching = false;   // rested on something during the last step
    bool alive = false;
};

struct JellyMerge {
    Vec2 at;
    int tier = 0;     // size that was created; kTiers when two of the largest popped
    int points = 0;
    int chain = 0;    // 1 for a lone merge, higher for follow-ups from the same drop
};

struct JellyEvents {
    static constexpr int kMaxMerges = 12;
    JellyMerge merges[kMaxMerges];
    int mergeCount = 0;
    float thud = 0.0f;  // strongest landing this step, 0 to 1
    bool full = false;  // the run is over
};

class JellyJarGame {
public:
    static constexpr float kWidth = 660.0f;
    static constexpr float kHeight = 760.0f;
    static constexpr float kCorner = 70.0f;    // rounding of the jar's bottom corners
    static constexpr float kDropY = -86.0f;    // where a jelly is let go
    static constexpr int kTiers = 11;
    static constexpr int kDropTiers = 5;       // only the smallest sizes are dealt
    static constexpr int kCapacity = 128;
    static constexpr float kDropDelay = 1.0f;  // one drop per second
    static constexpr float kOverLimit = 3.0f;  // seconds above the line that end a run
    static constexpr float kChainWindow = 1.1f;
    static constexpr int kMaxMultiplier = 9;
    static constexpr int kShakeCost = 100;     // merge energy needed for one shake
    static constexpr int kRushLimit = 4;       // early presses that jam the dropper
    static constexpr float kJamTime = 1.5f;    // quiet needed to clear a jam
    static constexpr int kPopBonus = 1000;

    static float tierRadius(int tier);
    static int tierPoints(int tier);
    // 1, 3, 5, 7, 9 for the first to fifth merge of a chain.
    static int chainMultiplier(int chain) {
        return std::max(1, std::min(2 * chain - 1, kMaxMultiplier));
    }

    void reset(Rng& rng);
    // Drops the current jelly at x. False while the dropper is still reloading.
    bool drop(float x, Rng& rng);
    void swap();   // exchanges the current and the next jelly
    // The button was pressed while the dropper was not ready. True when jammed.
    bool rush();
    bool jammed() const { return jam_ > 0.0f; }
    bool shake(Rng& rng);  // false unless fully charged
    JellyEvents update(float dt);

    // Keeps a jelly of this radius inside the jar.
    static float clampX(float x, float radius);
    // Height at which a jelly dropped at x would first touch something.
    // `partner` gets the index of the jelly it would hit, or -1 for the jar.
    float landingY(float x, float radius, int* partner) const;

    const Jelly* jellies() const { return jellies_; }
    int count() const;
    int current() const { return current_; }
    int next() const { return next_; }
    bool ready() const { return !over_ && cooldown_ <= 0.0f && jam_ <= 0.0f; }
    bool over() const { return over_; }
    int score() const { return score_; }
    int chain() const { return chainTime_ > 0.0f ? chain_ : 0; }
    float chainLeft() const { return saturate(chainTime_ / kChainWindow); }
    int bestChain() const { return bestChain_; }
    int biggest() const { return biggest_; }  // largest size seen this run
    float charge() const { return saturate(static_cast<float>(charge_) / kShakeCost); }
    float danger() const;  // 0 calm .. 1 about to end

private:
    void substep(float h, JellyEvents& events);
    void contain(Jelly& j) const;
    void solvePair(Jelly& a, Jelly& b) const;
    void merge(int a, int b, JellyEvents& events);
    int freeSlot() const;
    int dealTier(Rng& rng) const;

    Jelly jellies_[kCapacity]{};
    int used_ = 0;  // slots that may be alive are below this index
    int current_ = 0;
    int next_ = 0;
    int score_ = 0;
    int chain_ = 0;
    int bestChain_ = 0;
    int biggest_ = 0;
    int charge_ = 0;
    float chainTime_ = 0.0f;
    float cooldown_ = 0.0f;
    float grace_ = 0.0f;  // the danger timers rest for this long after a shake
    float heat_ = 0.0f;   // recent early presses, cooling by one a second
    float jam_ = 0.0f;    // seconds until the dropper clears
    bool over_ = false;
};
