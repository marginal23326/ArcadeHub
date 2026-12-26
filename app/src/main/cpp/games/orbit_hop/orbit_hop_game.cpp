#include "games/orbit_hop/orbit_hop_game.h"

#include <algorithm>

namespace {
constexpr float kAssistRadius = 250.0f;  // gravity bends the flight inside this
constexpr float kStarRadius = 46.0f;
constexpr float kMinX = 520.0f;
constexpr float kMaxX = 1400.0f;
}  // namespace

void OrbitHopGame::reset(Rng& rng) {
    current_ = 0;
    score_ = combo_ = 0;
    time_ = 0.0f;
    flying_ = dead_ = hasStar_ = perfectLaunch_ = false;
    velocity_ = {};
    planets_[0] = {960.0f, 0.0f, 0.0f, 0.0f};
    spin_ = rng.chance(0.5f) ? 1.0f : -1.0f;
    angle_ = kPi * 0.5f;
    ship_ = planet(0) + fromAngle(angle_) * kOrbit;
    fuseTime_ = fuse_ = 6.0f;
    camera_ = -720.0f;
    spawnNext(rng);
}

Vec2 OrbitHopGame::planet(int index) const {
    const Planet& p = at(index);
    return {p.x(time_), p.y};
}

void OrbitHopGame::spawnNext(Rng& rng) {
    const Planet previous = at(current_);
    Planet next{};
    next.y = previous.y - rng.range(290.0f, 320.0f + std::min(current_ * 4.0f, 90.0f));

    float dx = rng.range(-360.0f, 360.0f);
    if (previous.baseX + dx < kMinX || previous.baseX + dx > kMaxX) dx = -dx;
    next.baseX = clampf(previous.baseX + dx, kMinX, kMaxX);

    if (current_ >= 10 && rng.chance(0.4f)) {
        next.amplitude = rng.range(50.0f, 90.0f + std::min(current_, 40) * 1.5f);
        next.phase = rng.range(0.0f, kTau);
        next.baseX = clampf(next.baseX, kMinX + next.amplitude, kMaxX - next.amplitude);
    }
    planets_[(current_ + 1) % kPlanets] = next;

    // Sometimes a star sits just off the straight line, rewarding a wider shot.
    hasStar_ = current_ >= 1 && rng.chance(0.45f);
    if (hasStar_) {
        const Vec2 a{previous.baseX, previous.y};
        const Vec2 b{next.baseX, next.y};
        const Vec2 along = normalize(b - a);
        const Vec2 across{-along.y, along.x};
        star_ = lerp(a, b, 0.5f) + across * (rng.chance(0.5f) ? 62.0f : -62.0f);
    }
}

Vec2 OrbitHopGame::heading() const {
    const Vec2 radial = fromAngle(angle_);
    return Vec2{-radial.y, radial.x} * spin_;
}

float OrbitHopGame::aimError() const {
    const Vec2 to = planet(current_ + 1) - ship_;
    const Vec2 h = heading();
    return std::fabs(std::atan2(cross(h, to), dot(h, to)));
}

bool OrbitHopGame::launch() {
    if (flying_ || dead_) return false;
    perfectLaunch_ = aimError() <= kPerfectAngle;
    velocity_ = heading() * kFlightSpeed;
    flying_ = true;
    flightTime_ = 0.0f;
    return true;
}

void OrbitHopGame::capture(Rng& rng, OrbitEvents& events) {
    ++current_;
    const Vec2 relative = ship_ - planet(current_);
    angle_ = std::atan2(relative.y, relative.x);
    spin_ = cross(relative, velocity_) >= 0.0f ? 1.0f : -1.0f;  // keep the momentum
    ship_ = planet(current_) + fromAngle(angle_) * kOrbit;
    flying_ = false;

    if (perfectLaunch_) {
        combo_ = std::min(combo_ + 1, 4);
        score_ += 1 + combo_;
    } else {
        combo_ = 0;
        score_ += 1;
    }
    events.captured = true;
    events.perfect = perfectLaunch_;
    events.at = planet(current_);

    fuseTime_ = fuse_ = std::max(3.0f, 5.5f - current_ * 0.07f);
    spawnNext(rng);
}

OrbitEvents OrbitHopGame::update(float dt, Rng& rng) {
    OrbitEvents events;
    if (dead_) return events;
    time_ += dt;

    if (!flying_) {
        const float spinSpeed = std::min(3.3f + current_ * 0.035f, 4.9f);
        angle_ = wrapAngle(angle_ + spin_ * spinSpeed * dt);
        ship_ = planet(current_) + fromAngle(angle_) * kOrbit;
        fuse_ -= dt;
        if (fuse_ <= 0.0f) dead_ = events.died = true;
    } else {
        flightTime_ += dt;
        const Vec2 to = planet(current_ + 1) - ship_;
        const float distance = length(to);
        if (distance < kAssistRadius && dot(velocity_, to) > 0.0f) {
            const float turnRate = lerp(1.0f, 7.0f, 1.0f - distance / kAssistRadius);
            const float error = std::atan2(cross(velocity_, to), dot(velocity_, to));
            const float turn = clampf(error, -turnRate * dt, turnRate * dt);
            const float c = std::cos(turn), s = std::sin(turn);
            velocity_ = {velocity_.x * c - velocity_.y * s, velocity_.x * s + velocity_.y * c};
        }
        ship_ = ship_ + velocity_ * dt;

        if (hasStar_ && length(ship_ - star_) < kStarRadius) {
            hasStar_ = false;
            score_ += 3;
            events.star = true;
            events.at = star_;
        }
        if (length(planet(current_ + 1) - ship_) <= kOrbit) {
            capture(rng, events);
        } else if (flightTime_ > 1.2f || ship_.x < -40.0f || ship_.x > 1960.0f ||
                   ship_.y > camera_ + 1120.0f) {
            dead_ = events.died = true;
        }
    }
    if (events.died) events.at = ship_;

    float target = at(current_).y - 720.0f;
    if (flying_) target = std::min(target, ship_.y - 600.0f);
    camera_ = approach(camera_, target, 6.0f, dt);
    return events;
}
