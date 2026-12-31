#pragma once

#include <cstdint>

#include "core/math.h"
#include "core/rng.h"

// Rules of Orbit Hop. The ship circles a planet; launching sends it along the
// tangent, and it is captured on entering another planet's orbit. Side rails
// bounce it, black holes bend it, rocks knock it about, and the thrusters can
// nudge it while fuel lasts. A supernova rises from below. y grows downwards,
// so the climb goes towards negative y.
struct OrbitPlanet {
    enum class Type : uint8_t { Terra, Giant, Dwarf, Crumble, Reverser, Sling, Wormhole };

    bool active = false;
    Type type = Type::Terra;
    bool moon = false;  // a moon circles it and gets in the way
    float baseX = 0.0f, y = 0.0f;
    float orbit = 92.0f;
    float amplitude = 0.0f, phase = 0.0f;  // sideways drift
    uint32_t seed = 0;                     // for its looks

    float x(float time) const { return baseX + std::sin(time * 1.2f + phase) * amplitude; }
    float moonRadius() const { return orbit + 52.0f; }
    Vec2 moonAt(float time) const {
        return Vec2{x(time), y} + fromAngle(time * 1.7f + phase) * moonRadius();
    }
};

struct OrbitHazard {
    enum class Kind : uint8_t { None, Asteroid, BlackHole, Comet };

    Kind kind = Kind::None;
    float x = 0.0f, y = 0.0f;
    float amplitude = 0.0f, phase = 0.0f;
    float radius = 30.0f;

    Vec2 at(float time) const {
        if (kind == Kind::Asteroid) return {x + std::sin(time * 0.9f + phase) * amplitude, y};
        if (kind == Kind::Comet) {
            // Crosses the sky every few seconds, mostly out of sight.
            const float u = std::fmod(time / 4.2f + phase, 1.0f);
            return {-500.0f + u * 3200.0f, y + (u - 0.45f) * 160.0f};
        }
        return {x, y};
    }
};

struct OrbitMote {
    Vec2 at{};
    bool active = false;
};

struct OrbitEvent {
    enum class Type : uint8_t {
        Launched, Captured, Bounced, Dust, Crumbled, Reversed, Warp, Hyper, Zone, Died
    };
    enum class Cause : uint8_t { None, Rail, Rock, Supernova, Lost, Swallowed };

    Type type;
    Cause cause = Cause::None;
    bool perfect = false, bank = false;
    int points = 0;
    int skipped = 0;
    Vec2 at{};
};

struct OrbitEvents {
    static constexpr int kMax = 16;
    OrbitEvent list[kMax];
    int count = 0;

    OrbitEvent& add(OrbitEvent::Type type, Vec2 at) {
        const int i = count < kMax ? count++ : kMax - 1;
        list[i] = {};
        list[i].type = type;
        list[i].at = at;
        return list[i];
    }
    bool has(OrbitEvent::Type type) const {
        for (int i = 0; i < count; ++i) {
            if (list[i].type == type) return true;
        }
        return false;
    }
};

struct OrbitStats {
    int dust = 0, streak = 0, bestStreak = 0, banks = 0, skips = 0, warps = 0, hypers = 0;
};

class OrbitHopGame {
public:
    static constexpr float kRailLeft = 260.0f;
    static constexpr float kRailRight = 1660.0f;
    static constexpr float kFlightSpeed = 1150.0f;
    static constexpr float kShip = 13.0f;  // collision radius
    static constexpr int kLevels = 12;     // ring buffer of levels
    static constexpr int kSlots = 2;       // planets a level can offer
    static constexpr int kHazards = 2;
    static constexpr int kMotes = 7;
    static constexpr int kZones = 5;
    static constexpr int kDots = 40;

    struct Level {
        OrbitPlanet planets[kSlots];
        OrbitHazard hazards[kHazards];
        OrbitMote motes[kMotes];
    };

    // Where a launch would go.
    struct Shot {
        Vec2 dots[kDots];
        int count = 0;
        bool hit = false;
        bool blocked = false;  // a rock or a black hole is in the way
        bool perfect = false;
        bool banked = false;   // bounces off a rail; the dots end there
        int level = -1, slot = 0;
    };

    void reset(Rng& rng);
    void launch(OrbitEvents& events);
    void reverse();                                   // swap the direction of orbit
    void setThrust(float direction) { thrust_ = direction; }  // -1, 0 or 1
    OrbitEvents update(float dt, Rng& rng);
    Shot aim() const;

    static int zoneOf(int level) {
        return level < 10 ? 0 : level < 22 ? 1 : level < 36 ? 2 : level < 52 ? 3 : 4;
    }

    bool flying() const { return flying_; }
    bool riding() const { return ride_ >= 0; }
    bool dead() const { return dead_; }
    Vec2 ship() const { return ship_; }
    Vec2 velocity() const { return flying_ || riding() ? velocity_ : heading() * kFlightSpeed; }
    Vec2 heading() const;
    float spin() const { return spin_; }
    float time() const { return time_; }
    float dwell() const { return dwell_; }  // seconds in this orbit
    float fuel() const { return fuel_; }
    float thrust() const { return flying_ && fuel_ > 0.0f ? thrust_ : 0.0f; }
    float meter() const { return meter_; }  // Hyperdrive charge, 1 when ready
    float supernova() const { return nova_; }
    float cameraY() const { return camera_; }
    int current() const { return current_; }
    int currentSlot() const { return slot_; }
    int height() const { return highest_; }
    int zone() const { return zoneOf(highest_); }
    int score() const { return score_; }
    int combo() const { return stats_.streak; }
    int generated() const { return generated_; }
    int oldest() const { return current_ > 3 ? current_ - 3 : 0; }
    const OrbitStats& stats() const { return stats_; }
    const Level& level(int index) const { return levels_[index % kLevels]; }
    Vec2 planetAt(int index, int slot) const {
        const OrbitPlanet& p = level(index).planets[slot];
        return {p.x(time_), p.y};
    }
    static constexpr float kCrumbleSeconds = 2.4f;
    static constexpr float kReverseSeconds = 1.1f;

private:
    Level& mutableLevel(int index) { return levels_[index % kLevels]; }
    const OrbitPlanet& currentPlanet() const { return level(current_).planets[slot_]; }
    void generate(Rng& rng);
    void ensureReachable(int index);
    bool reachable(int index) const;
    Shot trace(Vec2 from, Vec2 velocity, int sourceLevel, int sourceSlot, float horizon,
               bool preview) const;
    // One step of free flight, shared by the ship and its aim preview.
    bool advance(Vec2& at, Vec2& velocity, float dt, float time, int sourceLevel, int sourceSlot) const;
    void orbitStep(float dt, OrbitEvents& events);
    void flyStep(float dt, OrbitEvents& events);
    void rideStep(float dt, OrbitEvents& events);
    void collectMotes(float radius, OrbitEvents& events);
    void capture(int index, int slot, OrbitEvents& events);
    void settle(int index, int slot);
    void startRide(int levels, OrbitEvent::Type cause, OrbitEvents& events);
    void die(OrbitEvent::Cause cause, OrbitEvents& events);

    Level levels_[kLevels]{};
    OrbitStats stats_;
    int generated_ = 0;  // highest level laid out
    int current_ = 0, slot_ = 0;
    int highest_ = 0;
    int sourceLevel_ = 0, sourceSlot_ = 0;
    int ride_ = -1;  // level a Hyperdrive or wormhole ride ends on
    int score_ = 0;
    Vec2 ship_{};
    Vec2 velocity_{};
    float angle_ = 0.0f;
    float spin_ = 1.0f;
    float time_ = 0.0f;
    float dwell_ = 0.0f;
    float reverseTimer_ = 0.0f;
    float flightTime_ = 0.0f;
    float fuel_ = 1.0f;
    float thrust_ = 0.0f;
    float meter_ = 0.0f;
    float nova_ = 0.0f;
    float camera_ = 0.0f;
    float speedBoost_ = 1.0f;
    bool flying_ = false;
    bool leftSource_ = false;
    bool perfectLaunch_ = false;
    bool banked_ = false;
    bool started_ = false;  // the supernova waits for the first launch
    bool dead_ = false;
};
