#include "games/echo_runner/echo_runner_game.h"

#include <algorithm>

namespace {
constexpr float kJumpVelocity = 1180.0f;
constexpr float kGravity = 4200.0f;
constexpr float kForgiveness = 9.0f;  // hitbox inset on each side
constexpr float kBaseSpeed = 640.0f;
constexpr float kMaxSpeed = 1320.0f;

bool overlaps(float ax, float ay, float aw, float ah, const EchoObstacle& o) {
    return ax < o.x + o.width && ax + aw > o.x && ay < o.y + o.height && ay + ah > o.y;
}
}  // namespace

void EchoRunnerGame::reset() {
    for (EchoObstacle& o : obstacles_) o.active = false;
    echo_ = airborne_ = false;
    lift_ = velocity_ = jumpBuffer_ = time_ = distance_ = 0.0f;
    speed_ = kBaseSpeed;
    untilSpawn_ = 0.0f;
    next_ = Next::Wall;
    spawned_ = 0;
    score_ = 0;
    combo_ = 1;
}

void EchoRunnerGame::jump() {
    if (airborne_) {
        jumpBuffer_ = 0.12f;  // remembered until landing
        return;
    }
    airborne_ = true;
    velocity_ = kJumpVelocity;
}

EchoObstacle* EchoRunnerGame::freeSlot() {
    for (EchoObstacle& o : obstacles_) {
        if (!o.active) return &o;
    }
    return nullptr;
}

void EchoRunnerGame::spawn(Rng& rng) {
    const float difficulty = saturate(time_ / 90.0f);
    const float gap = speed_ * lerp(1.12f, 0.70f, difficulty);

    if (EchoObstacle* o = freeSlot()) {
        if (next_ == Next::Wall) {
            *o = {EchoObstacle::Kind::Wall, rng.chance(0.5f), kSpawnX, kGround - kWallHeight,
                  52.0f, kWallHeight, true, false};
        } else {
            *o = {EchoObstacle::Kind::Barrier, false, kSpawnX, kGround - kBarrierHeight,
                  60.0f, kBarrierHeight, true, false};
        }
    }
    ++spawned_;
    next_ = spawned_ >= 5 && rng.chance(0.28f) ? Next::Barrier : Next::Wall;

    // A shard halfway to the next obstacle. A high one needs a jump, so it is
    // only placed when the next obstacle is a wall, not a barrier to jump.
    if (spawned_ >= 2 && rng.chance(0.55f)) {
        if (EchoObstacle* o = freeSlot()) {
            const bool high = next_ == Next::Wall && rng.chance(0.3f);
            *o = {EchoObstacle::Kind::Shard, rng.chance(0.5f), kSpawnX + gap * 0.5f,
                  kGround - (high ? 210.0f : 62.0f), 44.0f, 52.0f, true, false};
        }
    }
    untilSpawn_ += gap;
}

EchoEvents EchoRunnerGame::update(float dt, Rng& rng, bool invincible) {
    EchoEvents events;
    time_ += dt;
    speed_ = std::min(kBaseSpeed + time_ * 8.0f, kMaxSpeed);
    const float step = speed_ * dt;
    distance_ += step;

    if (airborne_) {
        jumpBuffer_ = std::max(0.0f, jumpBuffer_ - dt);
        velocity_ -= kGravity * dt;
        lift_ += velocity_ * dt;
        if (lift_ <= 0.0f) {
            lift_ = 0.0f;
            airborne_ = false;
            if (jumpBuffer_ > 0.0f) {
                jumpBuffer_ = 0.0f;
                jump();
                events.jumped = true;
            }
        }
    }

    untilSpawn_ -= step;
    if (untilSpawn_ <= 0.0f) spawn(rng);

    const float rx = kRunnerX + kForgiveness;
    const float ry = kGround - lift_ - kRunnerSize + kForgiveness;
    const float rs = kRunnerSize - 2.0f * kForgiveness;

    for (EchoObstacle& o : obstacles_) {
        if (!o.active) continue;
        o.x -= step;

        if (o.kind == EchoObstacle::Kind::Shard) {
            if (!o.done && o.echo == echo_ &&
                overlaps(kRunnerX, ry - kForgiveness, kRunnerSize, kRunnerSize, o)) {
                o.done = true;
                o.active = false;
                score_ += 5 * combo_;
                combo_ = std::min(combo_ + 1, kMaxCombo);
                events.collected = true;
                events.at = {o.x + o.width * 0.5f, o.y + o.height * 0.5f};
                continue;
            }
            if (!o.done && o.x + o.width < kRunnerX) {
                o.done = true;
                combo_ = 1;  // missed one
            }
        } else {
            const bool solid = o.kind == EchoObstacle::Kind::Barrier || o.echo == echo_;
            if (solid && !invincible && overlaps(rx, ry, rs, rs, o)) {
                events.crashed = true;
                events.at = {kRunnerX + kRunnerSize * 0.5f, ry + rs * 0.5f};
            }
            if (!o.done && !events.crashed && o.x + o.width < kRunnerX) {
                o.done = true;
                score_ += 10;
            }
        }
        if (o.x + o.width < -700.0f) o.active = false;
    }
    return events;
}
