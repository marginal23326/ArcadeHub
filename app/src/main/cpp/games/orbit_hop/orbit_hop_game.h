#pragma once

#include "core/math.h"
#include "core/rng.h"

// Rules of Orbit Hop. The ship circles a planet; launching sends it along the
// tangent, and it is captured on entering the next planet's orbit. y grows
// downwards, so the climb goes towards negative y.
struct Planet {
    float baseX, y;
    float amplitude, phase;  // sideways drift; amplitude 0 for fixed planets

    float x(float time) const { return baseX + std::sin(time * 1.3f + phase) * amplitude; }
};

struct OrbitEvents {
    bool captured = false;
    bool perfect = false;  // that capture came from a well aimed launch
    bool star = false;
    bool died = false;
    Vec2 at{};
};

class OrbitHopGame {
public:
    static constexpr float kOrbit = 92.0f;  // orbit and capture radius
    static constexpr float kFlightSpeed = 1200.0f;
    static constexpr float kPerfectAngle = 7.0f * kPi / 180.0f;
    static constexpr int kPlanets = 5;  // a small ring buffer

    void reset(Rng& rng);
    bool launch();  // false while already flying
    OrbitEvents update(float dt, Rng& rng);

    bool flying() const { return flying_; }
    Vec2 ship() const { return ship_; }
    Vec2 heading() const;    // direction of a launch now
    float aimError() const;  // radians between heading and the next planet
    float fuse() const { return flying_ ? 1.0f : saturate(fuse_ / fuseTime_); }

    Vec2 planet(int index) const;  // position of planet number `index`
    int current() const { return current_; }
    int oldest() const { return current_ > 2 ? current_ - 2 : 0; }

    bool hasStar() const { return hasStar_; }
    Vec2 star() const { return star_; }

    float cameraY() const { return camera_; }
    int score() const { return score_; }
    int combo() const { return combo_; }

private:
    const Planet& at(int index) const { return planets_[index % kPlanets]; }
    void spawnNext(Rng& rng);
    void capture(Rng& rng, OrbitEvents& events);

    Planet planets_[kPlanets]{};
    int current_ = 0;
    Vec2 ship_{};
    Vec2 velocity_{};
    float angle_ = 0.0f;
    float spin_ = 1.0f;
    float time_ = 0.0f;
    float fuse_ = 0.0f;
    float fuseTime_ = 1.0f;
    float flightTime_ = 0.0f;
    float camera_ = 0.0f;
    bool flying_ = false;
    bool perfectLaunch_ = false;
    bool dead_ = false;
    bool hasStar_ = false;
    Vec2 star_{};
    int score_ = 0;
    int combo_ = 0;
};
