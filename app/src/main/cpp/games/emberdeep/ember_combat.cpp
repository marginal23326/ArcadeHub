// Creatures, the hero's automatic weapons, projectiles, hazards and pickups.

#include <algorithm>
#include <cmath>
#include <cstdlib>

#include "games/emberdeep/ember_game.h"

namespace {

struct FoeSpec {
    float halfW, halfH, hp, speed;
    int glim;
};

const FoeSpec kFoes[static_cast<int>(Foe::Count)] = {
    {0.46f, 0.36f, 20.0f, 2.0f, 3},   // Crawler
    {0.42f, 0.44f, 26.0f, 5.0f, 4},   // Hopper
    {0.42f, 0.36f, 14.0f, 3.6f, 3},   // Flyer
    {0.46f, 0.54f, 30.0f, 0.0f, 6},   // Spitter
    {0.62f, 0.54f, 44.0f, 2.2f, 8},   // Charger
    {0.40f, 0.40f, 18.0f, 2.2f, 6},   // Wisp
    {0.48f, 0.48f, 38.0f, 1.2f, 6},   // Puffcap
    {0.42f, 0.36f, 20.0f, 0.0f, 5},   // Leaper
    {0.42f, 0.40f, 22.0f, 3.0f, 7},   // Diver
    {0.48f, 0.55f, 42.0f, 0.0f, 9},   // Sentry
};

int floorInt(float v) { return static_cast<int>(std::floor(v)); }

// Health by land: the hero grows quickly, so the far ones must grow faster.
constexpr float kToughness[kRegionCount] = {1.0f, 1.3f, 2.0f, 2.2f, 2.6f, 4.0f, 4.5f};
// How deep into the run a land is, for speed and gems.
constexpr float kTier[kRegionCount] = {0.0f, 0.5f, 1.0f, 1.0f, 1.5f, 2.0f, 2.0f};

// Hearts a creature takes: two from anything in the forge, and from elites past the first lands.
int bite(int region, bool elite) { return region >= kForge || (elite && region >= kSky) ? 2 : 1; }

bool stops(Tile t) {
    return t == Tile::Rock || t == Tile::Cracked || t == Tile::Door || t == Tile::Seal ||
           t == Tile::Veil || t == Tile::Bounce || t == Tile::Gate;
}

}  // namespace

float Enemy::halfW() const { return kFoes[static_cast<int>(foe)].halfW * (elite ? 1.3f : 1.0f); }
float Enemy::halfH() const { return kFoes[static_cast<int>(foe)].halfH * (elite ? 1.3f : 1.0f); }

// --- Creatures ---------------------------------------------------------------

void EmberGame::resetFoes() {
    for (Enemy& e : enemies_) e.alive = false;
    for (Projectile& p : projectiles_) p.alive = false;
    for (Hazard& h : hazards_) h.alive = false;
    for (Pickup& p : pickups_) {
        // Glim left lying around is not lost to a rest.
        if (p.alive && !p.heart) {
            glim_ += p.value;
        }
        p.alive = false;
    }
    for (uint8_t& k : killed_) k = 0;
    for (bool& a : active_) a = false;
}

void EmberGame::spawnFoe(const Spawn& spawn, int chunk, int index) {
    for (Enemy& e : enemies_) {
        if (e.alive) continue;
        const FoeSpec& spec = kFoes[static_cast<int>(spawn.foe)];
        const int region = world_.region(spawn.x, spawn.y);
        e = Enemy{};
        e.alive = true;
        e.foe = spawn.foe;
        e.elite = spawn.elite;
        e.chunk = chunk;
        e.index = index;
        e.position = {spawn.x + 0.5f, spawn.y + 1.0f - e.halfH()};
        e.home = e.position;
        e.hp = e.maxHp = spec.hp * kToughness[region] * (1.0f + 0.1f * embers()) * (e.elite ? 2.4f : 1.0f);
        e.facing = rng_.chance(0.5f) ? 1 : -1;
        e.timer = rng_.range(0.4f, 1.6f);
        return;
    }
}

// Creatures exist only around the hero: a chunk fills when it comes near and
// empties once it is well behind.
void EmberGame::activateFoes() {
    const int chunk = World::chunkAt(hero_.position.x, hero_.position.y - 0.5f);
    const int hc = chunk % World::kCols, hr = chunk / World::kCols;
    for (int c = 0; c < World::kChunks; ++c) {
        const int dx = std::abs(c % World::kCols - hc), dy = std::abs(c / World::kCols - hr);
        if (!active_[c] && dx <= 1 && dy <= 1 && !boss_.active() && trial_ < 0) {
            active_[c] = true;
            const auto& spawns = world_.spawns(c);
            for (int i = 0; i < static_cast<int>(spawns.size()) && i < 8; ++i) {
                if (!((killed_[c] >> i) & 1)) spawnFoe(spawns[i], c, i);
            }
            // Past the first land every nest has one more, in slot 4.
            if (!spawns.empty() && world_.region(spawns[0].x, spawns[0].y) > kFens && spawns[0].foe != Foe::Leaper &&
                !((killed_[c] >> 4) & 1)) {
                reinforce(spawns[0], c);
            }
        } else if (active_[c] && (dx > 2 || dy > 2)) {
            active_[c] = false;
            for (Enemy& e : enemies_) {
                if (e.alive && e.chunk == c) e.alive = false;
            }
        }
    }
}

// A second of the same kind, beside the first where there is room to stand.
void EmberGame::reinforce(Spawn spawn, int chunk) {
    const bool flies = spawn.foe == Foe::Flyer || spawn.foe == Foe::Wisp || spawn.foe == Foe::Diver;
    for (int step : {2, -2, 1, -1}) {
        const int x = spawn.x + step;
        const Tile under = world_.at(x, spawn.y + 1);
        if (stops(world_.at(x, spawn.y)) || stops(world_.at(x, spawn.y - 1)) ||
            stops(world_.at((spawn.x + x) / 2, spawn.y)) ||
            (!flies && !(stops(under) || under == Tile::Platform))) {
            continue;
        }
        spawn.x = static_cast<int16_t>(x);
        break;
    }
    spawn.elite = false;
    spawnFoe(spawn, chunk, 4);
}

bool EmberGame::shiftFoe(Enemy& e, float dx) {
    const float hw = e.halfW(), hh = e.halfH();
    const float nx = e.position.x + dx;
    const int tx = floorInt(dx > 0 ? nx + hw : nx - hw);
    for (int y = floorInt(e.position.y - hh + 0.02f); y <= floorInt(e.position.y + hh - 0.02f); ++y) {
        if (stops(world_.at(tx, y))) return true;
    }
    e.position.x = nx;
    return false;
}

bool EmberGame::moveFoe(Enemy& e, float dt) {
    const float hw = e.halfW(), hh = e.halfH();
    bool wall = false;
    e.grounded = false;
    if (e.velocity.x != 0.0f) {
        wall = shiftFoe(e, e.velocity.x * dt);
        if (wall) e.velocity.x = 0.0f;
    }
    if (e.velocity.y != 0.0f) {
        const float ny = e.position.y + e.velocity.y * dt;
        const bool falling = e.velocity.y > 0.0f;
        const float edge = falling ? ny + hh : ny - hh;
        const int ty = floorInt(edge);
        bool hit = false;
        for (int x = floorInt(e.position.x - hw + 0.02f); x <= floorInt(e.position.x + hw - 0.02f); ++x) {
            const Tile t = world_.at(x, ty);
            hit |= stops(t) || (falling && (t == Tile::Platform || t == Tile::Spikes) &&
                                e.position.y + hh <= ty + 0.02f);
        }
        if (!hit) {
            e.position.y = ny;
        } else {
            e.position.y = falling ? ty - hh : ty + 1 + hh;
            e.grounded = falling;
            e.velocity.y = 0.0f;
        }
    }
    return wall;
}

void EmberGame::updateFoes(float dt) {
    const Vec2 target = hero_.center();
    for (Enemy& e : enemies_) {
        if (!e.alive) continue;
        const Vec2 to = target - e.position;
        // Out of sight, out of simulation.
        if (std::fabs(to.x) > 22.0f || std::fabs(to.y) > 14.0f) continue;
        e.flash = std::max(0.0f, e.flash - dt);
        e.shield = std::max(0.0f, e.shield - dt);
        e.slow = std::max(0.0f, e.slow - dt);
        if (!hero_.slamming) e.dived = false;
        if (hush_ > 0.0f) continue;  // frozen, and harmless to touch
        const float pace = (e.slow > 0.0f ? 0.45f : 1.0f);
        const int region = world_.region(floorInt(e.home.x), floorInt(e.home.y));
        const float speed =
            kFoes[static_cast<int>(e.foe)].speed * (1.0f + 0.2f * kTier[region]) * pace;
        const float step = dt * pace;
        e.timer -= step;

        // Whether there is floor to walk onto ahead.
        // Calls made every so often while the hero is close.
        auto call = [&](Sfx sound, float range, float every) {
            if (e.timer > 0.0f || length(to) > range) return;
            events_.sound(sound, e.position);
            e.timer = every;
        };
        auto edgeAhead = [&](int dir) {
            const float x = e.position.x + dir * (e.halfW() + 0.15f);
            const Tile t = world_.at(floorInt(x), floorInt(e.position.y + e.halfH() + 0.1f));
            return !(stops(t) || t == Tile::Platform);
        };

        switch (e.foe) {
            case Foe::Crawler:
                if (e.grounded && edgeAhead(e.facing)) e.facing = -e.facing;
                e.velocity.x = e.facing * speed;
                e.velocity.y = std::min(e.velocity.y + 40.0f * dt, 18.0f);
                if (moveFoe(e, dt)) e.facing = -e.facing;
                call(Sfx::EmberSkitter, 7.0f, 1.3f);
                break;
            case Foe::Hopper:
                e.velocity.y = std::min(e.velocity.y + 40.0f * dt, 18.0f);
                moveFoe(e, dt);
                if (e.grounded) {
                    e.velocity.x = 0.0f;
                    if (e.timer <= 0.0f) {
                        const bool hunting = length(to) < 10.0f;
                        e.facing = hunting ? (to.x > 0 ? 1 : -1) : -e.facing;
                        e.velocity = {e.facing * speed * (hunting ? 1.0f : 0.5f), -13.5f};
                        e.timer = 1.1f + rng_.unit() * 0.6f;
                        e.position.y -= 0.02f;
                        if (length(to) < 12.0f) events_.sound(Sfx::EmberHop, e.position);
                    }
                }
                break;
            case Foe::Flyer: {
                const bool hunting = length(to) < 9.0f && lineOfSight(e.position, target);
                const Vec2 goal = hunting ? target
                                          : e.home + Vec2{std::sin(time_ * 1.3f + e.index * 2.0f) * 2.5f,
                                                          std::sin(time_ * 2.1f + e.chunk) * 0.8f};
                const Vec2 want = normalize(goal - e.position) * (hunting ? speed : speed * 0.6f);
                e.velocity.x = approach(e.velocity.x, want.x, 3.0f, dt);
                e.velocity.y = approach(e.velocity.y, want.y + std::sin(time_ * 7.0f + e.index) * 0.8f,
                                        3.0f, dt);
                moveFoe(e, dt);
                if (e.velocity.x != 0.0f) e.facing = e.velocity.x > 0 ? 1 : -1;
                if (hunting) call(Sfx::EmberSwoop, 9.0f, 2.0f);
                break;
            }
            case Foe::Spitter:
                e.velocity.y = std::min(e.velocity.y + 40.0f * dt, 18.0f);
                e.velocity.x = 0.0f;
                moveFoe(e, dt);
                e.facing = to.x > 0 ? 1 : -1;
                if (e.timer <= 0.0f) {
                    e.timer = 2.5f - 0.3f * kTier[region];
                    const Vec2 from = e.position + Vec2{e.facing * 0.3f, -0.3f};
                    if (length(to) < 12.0f && lineOfSight(from, target)) {
                        shoot(Shot::Spit, from, normalize(target - from) * (7.0f + kTier[region]),
                              static_cast<float>(bite(region, e.elite)), true, 2.4f);
                        events_.sound(Sfx::EmberSpit, from);
                    } else {
                        e.timer = 0.5f;
                    }
                }
                break;
            case Foe::Charger:
                e.velocity.y = std::min(e.velocity.y + 40.0f * dt, 18.0f);
                if (e.state == 0) {  // patrol
                    if (e.grounded && edgeAhead(e.facing)) e.facing = -e.facing;
                    e.velocity.x = e.facing * speed;
                    if (moveFoe(e, dt)) e.facing = -e.facing;
                    if (e.timer <= 0.0f && std::fabs(to.y) < 1.6f && std::fabs(to.x) < 10.0f &&
                        lineOfSight(e.position, target)) {
                        e.state = 1;
                        e.timer = 0.55f;
                        e.facing = to.x > 0 ? 1 : -1;
                        events_.sound(Sfx::EmberGrowl, e.position);
                    }
                } else if (e.state == 1) {  // wind up
                    e.velocity.x = 0.0f;
                    moveFoe(e, dt);
                    if (e.timer <= 0.0f) {
                        e.state = 2;
                        e.timer = 1.0f;
                        events_.sound(Sfx::EmberRush, e.position);
                    }
                } else if (e.state == 2) {  // charge
                    const bool ledge = e.grounded && edgeAhead(e.facing);
                    e.velocity.x = ledge ? 0.0f : e.facing * 11.0f * pace;
                    const bool wall = moveFoe(e, dt);
                    if (wall) events_.sound(Sfx::EmberRumble, e.position);
                    if (wall || ledge || e.timer <= 0.0f) {
                        e.state = 3;
                        e.timer = 0.9f;
                    }
                } else {  // catching its breath
                    e.velocity.x = 0.0f;
                    moveFoe(e, dt);
                    if (e.timer <= 0.0f) {
                        e.state = 0;
                        e.timer = 1.0f;
                    }
                }
                break;
            case Foe::Wisp: {
                const float d = length(to);
                const Vec2 want = d < 11.0f ? normalize(to) * speed : Vec2{};
                e.velocity.x = approach(e.velocity.x, want.x, 1.6f, dt);
                e.velocity.y = approach(e.velocity.y, want.y, 1.6f, dt);
                e.position = e.position + e.velocity * dt;  // walls mean nothing to it
                e.facing = to.x > 0 ? 1 : -1;
                call(Sfx::EmberWisp, 9.0f, 3.0f);
                break;
            }
            case Foe::Puffcap:  // waddles up, swells, and coughs a cloud
                e.velocity.y = std::min(e.velocity.y + 40.0f * dt, 18.0f);
                if (e.state == 0) {
                    if (e.grounded && edgeAhead(e.facing)) e.facing = -e.facing;
                    e.velocity.x = e.facing * speed;
                    if (moveFoe(e, dt)) e.facing = -e.facing;
                    if (e.timer <= 0.0f && length(to) < 2.6f) {
                        e.state = 1;
                        e.timer = 0.8f;
                        events_.sound(Sfx::EmberPod, e.position);
                    }
                } else {
                    e.velocity.x = 0.0f;
                    moveFoe(e, dt);
                    if (e.timer <= 0.0f && e.state == 1) {
                        if (Hazard* h = addHazard(HazardKind::Spore, e.position, 0.05f, 0.5f, 1.7f)) h->cry = Sfx::EmberSplat;
                        e.state = 2;
                        e.timer = 1.8f;
                    } else if (e.timer <= 0.0f) {
                        e.state = 0;
                        e.timer = 0.4f;
                    }
                }
                break;
            case Foe::Leaper:  // bides in the water, then arcs out at the hero
                if (e.state == 0) {
                    e.position = {e.home.x, e.home.y + std::sin(time_ * 2.0f + e.index) * 0.12f};
                    if (e.timer <= 0.0f && std::fabs(to.x) < 7.0f && to.y < 1.0f && to.y > -6.0f) {
                        e.state = 1;
                        const float rise = clampf(-to.y + 1.8f, 2.0f, 6.0f);
                        const float up = std::sqrt(60.0f * rise);
                        e.velocity = {clampf(to.x * 30.0f / up, -8.0f, 8.0f), -up};
                        e.facing = to.x > 0 ? 1 : -1;
                        events_.add(Cue::Splash, e.position);
                    }
                } else {
                    e.velocity.y += 30.0f * step;
                    const Vec2 next = e.position + e.velocity * step;
                    if (stops(world_.at(floorInt(next.x), floorInt(e.position.y)))) e.velocity.x = -e.velocity.x;
                    else e.position.x = next.x;
                    if (e.velocity.y < 0.0f && stops(world_.at(floorInt(e.position.x), floorInt(next.y - e.halfH())))) {
                        e.velocity.y = 0.0f;
                    } else {
                        e.position.y = next.y;
                    }
                    if (e.velocity.y > 0.0f && e.position.y >= e.home.y) {
                        e.state = 0;
                        e.timer = 1.4f;
                        events_.add(Cue::Splash, e.position);
                        e.position = e.home;
                    }
                }
                break;
            case Foe::Diver:  // circles high, marks the spot, stoops
                if (e.state == 0) {
                    const Vec2 goal = e.home + Vec2{std::sin(time_ * 1.1f + e.index * 2.0f) * 2.0f,
                                                    std::sin(time_ * 1.9f + e.chunk) * 0.5f};
                    e.velocity = normalize(goal - e.position) * std::min(speed, length(goal - e.position) * 3.0f);
                    moveFoe(e, dt);
                    e.facing = to.x > 0 ? 1 : -1;
                    if (e.timer <= 0.0f && std::fabs(to.x) < 8.0f && to.y > 0.5f && to.y < 9.0f &&
                        lineOfSight(e.position, target)) {
                        e.state = 1;
                        e.timer = 0.6f;
                        e.aim = target;
                        events_.sound(Sfx::EmberSwoop, e.position);
                    }
                } else if (e.state == 1) {
                    e.velocity = {0.0f, -0.6f};
                    moveFoe(e, dt);
                    if (e.timer <= 0.0f) {
                        e.state = 2;
                        e.timer = 0.75f;
                        e.velocity = normalize(e.aim - e.position) * (14.0f * pace);
                    }
                } else {
                    const bool wall = moveFoe(e, dt);
                    if (wall || e.grounded || e.timer <= 0.0f) {
                        e.state = 0;
                        e.timer = 1.8f;
                        e.velocity = {0.0f, -4.0f};
                    }
                }
                break;
            case Foe::Sentry:  // a rooted crystal that throws shards in threes
                e.velocity.y = std::min(e.velocity.y + 40.0f * dt, 18.0f);
                e.velocity.x = 0.0f;
                moveFoe(e, dt);
                e.facing = to.x > 0 ? 1 : -1;
                if (e.timer <= 0.0f && e.state == 0) {
                    if (length(to) < 12.0f && lineOfSight(e.position + Vec2{0.0f, -0.4f}, target)) {
                        e.state = 1;
                        e.timer = 0.7f;
                        events_.sound(Sfx::EmberBeamCharge, e.position);
                    } else {
                        e.timer = 0.4f;
                    }
                } else if (e.timer <= 0.0f) {
                    const Vec2 from = e.position + Vec2{0.0f, -0.4f};
                    const float aim = std::atan2(target.y - from.y, target.x - from.x);
                    for (int i = -1; i <= 1; ++i) {
                        shoot(Shot::Shard, from, fromAngle(aim + i * 0.3f) * 8.0f,
                              static_cast<float>(bite(region, e.elite)), true, 2.0f);
                    }
                    events_.sound(Sfx::EmberSpit, from);
                    e.state = 0;
                    e.timer = 2.6f;
                }
                break;
            case Foe::Count: break;
        }

        // Touching hurts, unless the hero is coming down on it.
        const Vec2 gap = hero_.center() - e.position;
        if (std::fabs(gap.x) < e.halfW() + Hero::kWidth * 0.5f - 0.1f &&
            std::fabs(gap.y) < e.halfH() + Hero::kHeight * 0.5f - 0.15f) {
            if (hero_.slamming) {  // once per dive, however many frames it overlaps
                if (!e.dived) damageFoe(e, slamDamage(), hero_.center());
                e.dived = true;
            } else if (hero_.dashTime > 0.0f && has(Relic::Quick)) {
                if (e.shield <= 0.0f) {
                    e.shield = 0.4f;
                    damageFoe(e, 24.0f * might() * (1.0f + embers()), hero_.center());
                }
            } else {
                if (has(Relic::Thorns) && e.shield <= 0.0f) {
                    e.shield = 0.5f;
                    damageFoe(e, 22.0f * might() * (1.0f + embers()), hero_.center());
                }
                hurt(bite(region, e.elite), e.position);
            }
        }
    }
}

void EmberGame::damageFoe(Enemy& e, float damage, Vec2 from) {
    if (!e.alive) return;
    e.hp -= damage;
    e.flash = 0.12f;
    const float push = e.position.x >= from.x ? 1.0f : -1.0f;
    if (e.foe == Foe::Flyer || e.foe == Foe::Wisp || e.foe == Foe::Diver) e.velocity = normalize(e.position - from) * 5.0f;
    else if (!e.elite && e.foe != Foe::Charger && e.foe != Foe::Spitter && e.foe != Foe::Sentry && e.foe != Foe::Leaper) {
        shiftFoe(e, push * 0.08f);
    }
    events_.add(Cue::Hit, e.position);
    if (e.hp > 0.0f) return;

    e.alive = false;
    if (e.index < 8) killed_[e.chunk] |= static_cast<uint8_t>(1u << e.index);
    const int region = world_.region(floorInt(e.home.x), floorInt(e.home.y));
    const int glim = static_cast<int>(kFoes[static_cast<int>(e.foe)].glim * (1.0f + 0.6f * kTier[region])) *
                     (e.elite ? 4 : 1);
    const float luck = has(Relic::Clover) ? 3.0f : 1.0f;
    drop(e.position, glim, hero_.hp < maxHp() && rng_.chance((e.elite ? 0.5f : 0.05f) * luck));
    gainCharge(e.elite ? 0.4f : 0.12f);
    events_.add(Cue::Kill, e.position, static_cast<float>(e.foe), {e.elite ? 1.0f : 0.0f, 0.0f});
}

// --- Weapons -----------------------------------------------------------------

bool EmberGame::lineOfSight(Vec2 a, Vec2 b) const {
    const Vec2 d = b - a;
    const int steps = std::max(1, static_cast<int>(length(d) / 0.5f));
    for (int i = 1; i < steps; ++i) {
        const Vec2 p = a + d * (static_cast<float>(i) / steps);
        if (stops(world_.at(floorInt(p.x), floorInt(p.y)))) return false;
    }
    return true;
}

// Nearest creature or boss within range, measured to its edge. `skip` leaves
// out one enemy slot.
bool EmberGame::nearestTarget(Vec2 from, float range, bool sight, Vec2& out, int skip) const {
    float best = range;
    bool found = false;
    for (int i = 0; i < kEnemies; ++i) {
        const Enemy& e = enemies_[i];
        if (!e.alive || i == skip) continue;
        const float d = length(e.position - from) - e.halfW();
        if (d < best && (!sight || lineOfSight(from, e.position))) {
            best = d;
            out = e.position;
            found = true;
        }
    }
    if (boss_.fighting() && boss_.gap(from) < best) {
        out = boss_.middle();
        found = true;
    }
    return found;
}

Projectile* EmberGame::shoot(Shot kind, Vec2 from, Vec2 velocity, float damage, bool hostile,
                             float life) {
    for (Projectile& p : projectiles_) {
        if (p.alive) continue;
        p = Projectile{};
        p.alive = true;
        p.kind = kind;
        p.position = from;
        p.velocity = velocity;
        p.damage = damage;
        p.hostile = hostile;
        p.life = life;
        p.falls = kind == Shot::Bomb || kind == Shot::Seed || kind == Shot::Anvil;
        static constexpr float kRadius[] = {0.22f, 0.28f, 0.24f, 0.30f, 0.26f, 0.48f, 0.24f};
        p.radius = kRadius[static_cast<int>(kind)];
        return &p;
    }
    return nullptr;
}

void EmberGame::explode(Vec2 at, float radius, float damage) {
    for (Enemy& e : enemies_) {
        if (e.alive && length(e.position - at) < radius + e.halfW()) damageFoe(e, damage, at);
    }
    if (boss_.fighting() && boss_.gap(at) < radius) damageBoss(damage);
    events_.add(Cue::Explode, at, radius);
    events_.sound(Sfx::EmberExplosion, at);
}

void EmberGame::updateWeapons(float dt) {
    const Vec2 at = hero_.center();
    const float power = might();
    orbit_ += dt * 3.2f;
    for (float& w : weaponWait_) w = std::max(0.0f, w - dt);

    // Wick Blade: a sweep toward whatever is closest.
    if (const int lv = level(Perk::Blade); lv > 0 && weaponWait_[0] <= 0.0f) {
        const float reach = (2.0f + 0.3f * lv) * (has(Relic::Flame) ? 1.4f : 1.0f);
        Vec2 target;
        if (nearestTarget(at, reach, false, target)) {
            const Vec2 aim = normalize(target - at);
            const float damage = (10.0f + 4.0f * (lv - 1)) * power;
            bool hit = false;
            for (Enemy& e : enemies_) {
                if (!e.alive) continue;
                const Vec2 d = e.position - at;
                if (length(d) - e.halfW() < reach && dot(normalize(d), aim) > 0.35f) {
                    damageFoe(e, damage, at);
                    hit = true;
                }
            }
            if (boss_.fighting() && boss_.gap(at) < reach) {
                damageBoss(damage);
                hit = true;
            }
            if (hit) gainCharge(0.04f);
            events_.add(Cue::Slash, at, std::atan2(aim.y, aim.x), {reach, 0.0f});
            weaponWait_[0] = cooldown(0.55f);
        }
    }

    // Ember Bolt.
    if (const int lv = level(Perk::Bolt); lv > 0 && weaponWait_[1] <= 0.0f) {
        Vec2 target;
        if (nearestTarget(at, 11.0f, true, target)) {
            const float damage = (8.0f + 3.0f * (lv - 1)) * power;
            const Vec2 aim = normalize(target - at);
            shoot(Shot::Bolt, at, aim * 17.0f, damage, false, 0.8f);
            if (lv >= 3) {  // a second one at an angle
                const Vec2 other{aim.x * 0.94f - aim.y * 0.34f, aim.x * 0.34f + aim.y * 0.94f};
                shoot(Shot::Bolt, at, other * 17.0f, damage, false, 0.8f);
            }
            events_.add(Cue::Shoot, at);
            weaponWait_[1] = cooldown(1.1f);
        }
    }

    // Fireflies.
    if (const int lv = level(Perk::Fireflies); lv > 0) {
        const int count = fireflyCount();
        const float damage = (5.0f + 1.5f * (lv - 1)) * power;
        for (int i = 0; i < count; ++i) {
            const Vec2 p = at + fromAngle(orbit_ + kTau * i / count) * kOrbitRadius;
            for (Enemy& e : enemies_) {
                if (e.alive && e.shield <= 0.0f && length(e.position - p) < e.halfW() + 0.35f) {
                    e.shield = cooldown(0.45f);
                    damageFoe(e, damage, at);
                    events_.sound(Sfx::EmberFirefly, p);
                }
            }
            if (boss_.fighting() && boss_.shield <= 0.0f &&
                boss_.gap(p) < 0.3f) {
                boss_.shield = cooldown(0.3f);
                events_.sound(Sfx::EmberFirefly, p);
                damageBoss(damage);
            }
        }
    }

    // Frost Pulse.
    if (const int lv = level(Perk::Frost); lv > 0 && weaponWait_[3] <= 0.0f) {
        const float radius = 3.2f + 0.5f * (lv - 1);
        Vec2 target;
        if (nearestTarget(at, radius, false, target)) {
            const float damage = (6.0f + 2.5f * (lv - 1)) * power;
            for (Enemy& e : enemies_) {
                if (e.alive && length(e.position - at) < radius + e.halfW()) {
                    e.slow = 2.5f;
                    damageFoe(e, damage, at);
                }
            }
            if (boss_.fighting() && boss_.gap(at) < radius) {
                boss_.slow = 1.5f;
                damageBoss(damage);
            }
            events_.add(Cue::Frost, at, radius);
            weaponWait_[3] = cooldown(3.4f);
        }
    }

    // Storm Spark: jumps from one foe to the next.
    if (const int lv = level(Perk::Chain); lv > 0 && weaponWait_[4] <= 0.0f) {
        const float damage = (9.0f + 3.0f * (lv - 1)) * power;
        uint64_t struck = 0;
        bool struckBoss = false;
        Vec2 from = at;
        float range = 8.0f;
        for (int jump = 0; jump < 1 + lv; ++jump) {
            int pick = -1;
            float best = range;
            for (int i = 0; i < kEnemies; ++i) {
                const Enemy& e = enemies_[i];
                if (!e.alive || (struck >> i) & 1u) continue;
                const float d = length(e.position - from);
                if (d < best && lineOfSight(from, e.position)) {
                    best = d;
                    pick = i;
                }
            }
            const bool boss = boss_.fighting() && !struckBoss &&
                              boss_.gap(from) < best;
            if (boss) {
                struckBoss = true;
                events_.add(Cue::Zap, from, 0.0f, boss_.middle());
                from = boss_.middle();
                damageBoss(damage);
            } else if (pick >= 0) {
                struck |= 1ull << pick;
                const Vec2 to = enemies_[pick].position;
                events_.add(Cue::Zap, from, 0.0f, to);
                damageFoe(enemies_[pick], damage, from);
                from = to;
            } else {
                break;
            }
            range = 5.0f;
            weaponWait_[4] = cooldown(2.2f);
        }
    }

    // Wax Bombs.
    if (const int lv = level(Perk::Bombs); lv > 0 && weaponWait_[5] <= 0.0f) {
        Vec2 target;
        if (nearestTarget(at, 10.0f, true, target)) {
            const float flight = 0.6f;
            const Vec2 d = target - at;
            const Vec2 velocity{d.x / flight, d.y / flight - 0.5f * 30.0f * flight};
            shoot(Shot::Bomb, at, velocity, (14.0f + 6.0f * (lv - 1)) * power, false, 1.4f);
            events_.add(Cue::Shoot, at, 1.0f);
            weaponWait_[5] = cooldown(2.5f);
        }
    }
}

// --- Projectiles ---------------------------------------------------------------

void EmberGame::updateProjectiles(float dt) {
    for (Projectile& p : projectiles_) {
        if (!p.alive || (p.hostile && hush_ > 0.0f)) continue;
        p.life -= dt;
        if (p.falls) p.velocity.y += 30.0f * dt;
        p.position = p.position + p.velocity * dt;

        auto blocked = [&](float x) {
            const Tile t = world_.at(floorInt(x), floorInt(p.position.y));
            return stops(t) || (p.falls && p.velocity.y > 0 && t == Tile::Platform && p.kind != Shot::Bomb);
        };
        bool wall = blocked(p.position.x);
        // An anvil meeting the side of something slides down it, so its fire lands on a floor.
        if (wall && p.kind == Shot::Anvil && !blocked(p.position.x - p.velocity.x * dt)) {
            p.position.x -= p.velocity.x * dt;
            p.velocity.x = 0.0f;
            wall = false;
        }
        bool hit = wall;

        if (p.hostile) {
            const Vec2 d = hero_.center() - p.position;
            if (std::fabs(d.x) < p.radius + 0.3f && std::fabs(d.y) < p.radius + 0.55f) {
                if (hero_.dashTime <= 0.0f) {
                    hurt(std::max(1, static_cast<int>(p.damage)), p.position);
                    hit = true;
                }
            }
        } else {
            for (Enemy& e : enemies_) {
                if (hit) break;
                if (e.alive && std::fabs(e.position.x - p.position.x) < e.halfW() + p.radius &&
                    std::fabs(e.position.y - p.position.y) < e.halfH() + p.radius) {
                    hit = true;
                    if (p.kind == Shot::Bolt) damageFoe(e, p.damage, p.position - p.velocity);
                }
            }
            if (!hit && boss_.fighting() &&
                boss_.gap(p.position) < p.radius) {
                hit = true;
                if (p.kind == Shot::Bolt) damageBoss(p.damage);
            }
        }

        if (!hit && p.life > 0.0f) continue;
        p.alive = false;
        switch (p.kind) {
            case Shot::Bomb:
                explode(p.position, 2.2f + 0.25f * level(Perk::Bombs), p.damage);
                break;
            case Shot::Seed:
                if (wall) {  // on the ground it hatches; against anything else it bursts
                    Hazard* h = p.velocity.y > 0.0f
                                    ? addHazard(HazardKind::Snap, {p.position.x, std::floor(p.position.y)}, 0.6f, 0.55f, 1.0f)
                                    : addHazard(HazardKind::Blast, p.position, 0.35f, 0.18f, 1.6f);
                    if (h) h->cry = Sfx::EmberPodBurst;
                }
                break;
            case Shot::Anvil:
                if (wall) {
                    const float floorY = std::floor(p.position.y);
                    addHazard(HazardKind::Pool, {p.position.x, floorY}, 0.25f, 3.2f, 1.3f);
                    events_.add(Cue::Explode, p.position, 1.3f);
                    events_.sound(Sfx::EmberSizzle, p.position);
                }
                break;
            case Shot::Spit:
                if (wall) events_.sound(Sfx::EmberSplat, p.position);
                break;
            default: break;
        }
    }
}

// --- Hazards ---------------------------------------------------------------------

void EmberGame::resetVents() {
    ventWait_.assign(world_.vents().size(), 0.0f);
    // Geysers beat out of step with one another.
    for (size_t i = 0; i < ventWait_.size(); ++i) {
        if (world_.vents()[i].kind == VentKind::Geyser) ventWait_[i] = 0.55f * static_cast<float>(i % 7);
    }
}

void EmberGame::updateVents(float dt) {
    if (hush_ > 0.0f || boss_.active()) return;
    const Vec2 feet = hero_.position;
    for (size_t i = 0; i < ventWait_.size(); ++i) {
        const Vent& v = world_.vents()[i];
        const float x = v.x + 0.5f, floor = v.y + 1.0f;
        const float dx = std::fabs(feet.x - x);
        if (dx > 18.0f || std::fabs(feet.y - floor) > 12.0f) continue;
        ventWait_[i] = std::max(0.0f, ventWait_[i] - dt);
        if (ventWait_[i] > 0.0f) continue;
        Hazard* h = nullptr;
        switch (v.kind) {
            case VentKind::Spore:
                if (dx < 2.2f && std::fabs(feet.y - floor) < 1.5f) {
                    h = addHazard(HazardKind::Spore, {x, v.y + 0.35f}, 0.85f, 0.4f, 1.15f);
                    if (h) h->cry = Sfx::EmberSplat;
                    ventWait_[i] = 3.6f;
                }
                break;
            case VentKind::Shard:
                if (dx < 1.3f && feet.y > v.y + 1.5f && feet.y < v.y + 8.0f) {
                    constexpr float kFall = 16.0f;
                    int drop = 1;
                    while (drop < 8 && world_.at(v.x, v.y + drop) == Tile::Air) ++drop;
                    h = addHazard(HazardKind::Shard, {x, v.y + 0.45f}, 0.6f, (drop - 0.45f) / kFall, 0.22f);
                    if (h) {
                        h->speed = kFall;
                        h->cry = Sfx::EmberFrost;
                    }
                    ventWait_[i] = 6.0f;
                }
                break;
            case VentKind::Geyser:
                h = addHazard(HazardKind::Geyser, {x, floor}, 0.9f, 0.8f, 0.35f);
                if (h && dx < 7.0f) h->cry = Sfx::EmberBombThrow;
                ventWait_[i] = 3.8f;
                break;
        }
    }
}

Hazard* EmberGame::addHazard(HazardKind kind, Vec2 at, float warn, float life, float size) {
    for (Hazard& h : hazards_) {
        if (h.alive) continue;
        h = Hazard{};
        h.alive = true;
        h.kind = kind;
        h.position = at;
        h.warn = warn;
        h.life = life;
        h.size = size;
        return &h;
    }
    return nullptr;
}

void EmberGame::updateHazards(float dt) {
    if (hush_ > 0.0f) return;
    constexpr float half = Hero::kWidth * 0.5f;
    for (Hazard& h : hazards_) {
        if (!h.alive) continue;
        const bool before = h.active();
        h.age += dt;
        if (h.age >= h.warn + h.life) {
            h.alive = false;
            if (h.kind == HazardKind::Snuff) liftSnuffer(h.position, h.size);
            continue;
        }
        if (h.kind == HazardKind::Snuff && h.age < h.warn - Hazard::kSnuffLock) {  // stalking
            const float step = 6.0f * dt;  // slower than the hero runs
            h.position.x += clampf(hero_.position.x - h.position.x, -step, step);
        }
        if (h.kind == HazardKind::Beam) {
            h.angle += h.speed * dt * (h.active() ? 1.0f : 0.15f);
            if (boss_.fighting()) h.position = boss_.position;
        }
        if (!h.active()) continue;
        if (!before && h.kind == HazardKind::Root) events_.add(Cue::Explode, h.position, 0.6f);
        if (!before && h.kind == HazardKind::Blast) events_.add(Cue::Explode, h.position, h.size);
        if (!before && h.cry != Sfx::Count) events_.sound(h.cry, h.position);
        if (h.kind == HazardKind::Vine || h.kind == HazardKind::Wave || h.kind == HazardKind::Smoke) {
            h.position.x += h.speed * dt;
        }
        if (h.kind == HazardKind::Shard) h.position.y += h.speed * dt;
        if (h.kind == HazardKind::Splinter && h.speed > 0.0f) {
            h.position = h.position + fromAngle(h.angle) * (h.speed * dt);
            if (stops(world_.at(floorInt(h.position.x), floorInt(h.position.y)))) stickSplinter(h);
        }
        if (h.kind == HazardKind::Cog) {
            h.position.x += h.speed * dt;
            if (stops(world_.at(floorInt(h.position.x + (h.speed > 0.0f ? h.size : -h.size)),
                                floorInt(h.position.y)))) {
                events_.add(Cue::Explode, h.position, 0.8f);
                if (h.angle < 0.5f) {
                    h.alive = false;
                    continue;
                }
                h.angle -= 1.0f;
                h.speed = -h.speed;
            }
        }

        const Vec2 feet = hero_.position, mid = hero_.center();
        const float head = feet.y - Hero::kHeight;
        const float dx = std::fabs(feet.x - h.position.x);
        bool hit = false;
        if (h.kind == HazardKind::Snuff) {
            const float landed = h.warn + Hazard::kSnuffFall;
            if (h.age - dt < landed && h.age >= landed) {
                events_.add(Cue::Slam, h.position, 1.0f);
                events_.sound(Sfx::EmberSlam, h.position);
            }
        }
        switch (h.kind) {
            case HazardKind::Geyser:
            case HazardKind::Root:
                hit = dx < h.size + half && feet.y > h.position.y - 3.0f && head < h.position.y;
                break;
            case HazardKind::Snap:  // only as it claps shut
                hit = h.age < h.warn + 0.18f && dx < h.size * 0.75f + half && feet.y > h.position.y - 1.2f &&
                      head < h.position.y;
                break;
            case HazardKind::Vine:
                hit = dx < h.size + half && feet.y > h.position.y - 0.3f && head < h.position.y + 0.3f;
                break;
            case HazardKind::Beam: {
                const Vec2 dir = fromAngle(h.angle);
                const float along = clampf(dot(mid - h.position, dir), 0.0f, h.size);
                hit = length(mid - (h.position + dir * along)) < 0.55f;
                break;
            }
            case HazardKind::Wave:
            case HazardKind::Smoke:
                hit = dx < h.size + half && feet.y > h.position.y - 1.1f && head < h.position.y;
                break;
            case HazardKind::Snuff: {  // only while it is coming down
                const float rim = h.position.y - h.lift();
                hit = h.age < h.warn + Hazard::kSnuffFall + 0.12f && dx < h.size + half &&
                      feet.y > rim - Hazard::kSnuffTall && head < rim;
                break;
            }
            case HazardKind::Lantern: {
                const Vec2 at = h.lantern();
                hit = std::fabs(feet.x - at.x) < 0.5f + half && feet.y > at.y - 0.55f && head < at.y + 0.55f;
                // At the bottom of each swing it is heard, and once the Snuffer
                // is badly hurt it spills fire there.
                const float now = std::cos(h.speed * (h.age - h.warn));
                const float was = std::cos(h.speed * std::max(0.0f, h.age - dt - h.warn));
                if (now * was < 0.0f) {
                    if (h.cry != Sfx::Count) events_.sound(h.cry, at);
                    if (boss_.active() && boss_.phase == 2) {
                        addHazard(HazardKind::Pool, {at.x, arenaFloor()}, 0.25f, 1.0f, 0.8f);
                    }
                }
                break;
            }
            case HazardKind::Arc: {
                const Vec2 dir = fromAngle(h.angle);
                const float along = clampf(dot(mid - h.position, dir), 0.0f, h.size);
                hit = length(mid - (h.position + dir * along)) < 0.55f;
                break;
            }
            case HazardKind::Rend: {
                const Vec2 along = fromAngle(h.angle), across{-along.y, along.x};
                const float wide = std::fabs(across.x) * half + std::fabs(across.y) * Hero::kHeight * 0.5f;
                const float u = dot(mid - h.position, along) / h.size;
                hit = h.age < h.warn + Hazard::kRendBite && std::fabs(u) < 1.0f &&
                      std::fabs(dot(mid - h.position, across) - h.bow(u)) < wide + 0.08f;
                break;
            }
            case HazardKind::Cog:
                hit = length({std::max(dx - half, 0.0f),
                              std::max(std::fabs(mid.y - h.position.y) - Hero::kHeight * 0.5f, 0.0f)}) <
                      h.size * 0.85f;
                break;
            case HazardKind::Breath: {
                const Vec2 along = h.breathTip() - h.position;
                for (const float up : {0.3f, 1.0f}) {
                    const Vec2 p{feet.x, feet.y - up};
                    const float u = saturate(dot(p - h.position, along) / dot(along, along));
                    hit = hit || length(p - (h.position + along * u)) < h.size;
                }
                break;
            }
            case HazardKind::Splinter: {  // only in flight
                if (h.speed <= 0.0f) break;
                const Vec2 back = fromAngle(h.angle) * -h.size;
                for (const float up : {0.25f, 0.65f, 1.05f}) {
                    const Vec2 p{feet.x, feet.y - up};
                    const float u = saturate(dot(p - h.position, back) / dot(back, back));
                    hit = hit || length(p - (h.position + back * u)) < 0.42f;
                }
                break;
            }
            case HazardKind::Spire:  // speed is its height
                hit = dx < h.size + half * 0.5f && feet.y > h.position.y - h.speed && head < h.position.y;
                break;
            case HazardKind::Pool:
                hit = dx < h.size && feet.y > h.position.y - 0.35f && feet.y < h.position.y + 0.2f;
                break;
            case HazardKind::Shard:
                hit = dx < h.size + half && feet.y > h.position.y - 0.3f && head < h.position.y + 0.5f;
                break;
            case HazardKind::Spore:
            case HazardKind::Blast:
            case HazardKind::Maw:
                hit = length(mid - h.position) < h.size + 0.3f;
                break;
        }
        const bool heavy = h.kind == HazardKind::Snuff || h.kind == HazardKind::Maw ||
                           (h.kind == HazardKind::Blast && boss_.active() && boss_.index >= 2);
        if (hit) hurt(heavy ? 2 : 1, {h.position.x, mid.y});
    }
}

// A splinter has struck rock. The Warden's own talons, once it is hurt, seed
// more crystal to either side of where they land.
void EmberGame::stickSplinter(Hazard& h) {
    const bool talon = h.size >= Hazard::kTalon;
    h.speed = 0.0f;
    h.life = h.age - h.warn + Hazard::kStuck;
    events_.add(Cue::Explode, h.position, 0.4f);
    if (h.cry != Sfx::Count || talon) events_.sound(Sfx::EmberCrystalHit, h.position);
    if (!talon || !boss_.fighting() || boss_.phase == 0) return;
    for (const float way : {-1.0f, 1.0f}) {
        if (Hazard* s = addHazard(HazardKind::Spire, {h.position.x + way * 1.1f, arenaFloor()}, 0.45f, 0.4f, 0.4f)) {
            s->speed = 1.3f;
        }
    }
}

// The great snuffer rises again and lets its smoke out along the floor.
void EmberGame::liftSnuffer(Vec2 at, float size) {
    for (const float way : {-1.0f, 1.0f}) {
        if (Hazard* h = addHazard(HazardKind::Smoke, {at.x + way * size, at.y}, 0.35f, 1.5f, 0.6f)) {
            h->speed = way * (8.0f + static_cast<float>(boss_.phase));
            if (way < 0.0f) h->cry = Sfx::EmberTide;
        }
    }
}

// --- Pickups -----------------------------------------------------------------

void EmberGame::gainCharge(float pips) {
    charge_ = std::min(static_cast<float>(kPips),
                       charge_ + pips * (1.0f + 0.25f * level(Perk::Kindle)) * (has(Relic::Ember) ? 1.6f : 1.0f));
}

void EmberGame::drop(Vec2 at, int glim, bool heart) {
    if (has(Relic::Greed)) glim += glim / 2;
    // A few motes rather than one, so a kill feels like something.
    const int motes = std::max(1, std::min(glim / 3, 4));
    for (int i = 0; i < motes + (heart ? 1 : 0); ++i) {
        const bool isHeart = i == motes;
        const int value = isHeart ? 1 : glim / motes + (i == 0 ? glim % motes : 0);
        Pickup* slot = nullptr;
        for (Pickup& p : pickups_) {
            if (!p.alive) { slot = &p; break; }
        }
        if (!slot) {
            if (!isHeart) {
                glim_ += value;
            }
            continue;
        }
        *slot = Pickup{};
        slot->alive = true;
        slot->heart = isHeart;
        slot->value = value;
        slot->position = at;
        slot->velocity = {rng_.range(-4.0f, 4.0f), rng_.range(-9.0f, -4.0f)};
    }
}

void EmberGame::updatePickups(float dt) {
    const Vec2 target = hero_.center();
    const float pull = 3.0f + 2.5f * level(Perk::Magnet);
    for (Pickup& p : pickups_) {
        if (!p.alive) continue;
        p.age += dt;
        const Vec2 d = target - p.position;
        const float distance = length(d);
        if (!dead() && p.age > 0.35f && (distance < pull || p.age > 6.0f)) {
            p.velocity = normalize(d) * std::min(8.0f + p.age * 10.0f, 24.0f);
            p.position = p.position + p.velocity * dt;
            if (distance < 0.7f) {
                p.alive = false;
                if (p.heart) {
                    hero_.hp = std::min(maxHp(), hero_.hp + 1);
                    events_.add(Cue::Heal, target, 1.0f);
                } else {
                    glim_ += p.value;
                    events_.add(Cue::Glim, p.position, static_cast<float>(p.value));
                }
            }
            continue;
        }
        p.velocity.y = std::min(p.velocity.y + 30.0f * dt, 14.0f);
        const Vec2 next = p.position + p.velocity * dt;
        const Tile t = world_.at(floorInt(next.x), floorInt(next.y + 0.2f));
        if (stops(t) || (t == Tile::Platform && p.velocity.y > 0)) {
            p.velocity = {p.velocity.x * 0.5f, p.velocity.y > 3.0f ? -p.velocity.y * 0.4f : 0.0f};
        } else {
            p.position = next;
        }
    }
}
