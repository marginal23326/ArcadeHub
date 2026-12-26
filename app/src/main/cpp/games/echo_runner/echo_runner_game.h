#pragma once

#include "core/math.h"
#include "core/rng.h"

// Rules of Echo Runner. The runner is in one of two worlds (real or echo).
// Walls and shards of the runner's own world are solid to it: walls kill,
// shards can be picked up. Low barriers exist in both and must be jumped.
struct EchoObstacle {
    enum class Kind { Wall, Barrier, Shard };

    Kind kind;
    bool echo;
    float x, y, width, height;
    bool active = false;
    bool done = false;  // already scored or collected
};

struct EchoEvents {
    bool crashed = false;
    bool collected = false;
    bool jumped = false;
    Vec2 at{};
};

class EchoRunnerGame {
public:
    static constexpr float kGround = 760.0f;
    static constexpr float kRunnerX = 420.0f;
    static constexpr float kRunnerSize = 72.0f;
    static constexpr float kWallHeight = 270.0f;
    static constexpr float kBarrierHeight = 62.0f;
    static constexpr float kSpawnX = 2100.0f;
    static constexpr int kMaxObstacles = 24;
    static constexpr int kMaxCombo = 5;

    void reset();
    void setEcho(bool echo) { echo_ = echo; }
    void jump();
    // Set invincible to run the title-screen demo.
    EchoEvents update(float dt, Rng& rng, bool invincible = false);

    bool echo() const { return echo_; }
    float lift() const { return lift_; }  // height of the runner above the ground
    bool airborne() const { return airborne_; }
    float speed() const { return speed_; }
    float distance() const { return distance_; }
    int score() const { return score_; }
    int combo() const { return combo_; }
    const EchoObstacle* obstacles() const { return obstacles_; }

private:
    enum class Next { Wall, Barrier };

    void spawn(Rng& rng);
    EchoObstacle* freeSlot();

    EchoObstacle obstacles_[kMaxObstacles]{};
    bool echo_ = false;
    bool airborne_ = false;
    float lift_ = 0.0f;
    float velocity_ = 0.0f;
    float jumpBuffer_ = 0.0f;
    float time_ = 0.0f;
    float speed_ = 0.0f;
    float distance_ = 0.0f;
    float untilSpawn_ = 0.0f;
    Next next_ = Next::Wall;
    int spawned_ = 0;
    int score_ = 0;
    int combo_ = 1;
};
