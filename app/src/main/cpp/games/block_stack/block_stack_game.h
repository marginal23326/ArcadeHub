#pragma once

#include <vector>

#include "core/math.h"
#include "core/rng.h"

// Rules of Block Stack, independent of drawing. Two modes share them:
//  Classic - a block slides over the tower, alternating between the x and z axes.
//  Orbit   - an arc sweeps around a growing set of rings.
// Whatever overhangs is cut off. Three or more perfect drops in a row grow the
// piece back.
enum class StackMode { Classic, Orbit };

struct StackBlock {
    float x, z, width, depth;
};

struct StackArc {
    float center, sweep;  // radians
};

enum class DropResult { Perfect, Grown, Trimmed, Missed };

struct DropOutcome {
    DropResult result = DropResult::Missed;
    bool hasOffcut = false;
    int side = 1;  // which side of the tower the offcut fell from
    StackBlock block{};
    StackArc arc{};
};

class BlockStackGame {
public:
    static constexpr float kSize = 300.0f;    // footprint of a full block
    static constexpr float kHeight = 44.0f;
    static constexpr float kRange = 430.0f;   // how far the block travels
    static constexpr float kSweep = 100.0f * kPi / 180.0f;
    static constexpr int kGrowStreak = 3;

    void reset(StackMode mode, Rng& rng);
    void update(float dt);
    DropOutcome drop(Rng& rng);

    StackMode mode() const { return mode_; }
    int height() const { return height_; }  // pieces placed
    int streak() const { return streak_; }  // consecutive perfect drops
    bool movingAlongX() const { return height_ % 2 == 0; }

    // Index 0 is the foundation.
    const std::vector<StackBlock>& blocks() const { return blocks_; }
    const std::vector<StackArc>& arcs() const { return arcs_; }
    const StackBlock& movingBlock() const { return block_; }
    const StackArc& movingArc() const { return arc_; }

private:
    void spawn(Rng& rng);
    DropOutcome dropBlock();
    DropOutcome dropArc();

    StackMode mode_ = StackMode::Classic;
    std::vector<StackBlock> blocks_;
    std::vector<StackArc> arcs_;
    StackBlock block_{};
    StackArc arc_{};
    float direction_ = 1.0f;
    int height_ = 0;
    int streak_ = 0;
};
