#include "games/block_stack/block_stack_game.h"

#include <algorithm>
#include <cmath>

namespace {
constexpr float kDegrees = kPi / 180.0f;
}

void BlockStackGame::reset(StackMode mode, Rng& rng) {
    mode_ = mode;
    height_ = 0;
    streak_ = 0;
    blocks_.assign(1, {0.0f, 0.0f, kSize, kSize});
    arcs_.assign(1, {-kPi * 0.5f, kSweep});
    spawn(rng);
}

void BlockStackGame::spawn(Rng& rng) {
    if (mode_ == StackMode::Classic) {
        block_ = blocks_.back();
        (movingAlongX() ? block_.x : block_.z) = -kRange;
        direction_ = 1.0f;
    } else {
        arc_ = arcs_.back();
        arc_.center = wrapAngle(arc_.center + kPi);
        direction_ = rng.chance(0.5f) ? 1.0f : -1.0f;
    }
}

void BlockStackGame::update(float dt) {
    if (mode_ == StackMode::Classic) {
        const float speed = std::min(430.0f + height_ * 12.0f, 860.0f);
        float& position = movingAlongX() ? block_.x : block_.z;
        position += direction_ * speed * dt;
        if (position > kRange) {
            position = kRange;
            direction_ = -1.0f;
        } else if (position < -kRange) {
            position = -kRange;
            direction_ = 1.0f;
        }
    } else {
        const float speed = std::min(2.0f + height_ * 0.055f, 4.4f);
        arc_.center = wrapAngle(arc_.center + direction_ * speed * dt);
    }
}

DropOutcome BlockStackGame::drop(Rng& rng) {
    const DropOutcome outcome = mode_ == StackMode::Classic ? dropBlock() : dropArc();
    if (outcome.result != DropResult::Missed) {
        ++height_;
        spawn(rng);
    }
    return outcome;
}

DropOutcome BlockStackGame::dropBlock() {
    DropOutcome out;
    const StackBlock below = blocks_.back();
    const bool alongX = movingAlongX();
    const float offset = alongX ? block_.x - below.x : block_.z - below.z;
    const float size = alongX ? below.width : below.depth;
    const float miss = std::fabs(offset);
    StackBlock placed = below;

    if (miss <= std::max(11.0f, size * 0.045f)) {
        out.result = DropResult::Perfect;
        if (++streak_ >= kGrowStreak && (placed.width < kSize || placed.depth < kSize)) {
            out.result = DropResult::Grown;
            placed.width = std::min(kSize, placed.width + 24.0f);
            placed.depth = std::min(kSize, placed.depth + 24.0f);
        }
    } else if (miss >= size - 4.0f) {
        streak_ = 0;
        out.result = DropResult::Missed;
        out.hasOffcut = true;
        out.side = offset < 0 ? -1 : 1;
        out.block = block_;
        return out;
    } else {
        streak_ = 0;
        out.result = DropResult::Trimmed;
        out.hasOffcut = true;
        out.side = offset < 0 ? -1 : 1;
        (alongX ? placed.width : placed.depth) = size - miss;
        (alongX ? placed.x : placed.z) += offset * 0.5f;
        out.block = below;
        (alongX ? out.block.width : out.block.depth) = miss;
        (alongX ? out.block.x : out.block.z) += out.side * (size + miss) * 0.5f;
    }
    blocks_.push_back(placed);
    return out;
}

DropOutcome BlockStackGame::dropArc() {
    DropOutcome out;
    const StackArc below = arcs_.back();
    const float offset = wrapAngle(arc_.center - below.center);
    const float miss = std::fabs(offset);
    StackArc placed = below;

    if (miss <= 4.5f * kDegrees) {
        out.result = DropResult::Perfect;
        if (++streak_ >= kGrowStreak && placed.sweep < kSweep) {
            out.result = DropResult::Grown;
            placed.sweep = std::min(kSweep, placed.sweep + 9.0f * kDegrees);
        }
    } else if (miss >= below.sweep - 3.0f * kDegrees) {
        streak_ = 0;
        out.result = DropResult::Missed;
        out.hasOffcut = true;
        out.arc = arc_;
        return out;
    } else {
        streak_ = 0;
        out.result = DropResult::Trimmed;
        out.hasOffcut = true;
        out.side = offset < 0 ? -1 : 1;
        placed.sweep = below.sweep - miss;
        placed.center = wrapAngle(below.center + offset * 0.5f);
        out.arc = {wrapAngle(below.center + out.side * (below.sweep + miss) * 0.5f), miss};
    }
    arcs_.push_back(placed);
    return out;
}
