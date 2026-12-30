#include "games/orbit_hop/orbit_hop_game.h"

#include <algorithm>
#include <cmath>

namespace {

using Type = OrbitPlanet::Type;
using Kind = OrbitHazard::Kind;
using Event = OrbitEvent::Type;
using Cause = OrbitEvent::Cause;

constexpr float kAssist = 110.0f;  // gravity helps this far outside an orbit
constexpr float kThrustPower = 1500.0f;
constexpr float kHoleGravity = 2.2e7f;
constexpr float kRideSpeed = 2300.0f;
constexpr float kMinX = 440.0f;
constexpr float kMaxX = 1480.0f;
constexpr float kNovaGap = 620.0f;  // furthest the supernova falls behind

float orbitRadius(Type type) {
    switch (type) {
        case Type::Giant: return 124.0f;
        case Type::Dwarf: return 70.0f;
        case Type::Wormhole: return 80.0f;
        case Type::Crumble: return 88.0f;
        default: return 94.0f;
    }
}

float spinRate(Type type, int level) {
    const float base = std::min(3.2f + level * 0.025f, 4.4f);
    switch (type) {
        case Type::Giant: return base * 0.72f;
        case Type::Dwarf: return base * 1.35f;
        default: return base;
    }
}

OrbitPlanet makePlanet(Type type, float x, float y, uint32_t seed) {
    OrbitPlanet p;
    p.active = true;
    p.type = type;
    p.baseX = x;
    p.y = y;
    p.orbit = orbitRadius(type);
    p.seed = seed;
    return p;
}

Vec2 reflect(Vec2 v, Vec2 normal) { return v - normal * (2.0f * dot(v, normal)); }

// Turns `v` towards `to` by at most `limit` radians.
Vec2 steer(Vec2 v, Vec2 to, float limit) {
    const float turn = clampf(std::atan2(cross(v, to), dot(v, to)), -limit, limit);
    const float c = std::cos(turn), s = std::sin(turn);
    return {v.x * c - v.y * s, v.x * s + v.y * c};
}

}  // namespace

void OrbitHopGame::reset(Rng& rng) {
    for (Level& l : levels_) l = {};
    stats_ = {};
    generated_ = current_ = slot_ = highest_ = sourceLevel_ = sourceSlot_ = score_ = 0;
    ride_ = -1;
    time_ = dwell_ = reverseTimer_ = flightTime_ = thrust_ = meter_ = 0.0f;
    fuel_ = speedBoost_ = 1.0f;
    velocity_ = {};
    flying_ = leftSource_ = perfectLaunch_ = banked_ = started_ = dead_ = false;

    levels_[0].planets[0] = makePlanet(Type::Terra, 960.0f, 0.0f, rng.next());
    spin_ = rng.chance(0.5f) ? 1.0f : -1.0f;
    angle_ = kPi * 0.5f;
    ship_ = planetAt(0, 0) + fromAngle(angle_) * levels_[0].planets[0].orbit;
    nova_ = kNovaGap;
    camera_ = -720.0f;
    while (generated_ < 5) generate(rng);
}

// Lays out the next level above the highest one.
void OrbitHopGame::generate(Rng& rng) {
    const int n = ++generated_;
    const int zone = zoneOf(n);
    const OrbitPlanet previous = level(n - 1).planets[0];
    Level& out = mutableLevel(n);
    out = {};

    const float rise = rng.range(285.0f, 325.0f + std::min(n, 40) * 1.3f);
    float dx = rng.range(-430.0f, 430.0f);
    if (previous.baseX + dx < kMinX || previous.baseX + dx > kMaxX) dx = -dx;
    const float x = clampf(previous.baseX + dx, kMinX, kMaxX);

    // New kinds of planet are introduced one at a time.
    Type type = Type::Terra;
    const float roll = rng.unit();
    bool intro = true;
    switch (n) {
        case 3: type = Type::Giant; break;
        case 7: type = Type::Sling; break;
        case 11: type = Type::Crumble; break;
        case 15: type = Type::Dwarf; break;
        case 23: type = Type::Reverser; break;
        case 27: type = Type::Wormhole; break;
        default:
            intro = false;
            if (roll < 0.16f && n > 3) {
                type = Type::Giant;
            } else if (roll < 0.25f && n > 7) {
                type = Type::Sling;
            } else if (roll < 0.40f && zone >= 1) {
                type = Type::Crumble;
            } else if (roll < 0.52f && zone >= 1) {
                type = Type::Dwarf;
            } else if (roll < 0.66f && zone >= 2) {
                type = Type::Reverser;
            }
            break;
    }
    OrbitPlanet& main = out.planets[0];
    main = makePlanet(type, x, previous.y - rise, rng.next());

    if (zone >= 2 && !intro && rng.chance(0.28f)) {
        main.amplitude = rng.range(55.0f, 120.0f);
        main.phase = rng.range(0.0f, kTau);
        main.baseX = clampf(main.baseX, kMinX + main.amplitude * 0.5f, kMaxX - main.amplitude * 0.5f);
    } else if (zone >= 2 && (n == 29 || rng.chance(0.2f))) {
        main.moon = true;
        main.phase = rng.range(0.0f, kTau);
    }

    int mote = 0;
    const auto addMote = [&](Vec2 at) {
        if (mote < kMotes) out.motes[mote++] = {at, true};
    };

    // A second, riskier planet off to the other side, with more stardust.
    if (n >= 5 && !intro && rng.chance(0.32f)) {
        const float side = main.baseX < 960.0f ? 1.0f : -1.0f;
        const float ax = clampf(main.baseX + side * rng.range(430.0f, 620.0f), 380.0f, 1540.0f);
        Type risky = rng.chance(0.5f) ? Type::Dwarf : Type::Crumble;
        if (n >= 8 && rng.chance(zone >= 2 ? 0.35f : 0.18f)) risky = Type::Wormhole;
        out.planets[1] = makePlanet(risky, ax, main.y + rng.range(-40.0f, 40.0f), rng.next());
        for (int i = 0; i < 3; ++i) {
            addMote({ax + (i - 1) * 56.0f, out.planets[1].y - out.planets[1].orbit - 34.0f - (i == 1 ? 22.0f : 0.0f)});
        }
    }

    const Vec2 a{previous.baseX, previous.y};
    const Vec2 b{main.baseX, main.y};
    const Vec2 along = normalize(b - a);
    const Vec2 across{-along.y, along.x};
    if (rng.chance(0.65f)) {
        // A trail of stardust, straight or bowed out to tempt a wider shot.
        const float bow = static_cast<float>(rng.below(3) - 1) * 75.0f;
        const int count = 3 + rng.below(2);
        for (int i = 0; i < count; ++i) {
            const float t = 0.32f + 0.38f * i / (count - 1);
            addMote(lerp(a, b, t) + across * (bow * std::sin(t * kPi)));
        }
    }

    const Vec2 middle = lerp(a, b, 0.5f);
    if (zone >= 1 && (n == 12 || rng.chance(zone >= 2 ? 0.3f : 0.45f))) {
        out.hazards[0] = {Kind::Asteroid, clampf(middle.x, 600.0f, 1320.0f), middle.y,
                          rng.range(150.0f, 300.0f), rng.range(0.0f, kTau), 34.0f};
    }
    if (zone >= 3 && (n == 37 || rng.chance(0.4f))) {
        // Beside the straight line, so that it bends shots rather than eats them.
        const float side = middle.x < 960.0f ? 1.0f : -1.0f;
        const Vec2 offset = across * (across.x * side < 0.0f ? -250.0f : 250.0f);
        out.hazards[1] = {Kind::BlackHole, clampf(middle.x + offset.x, 360.0f, 1560.0f),
                          middle.y + offset.y, 0.0f, 0.0f, 34.0f};
    } else if (zone >= 2 && (n == 25 || rng.chance(0.16f))) {
        out.hazards[1] = {Kind::Comet, 0.0f, middle.y, 0.0f, rng.unit(), 24.0f};
    }
    ensureReachable(n);
}

bool OrbitHopGame::reachable(int index) const {
    for (int slot = 0; slot < kSlots; ++slot) {
        const OrbitPlanet& from = level(index - 1).planets[slot];
        if (!from.active) continue;
        const Vec2 centre{from.x(time_), from.y};
        constexpr int kAngles = 40;
        bool found = false;
        for (int i = 0; i < kAngles * 2 && !found; ++i) {
            const float angle = kTau * (i / 2) / kAngles;
            const Vec2 radial = fromAngle(angle);
            const Vec2 tangent = Vec2{-radial.y, radial.x} * (i & 1 ? 1.0f : -1.0f);
            const float speed = kFlightSpeed * (from.type == Type::Sling ? 1.35f : 1.0f);
            const Shot shot = trace(centre + radial * from.orbit, tangent * speed, index - 1, slot, 1.4f, false);
            found = shot.hit && shot.level == index && shot.slot == 0;
        }
        if (!found) return false;
    }
    return true;
}

void OrbitHopGame::ensureReachable(int index) {
    if (reachable(index)) return;
    Level& l = mutableLevel(index);
    for (OrbitHazard& h : l.hazards) h = {};
    l.planets[0].amplitude = 0.0f;
    if (reachable(index)) return;
    // Last resort: bring it close to straight overhead.
    const OrbitPlanet& previous = level(index - 1).planets[0];
    l.planets[0].baseX = clampf(previous.baseX + (previous.baseX < 960.0f ? 130.0f : -130.0f), kMinX, kMaxX);
    l.planets[0].y = previous.y - 290.0f;
    l.planets[1] = {};
}

bool OrbitHopGame::advance(Vec2& at, Vec2& velocity, float dt, float time, int sourceLevel,
                           int sourceSlot) const {
    const int first = std::max(0, sourceLevel - 1);
    const int last = std::min(generated_, sourceLevel + 4);
    Vec2 towards{};
    float best = 1e9f, strength = 0.0f;
    for (int i = first; i <= last; ++i) {
        for (const OrbitHazard& h : level(i).hazards) {
            if (h.kind != Kind::BlackHole) continue;
            const Vec2 to = h.at(time) - at;
            const float d2 = std::max(dot(to, to), 3600.0f);
            if (d2 < 420.0f * 420.0f) velocity = velocity + normalize(to) * (kHoleGravity / d2 * dt);
        }
        // Gravity assist towards the closest planet ahead of the flight.
        for (int slot = 0; slot < kSlots; ++slot) {
            const OrbitPlanet& p = level(i).planets[slot];
            if (!p.active || i < sourceLevel || (i == sourceLevel && slot == sourceSlot)) continue;
            const Vec2 to = Vec2{p.x(time), p.y} - at;
            const float d = length(to);
            if (d < p.orbit + kAssist && d < best && dot(velocity, to) > 0.0f) {
                best = d;
                towards = to;
                strength = 1.0f - (d - p.orbit) / kAssist;
            }
        }
    }
    if (best < 1e9f) velocity = steer(velocity, towards, lerp(0.6f, 3.5f, strength) * dt);
    at = at + velocity * dt;
    if ((at.x < kRailLeft + kShip && velocity.x < 0.0f) || (at.x > kRailRight - kShip && velocity.x > 0.0f)) {
        velocity.x = -velocity.x;
        return true;
    }
    return false;
}

// Follows a launch with no thrust.
OrbitHopGame::Shot OrbitHopGame::trace(Vec2 from, Vec2 velocity, int sourceLevel, int sourceSlot,
                                       float horizon, bool preview) const {
    Shot shot;
    constexpr float kStep = 1.0f / 120.0f;
    Vec2 p = from;
    float time = time_;
    bool left = false;
    const int steps = static_cast<int>(horizon / kStep);
    const int first = std::max(0, sourceLevel - 1);
    const int last = std::min(generated_, sourceLevel + 3);
    for (int step = 1; step <= steps; ++step) {
        time += kStep;
        const bool bounced = advance(p, velocity, kStep, time, sourceLevel, sourceSlot);
        // The preview draws as far as the first rail; the shot is still followed past it.
        if (preview && !shot.banked && (bounced || step % 5 == 0) && shot.count < kDots) shot.dots[shot.count++] = p;
        shot.banked |= bounced;

        for (int i = first; i <= last; ++i) {
            for (const OrbitHazard& h : level(i).hazards) {
                if (h.kind == Kind::None) continue;
                const bool hole = h.kind == Kind::BlackHole;
                if ((hole || preview) && length(h.at(time) - p) < h.radius + (hole ? 6.0f : kShip)) {
                    shot.blocked = true;
                    return shot;
                }
            }
            for (int slot = 0; slot < kSlots; ++slot) {
                const OrbitPlanet& planet = level(i).planets[slot];
                if (!planet.active) continue;
                if (preview && planet.moon && length(planet.moonAt(time) - p) < 20.0f + kShip) {
                    shot.blocked = true;
                    return shot;
                }
                const Vec2 to = Vec2{planet.x(time), planet.y} - p;
                if (i == sourceLevel && slot == sourceSlot) {
                    left |= dot(to, to) > planet.orbit * planet.orbit * 1.4f;
                    if (!left) continue;
                }
                if (dot(to, to) <= planet.orbit * planet.orbit) {
                    shot.hit = true;
                    shot.level = i;
                    shot.slot = slot;
                    // How nearly the flight line passes through the planet.
                    const float miss = std::fabs(cross(normalize(velocity), to));
                    shot.perfect = i > sourceLevel && miss < planet.orbit * 0.24f;
                    return shot;
                }
            }
        }
    }
    return shot;
}

OrbitHopGame::Shot OrbitHopGame::aim() const {
    return trace(ship_, heading() * (kFlightSpeed * speedBoost_), current_, slot_, 1.3f, true);
}

Vec2 OrbitHopGame::heading() const {
    const Vec2 radial = fromAngle(angle_);
    return Vec2{-radial.y, radial.x} * spin_;
}

void OrbitHopGame::reverse() {
    if (!flying_ && !riding() && !dead_) spin_ = -spin_;
}

void OrbitHopGame::startRide(int levels, OrbitEvents& events) {
    ride_ = highest_ + levels;
    flying_ = false;
    velocity_ = {0.0f, -kRideSpeed};
    events.add(Event::Hyper, ship_);
}

void OrbitHopGame::launch(OrbitEvents& events) {
    if (flying_ || riding() || dead_) return;
    started_ = true;
    if (meter_ >= 1.0f) {
        meter_ = 0.0f;
        ++stats_.hypers;
        startRide(5, events);
        return;
    }
    perfectLaunch_ = aim().perfect;
    velocity_ = heading() * (kFlightSpeed * speedBoost_);
    flying_ = true;
    leftSource_ = banked_ = false;
    sourceLevel_ = current_;
    sourceSlot_ = slot_;
    flightTime_ = 0.0f;
    events.add(Event::Launched, ship_);
}

void OrbitHopGame::settle(int index, int slot) {
    const Vec2 centre = planetAt(index, slot);
    const Vec2 relative = ship_ - centre;
    const OrbitPlanet& p = level(index).planets[slot];
    angle_ = std::atan2(relative.y, relative.x);
    spin_ = cross(relative, velocity_) >= 0.0f ? 1.0f : -1.0f;  // keep the momentum
    current_ = index;
    slot_ = slot;
    ship_ = centre + fromAngle(angle_) * p.orbit;
    flying_ = false;
    ride_ = -1;
    dwell_ = reverseTimer_ = 0.0f;
    speedBoost_ = p.type == Type::Sling ? 1.35f : 1.0f;
}

void OrbitHopGame::capture(int index, int slot, OrbitEvents& events) {
    const Type type = level(index).planets[slot].type;
    const int gained = index - highest_;
    settle(index, slot);
    fuel_ = std::min(1.0f, fuel_ + 0.34f);
    OrbitEvent& e = events.add(Event::Captured, planetAt(index, slot));
    if (gained <= 0) {
        stats_.streak = 0;  // caught by a planet already passed: safe, but no points
        return;
    }
    const int before = zone();
    highest_ = index;
    e.skipped = gained - 1;
    e.perfect = perfectLaunch_;
    e.bank = banked_;
    int points = gained + e.skipped * 3;
    if (perfectLaunch_) {
        stats_.streak += 1;
        stats_.bestStreak = std::max(stats_.bestStreak, stats_.streak);
        points += std::min(stats_.streak, 5);
        meter_ = std::min(1.0f, meter_ + 0.12f);
    } else {
        stats_.streak = 0;
    }
    if (banked_) {
        ++stats_.banks;
        points += 3;
        meter_ = std::min(1.0f, meter_ + 0.08f);
    }
    stats_.skips += e.skipped;
    if (type == Type::Dwarf) points += 2;
    score_ += points;
    e.points = points;
    if (zone() != before) events.add(Event::Zone, ship_);
    if (type == Type::Wormhole) {
        ++stats_.warps;
        startRide(3, events);
        events.list[events.count - 1].type = Event::Warp;
    }
}

void OrbitHopGame::die(Cause cause, OrbitEvents& events) {
    dead_ = true;
    events.add(Event::Died, ship_).cause = cause;
}

void OrbitHopGame::collectMotes(float radius, OrbitEvents& events) {
    const int last = std::min(generated_, current_ + 3);
    for (int i = std::max(1, current_ - 1); i <= last; ++i) {
        for (OrbitMote& m : mutableLevel(i).motes) {
            if (!m.active || length(m.at - ship_) > radius) continue;
            m.active = false;
            ++stats_.dust;
            ++score_;
            fuel_ = std::min(1.0f, fuel_ + 0.08f);
            if (!riding()) meter_ = std::min(1.0f, meter_ + 0.028f);
            events.add(Event::Dust, m.at);
        }
    }
}

void OrbitHopGame::orbitStep(float dt, OrbitEvents& events) {
    const OrbitPlanet& p = currentPlanet();
    dwell_ += dt;
    angle_ = wrapAngle(angle_ + spin_ * spinRate(p.type, current_) * dt);
    ship_ = planetAt(current_, slot_) + fromAngle(angle_) * p.orbit;
    if (p.type == Type::Reverser && (reverseTimer_ += dt) >= kReverseSeconds) {
        reverseTimer_ = 0.0f;
        spin_ = -spin_;
        events.add(Event::Reversed, ship_);
    }
    // A crumbling rock throws the ship off along its heading.
    if (p.type == Type::Crumble && started_ && dwell_ >= kCrumbleSeconds) {
        events.add(Event::Crumbled, planetAt(current_, slot_));
        const float keep = meter_;
        meter_ = 0.0f;  // the Hyperdrive is not spent by accident
        launch(events);
        meter_ = keep;
        mutableLevel(current_).planets[slot_].active = false;
        leftSource_ = true;
    }
}

void OrbitHopGame::flyStep(float dt, OrbitEvents& events) {
    flightTime_ += dt;
    if (thrust_ != 0.0f && fuel_ > 0.0f) {
        velocity_.x += thrust_ * kThrustPower * dt;
        fuel_ = std::max(0.0f, fuel_ - dt * 1.1f);
    }
    if (advance(ship_, velocity_, dt, time_, sourceLevel_, sourceSlot_)) {
        banked_ = true;
        events.add(Event::Bounced, ship_).cause = Cause::Rail;
    }
    const int first = std::max(0, current_ - 1);
    const int last = std::min(generated_, current_ + 3);

    // Rocks, moons and comets knock the ship away.
    const auto bounce = [&](Vec2 centre, float radius) {
        const Vec2 away = ship_ - centre;
        if (length(away) >= radius + kShip || dot(velocity_, away) >= 0.0f) return;
        velocity_ = reflect(velocity_, normalize(away));
        stats_.streak = 0;
        perfectLaunch_ = false;
        events.add(Event::Bounced, ship_).cause = Cause::Rock;
    };
    for (int i = std::max(1, first); i <= last; ++i) {
        for (const OrbitHazard& h : level(i).hazards) {
            if (h.kind == Kind::Asteroid || h.kind == Kind::Comet) {
                bounce(h.at(time_), h.radius);
            } else if (h.kind == Kind::BlackHole && length(h.at(time_) - ship_) < h.radius) {
                die(Cause::Swallowed, events);
                return;
            }
        }
        for (const OrbitPlanet& p : level(i).planets) {
            if (p.active && p.moon) bounce(p.moonAt(time_), 20.0f);
        }
    }

    collectMotes(44.0f, events);

    for (int i = first; i <= last; ++i) {
        for (int slot = 0; slot < kSlots; ++slot) {
            const OrbitPlanet& p = level(i).planets[slot];
            if (!p.active) continue;
            const float d = length(planetAt(i, slot) - ship_);
            if (i == sourceLevel_ && slot == sourceSlot_) {
                leftSource_ |= d > p.orbit * 1.18f;
                if (!leftSource_) continue;
            }
            if (d <= p.orbit) {
                capture(i, slot, events);
                return;
            }
        }
    }
    if (flightTime_ > 3.0f) die(Cause::Lost, events);
}

void OrbitHopGame::rideStep(float dt, OrbitEvents& events) {
    const int next = current_ + 1;
    const Vec2 to = planetAt(next, 0) - ship_;
    velocity_ = normalize(to) * kRideSpeed;
    const float step = kRideSpeed * dt;
    collectMotes(170.0f, events);
    if (length(to) > std::max(step, level(next).planets[0].orbit)) {
        ship_ = ship_ + velocity_ * dt;
        return;
    }
    const int before = zone();
    if (next > highest_) {
        highest_ = next;
        score_ += 2;
    }
    if (zone() != before) events.add(Event::Zone, ship_);
    current_ = next;
    slot_ = 0;
    if (next >= ride_) {
        settle(next, 0);
        events.add(Event::Captured, planetAt(next, 0));
    }
}

OrbitEvents OrbitHopGame::update(float dt, Rng& rng) {
    OrbitEvents events;
    if (dead_) return events;
    time_ += dt;

    if (riding()) {
        rideStep(dt, events);
    } else if (flying_) {
        flyStep(dt, events);
    } else {
        orbitStep(dt, events);
    }
    while (generated_ < current_ + 5) generate(rng);

    // The supernova, never far below.
    const float anchor = currentPlanet().y;
    if (started_) nova_ -= std::min(34.0f + highest_ * 2.0f, 118.0f) * dt;
    nova_ = std::min(nova_, anchor + kNovaGap);
    if (riding()) nova_ = std::max(nova_, std::min(anchor + kNovaGap, ship_.y + kNovaGap));
    if (!dead_ && !riding() && ship_.y + kShip > nova_) die(Cause::Supernova, events);

    float target = anchor - 700.0f;
    if (flying_ || riding()) target = std::min(target, ship_.y - 540.0f);
    camera_ = approach(camera_, target, riding() ? 14.0f : 5.0f, dt);
    return events;
}
