// How the hero runs, jumps, dashes, slams, climbs, swims and collides.
#include "games/emberdeep/game/common.h"

using namespace gameparts;

namespace {

constexpr float kDashSpeed = 19.0f;
constexpr float kDashTime = 0.22f;
constexpr float kHealTime = 0.6f;

}  // namespace

float EmberGame::slamDamage() const {
    return (21.0f + 6.0f * embers()) * might() * (has(Relic::Quake) ? 1.6f : 1.0f);
}

void EmberGame::dash() {
    if (dead() || choosing() || !has(kDash) || dashCool_ > 0.0f || hero_.dashTime > 0.0f) return;
    if (!hero_.grounded && hero_.wall == 0) {
        if (airDash_) return;
        airDash_ = true;
    }
    if (hero_.wall != 0) hero_.facing = -hero_.wall;
    hero_.dashTime = kDashTime;
    hero_.slamming = false;
    hero_.healing = hero_.recalling = 0.0f;
    dashCool_ = has(Relic::Quick) ? 0.25f : 0.45f;
    carry_ = 0;
    events_.add(Cue::Dash, hero_.center());
}

bool EmberGame::blocksHero(Tile tile) const {
    if (tile == Tile::Veil) return hero_.dashTime <= 0.0f;
    return solid(tile);
}

bool EmberGame::boxBlocked(float left, float top, float right, float bottom) const {
    for (int y = floorInt(top + kEps); y <= floorInt(bottom - kEps); ++y) {
        for (int x = floorInt(left + kEps); x <= floorInt(right - kEps); ++x) {
            if (blocksHero(world_.at(x, y))) return true;
        }
    }
    return false;
}

void EmberGame::moveHero(float dt) {
    Vec2& p = hero_.position;
    Vec2& v = hero_.velocity;
    constexpr float half = Hero::kWidth * 0.5f;
    // Falls and puffball throws must move in one piece at 60 fps, as the world's
    // proof does, or the hero clips corners the proof cleared. Under a tile is safe.
    const float travel = std::max(std::fabs(v.x), std::fabs(v.y)) * dt;
    const int steps = std::max(1, static_cast<int>(std::ceil(travel / 0.55f)));
    const float h = dt / steps;
    bool landed = false;
    float impact = 0.0f;

    for (int s = 0; s < steps; ++s) {
        // Sideways. A hero standing inside a veil (a dash that ran out) is let through.
        if (v.x != 0.0f) {
            const float nx = p.x + v.x * h;
            const float edge = v.x > 0 ? nx + half : nx - half;
            const int tx = floorInt(edge);
            const int current = floorInt(v.x > 0 ? p.x + half - kEps : p.x - half + kEps);
            bool hit = false;
            if (tx != current) {
                for (int y = floorInt(p.y - Hero::kHeight + kEps); y <= floorInt(p.y - kEps); ++y) {
                    hit |= blocksHero(world_.at(tx, y));
                }
            }
            if (hit) {
                p.x = v.x > 0 ? tx - half : tx + 1 + half;
                v.x = 0.0f;
            } else {
                p.x = nx;
            }
        }
        // Up and down.
        if (v.y > 0.0f) {
            const float ny = p.y + v.y * h;
            const int ty = floorInt(ny);
            bool hit = false;
            if (ty != floorInt(p.y - kEps)) {
                for (int x = floorInt(p.x - half + kEps); x <= floorInt(p.x + half - kEps); ++x) {
                    const Tile t = world_.at(x, ty);
                    hit |= blocksHero(t) ||
                           (t == Tile::Platform && dropTime_ <= 0.0f && p.y <= ty + kEps);
                }
            }
            if (hit) {
                p.y = static_cast<float>(ty);
                impact = v.y;
                v.y = 0.0f;
                landed = true;
            } else {
                p.y = ny;
            }
        } else if (v.y < 0.0f) {
            const float ny = p.y + v.y * h;
            const float head = ny - Hero::kHeight;
            const int ty = floorInt(head);
            bool hit = false;
            if (ty != floorInt(p.y - Hero::kHeight + kEps)) {
                for (int x = floorInt(p.x - half + kEps); x <= floorInt(p.x + half - kEps); ++x) {
                    hit |= blocksHero(world_.at(x, ty));
                }
            }
            if (hit) {
                p.y = ty + 1 + Hero::kHeight;
                v.y = 0.0f;
            } else {
                p.y = ny;
            }
        }
    }

    // Standing on something?
    bool ground = false;
    if (v.y >= 0.0f) {
        const float below = p.y + 0.02f;
        const int ty = floorInt(below);
        if (below - ty < 0.05f) {
            for (int x = floorInt(p.x - half + kEps); x <= floorInt(p.x + half - kEps); ++x) {
                const Tile t = world_.at(x, ty);
                ground |= blocksHero(t) ||
                          (t == Tile::Platform && dropTime_ <= 0.0f && p.y <= ty + kEps);
            }
        }
    }
    if (ground && !hero_.grounded && landed && impact > 12.0f) events_.add(Cue::Land, p, impact);
    hero_.grounded = ground;
}

void EmberGame::startJump() {
    Vec2& v = hero_.velocity;
    bool winged = false;
    const float spring = has(Relic::Spring) ? 1.07f : 1.0f;
    if (wet_) {
        // At the surface a real leap; deeper down, a swimming stroke.
        const Tile over = world_.at(floorInt(hero_.position.x), floorInt(hero_.position.y - 1.5f));
        const bool surface = over != Tile::Water && !solid(over);
        v.y = surface ? -kJumpSpeed * spring : -phys::kSwimStroke;
        hero_.grounded = false;
        coyote_ = 0.0f;
        airJump_ = airDash_ = false;
    } else if (hero_.grounded || coyote_ > 0.0f) {
        v.y = -kJumpSpeed * spring;
        hero_.grounded = false;
        coyote_ = 0.0f;
    } else if (hero_.wall != 0) {
        const int wall = hero_.wall;
        v = {-wall * 9.0f, -kJumpSpeed * 0.92f};
        kick_ = 0.15f;
        carry_ = wall;  // drift back and grab again, so one button can climb
        hero_.facing = -wall;
        hero_.wall = 0;
        airDash_ = false;
    } else if (has(kWings) && !airJump_) {
        v.y = -kAirJumpSpeed * spring;
        airJump_ = true;
        winged = true;
    } else {
        return;  // keep the press buffered
    }
    hero_.slamming = false;  // any jump pulls out of a slam
    buffer_ = 0.0f;
    events_.add(Cue::Jump, hero_.position, winged ? 1.0f : 0.0f);
}

void EmberGame::updateHero(float dt, int direction, bool downHeld) {
    Vec2& v = hero_.velocity;
    sinceJump_ += dt;
    sinceTap_ += dt;
    sinceDown_ += dt;
    buffer_ = std::max(0.0f, buffer_ - dt);
    coyote_ = std::max(0.0f, coyote_ - dt);
    dropTime_ = std::max(0.0f, dropTime_ - dt);
    dashCool_ = std::max(0.0f, dashCool_ - dt);
    kick_ = std::max(0.0f, kick_ - dt);
    hurtLock_ = std::max(0.0f, hurtLock_ - dt);
    spikeWait_ = std::max(0.0f, spikeWait_ - dt);
    slamWait_ = std::max(0.0f, slamWait_ - dt);
    hero_.invulnerable = std::max(0.0f, hero_.invulnerable - dt);
    lanceWait_ = std::max(0.0f, lanceWait_ - dt);
    ward_ = std::max(0.0f, ward_ - dt);

    // What the hero should be doing sideways.
    if (direction != 0) {
        lastDirection_ = direction;
        sinceDirection_ = 0.0f;
    } else {
        // Letting go in mid air stops the hero, unless the jump caused it.
        if (!hero_.grounded && sinceDirection_ == 0.0f && sinceJump_ > kRemoteSlack && !leaping_) {
            carry_ = 0;
        }
        sinceDirection_ += dt;
    }
    int move = direction;
    if (hero_.grounded && buffer_ <= 0.0f) {
        if (sinceJump_ > 0.1f) {
            carry_ = 0;
            leaping_ = false;
        }
    } else if (direction != 0 && !leaping_) {
        carry_ = direction;
    }
    if (!hero_.grounded || buffer_ > 0.0f) move = carry_;
    updateRecall(dt, direction);
    if (hero_.recalling > 0.0f) move = 0;

    // Focus: stand still a moment to turn a pip into a heart.
    downHeld_ = downHeld && hero_.grounded && direction == 0 ? downHeld_ + dt : 0.0f;
    if (downHeld_ > 0.35f && nearLantern_ < 0 && hero_.recalling <= 0.0f) heal();
    if (hero_.healing > 0.0f) {
        if (direction != 0 || !hero_.grounded) {
            hero_.healing = 0.0f;
        } else {
            move = 0;
            hero_.healing += dt / kHealTime;
            if (hero_.healing >= 1.0f) {
                hero_.healing = 0.0f;
                charge_ = std::max(0.0f, charge_ - 1.0f);
                hero_.hp = std::min(maxHp(), hero_.hp + 1);
                downHeld_ = 0.0f;
                events_.add(Cue::Heal, hero_.center());
            }
        }
    }

    if (move != 0 && kick_ <= 0.0f) hero_.facing = move;
    const int cx = floorInt(hero_.position.x), cy = floorInt(hero_.position.y - Hero::kHeight * 0.5f);
    const Tile around = world_.at(cx, cy);
    const bool draft = around == Tile::Updraft;
    if ((around == Tile::Water) != wet_) {
        wet_ = !wet_;
        if (std::fabs(v.y) > 3.0f) events_.add(Cue::Splash, {hero_.position.x, hero_.position.y - 0.5f});
        if (wet_) hero_.slamming = false;
    }
    if (wet_ || draft) airJump_ = airDash_ = false;
    const float speed = kRunSpeed * (1.0f + 0.08f * level(Perk::Swift)) * (wet_ ? 0.75f : 1.0f);

    if (hero_.dashTime > 0.0f) {
        hero_.dashTime -= dt;
        v = {hero_.facing * kDashSpeed, 0.0f};
        // Never come to rest inside a veil.
        if (hero_.dashTime <= 0.0f) {
            constexpr float half = Hero::kWidth * 0.5f;
            const Vec2 p = hero_.position;
            for (int y = floorInt(p.y - Hero::kHeight + kEps); y <= floorInt(p.y - kEps); ++y) {
                for (int x = floorInt(p.x - half + kEps); x <= floorInt(p.x + half - kEps); ++x) {
                    if (world_.at(x, y) == Tile::Veil) hero_.dashTime = dt;
                }
            }
        }
    } else {
        if (hurtLock_ <= 0.0f && kick_ <= 0.0f) {
            v.x = approach(v.x, hero_.slamming ? 0.0f : move * speed, hero_.grounded ? 30.0f : 22.0f,
                           dt);
            if (move == 0 && std::fabs(v.x) < 0.3f) v.x = 0.0f;
        }
        if (draft && !hero_.slamming) {  // warm air lifts; DOWN sinks through it
            v.y = approach(v.y, downHeld ? phys::kSinkSpeed : -phys::kDraftSpeed, 8.6f, dt);
        } else if (wet_) {
            v.y = std::min(v.y + kGravity * 0.35f * dt, downHeld ? 7.0f : phys::kSinkSpeed);
        } else {
            v.y = std::min(v.y + kGravity * dt, hero_.slamming ? kSlamSpeed : kMaxFall);
        }
        if (has(kGlide) && jumpHeld_ && !hero_.grounded && !hero_.slamming) v.y = std::min(v.y, phys::kGlideFall);
    }
    // The Gale Moth's wind.
    if (gustTime_ > 0.0f) {
        gustTime_ -= dt;
        const float nx = hero_.position.x + gust_ * dt;
        constexpr float half = Hero::kWidth * 0.5f;
        if (hero_.dashTime <= 0.0f &&
            !boxBlocked(nx - half, hero_.position.y - Hero::kHeight, nx + half, hero_.position.y)) {
            hero_.position.x = nx;
        }
    }

    // Claws catch a wall on the way down.
    hero_.wall = 0;
    if (has(kClaws) && !hero_.grounded && hero_.dashTime <= 0.0f && !hero_.slamming && move != 0 &&
        v.y > -2.0f) {
        constexpr float half = Hero::kWidth * 0.5f;
        const float side = hero_.position.x + move * (half + 0.08f);
        const Tile t = world_.at(floorInt(side), floorInt(hero_.position.y - Hero::kHeight * 0.6f));
        if (t == Tile::Rock || t == Tile::Cracked) {
            hero_.wall = move;
            v.y = std::min(v.y, 2.5f);
            airJump_ = false;
            airDash_ = false;
        }
    }

    if (buffer_ > 0.0f) startJump();

    const bool wasSlamming = hero_.slamming;
    const float fallSpeed = v.y;
    moveHero(dt);

    // A puffball throws whatever lands or walks on it.
    if (hero_.grounded) {
        const int ty = floorInt(hero_.position.y + 0.1f);
        constexpr float half = Hero::kWidth * 0.5f;
        if (world_.at(floorInt(hero_.position.x - half + kEps), ty) == Tile::Bounce ||
            world_.at(floorInt(hero_.position.x + half - kEps), ty) == Tile::Bounce) {
            v.y = -kBounceSpeed * (wasSlamming ? 1.1f : 1.0f);
            hero_.grounded = hero_.slamming = false;
            airJump_ = airDash_ = false;
            coyote_ = 0.0f;
            events_.add(Cue::Bounce, hero_.position);
        }
    }

    if (hero_.grounded) {
        coyote_ = 0.1f;
        airJump_ = airDash_ = false;
        if (wasSlamming && fallSpeed >= 0.0f) {
            const int ty = floorInt(hero_.position.y + 0.1f);
            const int tx = floorInt(hero_.position.x);
            breakAround(tx, ty, has(Relic::Quake) ? 3 : 2);
            hero_.slamming = false;
            events_.add(Cue::Slam, hero_.position);
            for (Enemy& e : enemies_) {
                if (e.alive && std::fabs(e.position.x - hero_.position.x) < (has(Relic::Quake) ? 5.0f : 3.0f) &&
                    std::fabs(e.position.y - hero_.position.y) < 1.6f) {
                    damageFoe(e, slamDamage(), hero_.center());
                }
            }
            if (boss_.active() && boss_.gap(hero_.center()) < 2.0f) {
                damageBoss(45.0f * might());
            }
            hero_.invulnerable = std::max(hero_.invulnerable, 0.25f);
        }
        // Remember firm ground, away from spikes and breakable floors.
        const int tx = floorInt(hero_.position.x), ty = floorInt(hero_.position.y + 0.1f);
        if (world_.at(tx - 1, ty) == Tile::Rock && world_.at(tx, ty) == Tile::Rock &&
            world_.at(tx + 1, ty) == Tile::Rock && world_.at(tx, ty - 1) != Tile::Water && !boss_.active()) {
            safe_ = {tx + 0.5f, static_cast<float>(ty)};
        }
    }
    // Spikes send the hero back to firm ground.
    const int sx0 = floorInt(hero_.position.x - 0.2f), sx1 = floorInt(hero_.position.x + 0.2f);
    const int sy = floorInt(hero_.position.y - 0.3f);
    if (spikeWait_ <= 0.0f && (world_.at(sx0, sy) == Tile::Spikes || world_.at(sx1, sy) == Tile::Spikes)) {
        spikeWait_ = 0.5f;
        hero_.invulnerable = 0.0f;
        hero_.dashTime = 0.0f;
        hurt(1, hero_.center());
        if (hero_.hp > 0) {
            hero_.position = safe_;
            hero_.velocity = {0.0f, 0.0f};
            hero_.slamming = false;
            carry_ = 0;
        }
    }
}
