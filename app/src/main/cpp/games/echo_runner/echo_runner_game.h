#pragma once

#include <cstdint>

#include "core/math.h"
#include "core/rng.h"

// Rules of Echo Runner. The runner is in one of two worlds (0 real, 1 echo).
// Coloured things are solid only in their own world; gold things are solid in
// both and are jumped or slid under. Running far enough crosses into new zones
// that bring new obstacles, and charging the resonance meter starts Overdrive,
// when both worlds are yours and everything in the way shatters.
struct EchoObstacle {
    enum class Kind : uint8_t { Wall, Hurdle, Beam, Saw, Glitch, Pit, Bridge, Platform, Shard, Power };
    enum class Power : uint8_t { Shield, Magnet, Twin };
    enum class Hint : uint8_t { None, Shift, Jump, Slide, Bridge, Platform, Glitch };
    static constexpr uint8_t kBoth = 2;  // the world of neutral things

    Kind kind;
    uint8_t world;
    bool active = false;
    bool done = false;    // already scored
    bool grazed = false;  // the runner shifted out of its way at the last moment
    Hint hint = Hint::None;
    Power power = Power::Shield;
    uint8_t finalWorld = 0;  // where a glitch wall settles
    float x, y, width, height;
    float vx = 0.0f;  // extra speed towards the runner
};

struct EchoEvent {
    enum class Type : uint8_t {
        Jumped, Landed, Slid, Shard, Close, Power, ShieldBroke, Smashed, Crashed, Zone,
        Overdrive, OverdriveEnd
    };
    Type type;
    uint8_t world;
    int value;  // points, zone number or power
    Vec2 at;
};

struct EchoEvents {
    static constexpr int kMax = 24;
    EchoEvent list[kMax];
    int count = 0;

    void add(EchoEvent::Type type, Vec2 at = {}, int value = 0, int world = 0) {
        if (count < kMax) list[count++] = {type, static_cast<uint8_t>(world), value, at};
    }
    bool has(EchoEvent::Type type) const {
        for (int i = 0; i < count; ++i) {
            if (list[i].type == type) return true;
        }
        return false;
    }
};

struct EchoStats {
    int shards = 0, closes = 0, jumps = 0, overdrives = 0, smashes = 0, powers = 0, bestMult = 1;
};

class EchoRunnerGame {
public:
    static constexpr float kGround = 760.0f;
    static constexpr float kRunnerX = 420.0f;
    static constexpr float kRunnerSize = 72.0f;
    static constexpr float kSlideHeight = 40.0f;
    static constexpr float kWallHeight = 270.0f;
    static constexpr float kSpawnX = 2100.0f;
    static constexpr int kMaxObstacles = 128;
    static constexpr int kZones = 5;
    static constexpr float kMetre = 40.0f;  // design units per metre run
    static constexpr float kZoneMetres = 620.0f;
    static constexpr int kMaxMult = 5;
    static constexpr float kOverdriveSeconds = 7.0f;
    static constexpr float kMagnetSeconds = 8.0f;
    static constexpr float kTwinSeconds = 10.0f;
    static constexpr float kChainSeconds = 3.5f;

    void reset();
    void setEcho(bool echo);
    void jump();
    void setSlide(bool held);
    // Set invincible to run the title-screen demo.
    EchoEvents update(float dt, Rng& rng, bool invincible = false);

    // Lays down pattern `id` with its first piece at `x`; `flip` swaps the two
    // worlds. Returns the pattern's length in seconds.
    float spawnChunk(int id, bool flip, float x);
    static int chunkCount();
    static int chunkZone(int id);
    // For tests: continue as if `seconds` had passed, with no patterns of its own.
    void debugStart(float seconds);

    bool echo() const { return echo_; }
    float lift() const { return lift_; }  // height of the runner above the ground
    float velocity() const { return velocity_; }
    bool airborne() const { return airborne_; }
    bool sliding() const { return sliding_; }
    float speed() const { return speed_ * (overdrive_ > 0.0f ? 1.18f : 1.0f); }
    float distance() const { return distance_; }
    int metres() const { return static_cast<int>(distance_ / kMetre); }
    int zoneNumber() const { return zone_; }  // counts up without end
    int zone() const { return zone_ % kZones; }
    int score() const { return bonus_ + metres(); }
    int multiplier() const { return mult_; }
    float chain() const { return chainTime_ / kChainSeconds; }
    float meter() const { return meter_; }
    float overdrive() const { return overdrive_; }
    float grace() const { return grace_; }
    bool shield() const { return shield_; }
    float magnet() const { return magnet_; }
    float twin() const { return twin_; }
    const EchoStats& stats() const { return stats_; }
    const EchoObstacle* obstacles() const { return obstacles_; }
    // True while `o` can hurt, or for shards can be picked up.
    bool solid(const EchoObstacle& o) const {
        return o.world == EchoObstacle::kBoth || o.world == (echo_ ? 1 : 0) || overdrive_ > 0.0f;
    }

private:
    EchoObstacle* add(EchoObstacle::Kind kind, int world, float x, float y, float w, float h);
    void spawnAhead(Rng& rng);
    float supportHeight(float previousLift) const;
    void move(float dt, EchoEvents& events);
    void collide(float dt, bool invincible, EchoEvents& events);
    void smash(EchoObstacle& o, EchoEvents& events);
    bool hurt(EchoEvents& events, Vec2 at);  // true if the run is over
    void collectShard(EchoObstacle& o, EchoEvents& events);
    void addChain();

    EchoObstacle obstacles_[kMaxObstacles]{};
    EchoStats stats_;
    bool echo_ = false;
    bool airborne_ = false;
    bool sliding_ = false;
    bool slideHeld_ = false;
    bool autoSpawn_ = true;
    bool shield_ = false;
    float lift_ = 0.0f;
    float velocity_ = 0.0f;
    float jumpBuffer_ = 0.0f;
    float coyote_ = 0.0f;
    float slideTime_ = 0.0f;
    float time_ = 0.0f;
    float speed_ = 0.0f;
    float distance_ = 0.0f;
    float nextSpawn_ = 0.0f;  // distance at which the next pattern is laid
    float powerTimer_ = 0.0f;
    float chainTime_ = 0.0f;
    float meter_ = 0.0f;
    float overdrive_ = 0.0f;
    float grace_ = 0.0f;
    float magnet_ = 0.0f;
    float twin_ = 0.0f;
    int zone_ = 0;
    int spawnZone_ = 0;
    int introStep_ = 0;
    int lastChunk_ = -1;
    int chain_ = 0;
    int mult_ = 1;
    int bonus_ = 0;
    uint8_t hinted_ = 0;  // mechanics already explained this run
};
