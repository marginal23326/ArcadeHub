// The four guardians. Each takes turns through a short list of attacks, with a
// breather between them in which it can be reached.

#include <algorithm>
#include <cmath>

#include "games/emberdeep/ember_game.h"

namespace {

// The later ones are met by a far stronger hero, so they last much longer.
constexpr float kBossHp[World::kBosses] = {1000.0f, 2600.0f, 7000.0f, 12000.0f};
constexpr float kBossRadius[World::kBosses] = {1.6f, 1.35f, 1.8f, 1.6f};

// Boss states shared by all four.
constexpr int kIntro = 0, kRest = 1, kAct = 2;

}  // namespace

float EmberGame::arenaFloor() const {
    return static_cast<float>(world_.boss(boss_.index).y + World::kArenaH - 2);
}

void EmberGame::checkBossRooms() {
    if (boss_.active()) return;
    const Vec2 feet = hero_.position;
    for (int i = 0; i < World::kBosses; ++i) {
        if (bossDown(i)) continue;
        const BossRoom& room = world_.boss(i);
        if (feet.x < room.x + 1 || feet.x > room.x + World::kArenaW - 1 || feet.y < room.y + 1 ||
            feet.y > room.y + World::kArenaH - 1) {
            continue;
        }
        const bool inside = room.side > 0   ? feet.x < room.sealedX
                            : room.side < 0 ? feet.x > room.sealedX + 1
                                            : feet.y > room.y + 5;
        if (inside) {
            startBoss(i);
            return;
        }
    }
}

void EmberGame::startBoss(int index) {
    const BossRoom& room = world_.boss(index);
    for (int tile : room.door) world_.setIndex(tile, Tile::Door);
    for (Enemy& e : enemies_) e.alive = false;
    for (bool& a : active_) a = false;

    boss_ = Boss{};
    boss_.index = index;
    boss_.hp = boss_.maxHp = kBossHp[index];
    boss_.radius = kBossRadius[index];
    boss_.state = kIntro;
    boss_.timer = 1.8f;
    // It appears at the far side of the room from the door.
    const float side = room.side > 0 ? 8.0f : room.side < 0 ? World::kArenaW - 8.0f : World::kArenaW * 0.5f;
    const float height = index == 1 || index == 3 ? 6.0f : boss_.radius;
    boss_.position = boss_.anchor = {room.x + side, arenaFloor() - height};
    events_.add(Cue::BossStart, boss_.position, static_cast<float>(index));
}

void EmberGame::resetBoss() {
    if (boss_.active()) {
        const BossRoom& room = world_.boss(boss_.index);
        for (int tile : room.door) world_.setIndex(tile, Tile::Air);
    }
    boss_ = Boss{};
}

namespace {

struct Body {
    float lift, halfW, halfH, round;  // in radii; lift moves the middle up
};
constexpr Body kBody[World::kBosses] = {
    {0.0f, 1.25f, 1.0f, 0.7f},    // the Matron's bloom
    {0.0f, 0.9f, 1.18f, 0.55f},   // the Warden's gem
    {0.0f, 1.5f, 1.0f, 0.45f},    // the Colossus, shoulders to fists
    {0.25f, 1.05f, 1.2f, 0.75f},  // the Snuffer's bell and shroud
};

}  // namespace

Vec2 Boss::middle() const { return {position.x, position.y - kBody[index].lift * radius}; }

Vec2 Boss::half() const { return {kBody[index].halfW * radius, kBody[index].halfH * radius}; }

float Boss::gap(Vec2 p, Vec2 reach) const {
    const float round = kBody[index].round * radius;
    const Vec2 d = p - middle(), core = half() + reach - Vec2{round, round};
    return length({std::max(std::fabs(d.x) - core.x, 0.0f), std::max(std::fabs(d.y) - core.y, 0.0f)}) - round;
}

void EmberGame::fellBoss() {
    const int index = boss_.index;
    boss_.hp = 0.0f;
    boss_.fall = 0.001f;
    boss_.state = kRest;
    boss_.timer = boss_.flash = boss_.slow = 0.0f;
    boss_.decoyCount = 0;
    // What it guarded is the hero's from this moment, so quitting during the show
    // loses nothing. The last one only counts when the run ends with it.
    if (index != World::kBosses - 1) {
        bosses_ |= 1u << index;
        ++pending_;
        if (index == 0) abilities_ |= kWings;
        if (index == 1) abilities_ |= kClaws;
    }
    hero_.hp = maxHp();
    hush_ = 0.0f;
    for (Projectile& p : projectiles_) p.alive = false;
    for (Hazard& h : hazards_) h.alive = false;
    events_.add(Cue::BossDown, boss_.position, static_cast<float>(index));
}

void EmberGame::updateFall(float dt) {
    const float before = boss_.fall;
    boss_.fall += dt;
    const int index = boss_.index;
    if (index == 0 || index == 2) {  // the heavy ones drop to the floor
        boss_.position.y = approach(boss_.position.y, arenaFloor() - boss_.radius, 8.0f, dt);
    }
    if (boss_.fall < Boss::kBurst) {  // small blasts all over it, quickening
        boss_.timer -= dt;
        if (boss_.timer <= 0.0f) {
            boss_.timer = lerp(0.3f, 0.1f, boss_.fall / Boss::kBurst);
            const float x = rng_.range(-boss_.radius, boss_.radius);
            const Vec2 at = boss_.position + Vec2{x, rng_.range(-boss_.radius, boss_.radius)};
            events_.add(Cue::Explode, at, 0.7f);
            events_.sound(Sfx::EmberExplosion, at);
        }
    } else if (before < Boss::kBurst) {
        events_.add(Cue::BossBurst, boss_.position, static_cast<float>(index));
        for (int i = 0; i < 12; ++i) {
            const float x = rng_.range(-1.0f, 1.0f);
            drop(boss_.position + Vec2{x, rng_.range(-1.0f, 0.5f)}, 8 * (index + 1), false);
        }
        // These seek the hero out after a moment, not after the usual wait.
        for (Pickup& p : pickups_) p.age = 5.5f;
    }
    if (boss_.fall >= Boss::kGone) finishBoss();
}

void EmberGame::finishBoss() {
    const int index = boss_.index;
    const Vec2 at = boss_.position;
    resetBoss();
    if (index == World::kBosses - 1) {
        bosses_ |= 1u << index;
        won_ = true;
        events_.add(Cue::Victory, at);
    } else if (index < 2) {
        events_.add(Cue::Ability, at, index == 0 ? kWings : kClaws);
    }
}

void EmberGame::damageBoss(float damage) {
    // A hero who fell this frame takes no guardian down with them.
    if (!boss_.fighting() || boss_.state == kIntro || dead()) return;
    boss_.hp -= damage;
    boss_.flash = 0.1f;
    gainCharge(damage / boss_.maxHp * 6.0f);
    events_.add(Cue::Hit, boss_.position, 1.0f);
    if (boss_.hp <= 0.0f) fellBoss();
}

void EmberGame::updateBoss(float dt) {
    if (!boss_.active()) return;
    if (boss_.beaten()) {
        updateFall(dt);
        return;
    }
    boss_.flash = std::max(0.0f, boss_.flash - dt);
    boss_.shield = std::max(0.0f, boss_.shield - dt);
    boss_.slow = std::max(0.0f, boss_.slow - dt);
    if (hush_ > 0.0f) return;
    const float pace = boss_.slow > 0.0f ? 0.7f : 1.0f;
    boss_.timer -= dt * pace;
    const float health = boss_.hp / boss_.maxHp;
    boss_.phase = health < 0.33f ? 2 : health < 0.66f ? 1 : 0;

    if (boss_.state == kIntro) {
        if (boss_.timer <= 0.0f) {
            boss_.state = kRest;
            boss_.timer = 0.4f;
        }
        return;
    }
    switch (boss_.index) {
        case 0: bossBramble(dt * pace); break;
        case 1: bossPrism(dt * pace); break;
        case 2: bossForge(dt * pace); break;
        default: bossSnuffer(dt * pace); break;
    }

    const BossRoom& room = world_.boss(boss_.index);
    boss_.position.x = clampf(boss_.position.x, room.x + 1 + boss_.half().x,
                              room.x + World::kArenaW - 1 - boss_.half().x);

    if (boss_.gap(hero_.center(), {0.15f, 0.45f}) <= 0.0f) {  // a little kind to the hero
        hurt(boss_.index >= 2 ? 2 : 1, boss_.position);  // the big two hit hard
    }
}

// --- Bramble Matron: roots, seed pods, and vines across the room ---------------

void EmberGame::bossBramble(float dt) {
    Boss& b = boss_;
    const BossRoom& room = world_.boss(b.index);
    const float floor = arenaFloor();
    const float toward = hero_.position.x > b.position.x ? 1.0f : -1.0f;

    if (b.state == kRest) {
        // Creeps after the hero.
        if (std::fabs(hero_.position.x - b.position.x) > 4.0f) b.position.x += toward * 2.0f * dt;
        b.position.y = floor - b.radius;
        if (b.timer <= 0.0f) {
            b.state = kAct;
            b.pattern = (b.pattern + 1) % 3;
            b.step = 0;
            b.timer = 0.0f;
        }
        return;
    }
    if (b.timer > 0.0f) return;
    const float rest = 2.0f - 0.35f * b.phase;

    if (b.pattern == 1) {  // roots march out toward the hero
        if (b.step == 0) b.anchor = {toward, 0.0f};
        const float reach = 2.6f + b.step * 2.3f;
        auto root = [&](float way) {
            const float x = b.position.x + way * b.anchor.x * reach;
            if (x <= room.x + 1.5f || x >= room.x + World::kArenaW - 1.5f) return false;
            Hazard* h = addHazard(HazardKind::Root, {x, floor}, 0.98f, 0.45f, 0.7f);
            if (h) h->cry = Sfx::EmberRoot;
            return h != nullptr;
        };
        const bool front = root(1.0f);
        const bool back = b.phase > 0 && root(-1.0f);  // and behind, once it is hurt
        if ((front || back) && b.step % 3 == 0) {
            events_.sound(Sfx::EmberRumble, {b.position.x, floor});
        }
        b.timer = 0.2f;
        if (++b.step >= 11) {
            b.state = kRest;
            b.timer = rest;
        }
    } else if (b.pattern == 2) {  // seed pods, lobbed where the hero stands
        const float flight = 1.0f;
        const Vec2 from{b.position.x, b.position.y - b.radius};
        const float aim = hero_.position.x + (b.step == 0 ? 0.0f : rng_.range(-5.0f, 5.0f));
        const Vec2 velocity{(aim - from.x) / flight, (floor - 0.3f - from.y) / flight - 15.0f * flight};
        shoot(Shot::Seed, from, velocity, 0.0f, true, 3.0f);
        events_.sound(Sfx::EmberPod, from);
        b.timer = 0.22f;
        if (++b.step >= 4 + b.phase * 2) {
            b.state = kRest;
            b.timer = rest + 0.4f;
        }
    } else {  // a vine whips across: low to jump, high to stay under
        const bool low = b.step % 2 == 0;
        const float from = rng_.chance(0.5f) ? 1.0f : -1.0f;
        const float x = from > 0 ? room.x + 2.0f : room.x + World::kArenaW - 2.0f;
        // A ledge is no hiding place: it comes for a hero perched on one.
        const bool perched = hero_.grounded && hero_.position.y < floor - 2.0f;
        const float y = perched ? hero_.center().y : floor - (low ? 0.6f : 2.4f);
        Hazard* vine = addHazard(HazardKind::Vine, {x, y}, 1.05f, 28.0f / (12.0f + 2.0f * b.phase), 1.4f);
        if (vine) {
            vine->speed = from * (12.0f + 2.0f * b.phase);
            vine->cry = Sfx::EmberWhip;
        }
        events_.sound(Sfx::EmberWhipWarn, {x, y});
        b.timer = 1.5f;
        if (++b.step >= 2 + b.phase) {
            b.state = kRest;
            b.timer = rest + 0.8f;
        }
    }
}

// --- Prism Warden: turning beams, falling crystal, mirror images ----------------

void EmberGame::bossPrism(float dt) {
    Boss& b = boss_;
    const BossRoom& room = world_.boss(b.index);
    const float floor = arenaFloor();
    const float middle = room.x + World::kArenaW * 0.5f;

    auto glide = [&](Vec2 goal, float rate) {
        b.position.x = approach(b.position.x, goal.x, rate, dt);
        b.position.y = approach(b.position.y, goal.y, rate, dt);
    };

    if (b.state == kRest) {
        // Sinks low to gather itself: the moment to strike.
        glide(b.anchor, 2.5f);
        if (b.timer <= 0.0f) {
            b.state = kAct;
            b.pattern = (b.pattern + 1) % 4;
            b.step = 0;
            b.timer = 0.0f;
            b.decoyCount = 0;
        }
        return;
    }

    auto finish = [&](float rest) {
        b.state = kRest;
        b.timer = rest - 0.25f * b.phase;
        b.anchor = {clampf(hero_.position.x + (rng_.chance(0.5f) ? 4.0f : -4.0f), room.x + 4.0f,
                           room.x + World::kArenaW - 4.0f),
                    floor - 2.6f};
        b.decoyCount = 0;
    };

    if (b.pattern == 1) {  // lighthouse
        glide({middle, floor - 6.5f}, 3.5f);
        if (b.step == 0 && b.timer <= 0.0f) {
            b.step = 1;
            b.timer = 0.9f;
        } else if (b.step == 1 && b.timer <= 0.0f) {
            const int beams = 2 + (b.phase > 1 ? 1 : 0);
            const float turn = (rng_.chance(0.5f) ? 1.0f : -1.0f) * (0.6f + 0.1f * b.phase);
            const float start = rng_.range(0.0f, kTau);
            for (int i = 0; i < beams; ++i) {
                if (Hazard* h = addHazard(HazardKind::Beam, b.position, 1.0f, 4.0f, 30.0f)) {
                    h->angle = start + kTau * i / beams;
                    h->speed = turn;
                    if (i == 0) h->cry = Sfx::EmberBeam;
                }
            }
            events_.sound(Sfx::EmberBeamCharge, b.position);
            b.step = 2;
            b.timer = 5.0f;
        } else if (b.step == 2 && b.timer <= 0.0f) {
            finish(2.4f);
        }
    } else if (b.pattern == 2) {  // crystal rain
        glide({middle, floor - 9.0f}, 2.0f);
        if (b.timer > 0.0f) return;
        const float x = b.step % 3 == 0 ? hero_.position.x
                                        : rng_.range(room.x + 2.0f, room.x + World::kArenaW - 2.0f);
        if (Hazard* h = addHazard(HazardKind::Blast, {x, floor - 0.3f}, 1.0f, 0.16f, 0.9f)) {
            h->angle = 1.0f;  // drawn as a falling crystal
            h->cry = Sfx::EmberCrystalHit;
        }
        events_.sound(Sfx::EmberCrystalWarn, {x, floor});
        b.timer = 0.17f - 0.02f * b.phase;
        if (++b.step >= 18 + 6 * b.phase) finish(2.6f);
    } else if (b.pattern == 3) {  // mirror images, all of them shooting
        const float spread = 8.0f;
        if (b.step == 0) {
            const int real = rng_.below(3);
            int d = 0;
            for (int i = 0; i < 3; ++i) {
                const Vec2 p{middle + (i - 1) * spread, floor - (i == 1 ? 7.0f : 5.0f)};
                if (i == real) b.anchor = p;
                else b.decoys[d++] = p;
            }
            b.decoyCount = 2;
            b.step = 1;
            b.timer = 0.9f;
            events_.sound(Sfx::EmberMirror, b.position);
        }
        glide(b.anchor, 5.0f);
        if (b.timer <= 0.0f) {
            const Vec2 from[3] = {b.position, b.decoys[0], b.decoys[1]};
            const Vec2 aimed = hero_.center();
            const Vec2 origin = from[b.step % 3];
            const Vec2 aim = normalize(aimed - origin);
            for (int k = -b.phase / 2; k <= b.phase / 2; ++k) {
                const float a = std::atan2(aim.y, aim.x) + k * 0.28f;
                shoot(Shot::Shard, origin, fromAngle(a) * 10.0f, 0.0f, true, 3.0f);
            }
            events_.sound(Sfx::EmberShard, origin);
            b.timer = 0.45f - 0.05f * b.phase;
            if (++b.step >= 10 + 3 * b.phase) finish(2.2f);
        }
    } else {  // a low sweep across the floor
        const float far = hero_.position.x < middle ? room.x + 3.0f : room.x + World::kArenaW - 3.0f;
        const float near = room.x + World::kArenaW - (far - room.x);
        if (b.step == 0) {
            b.anchor = {near, floor - 1.5f};
            b.velocity = {far, 0.0f};
            b.step = 1;
            b.timer = 0.9f;
            events_.sound(Sfx::EmberSweep, b.anchor);
        } else if (b.step == 1) {
            glide(b.anchor, 4.0f);
            if (b.timer <= 0.0f) b.step = 2;
        } else {
            const float dir = b.velocity.x > b.position.x ? 1.0f : -1.0f;
            b.position.x += dir * (11.0f + 2.0f * b.phase) * dt;
            b.position.y = floor - 1.5f;
            if ((dir > 0 && b.position.x >= b.velocity.x) || (dir < 0 && b.position.x <= b.velocity.x)) {
                finish(1.8f);
            }
        }
    }
}

// --- Forge Colossus: quakes, molten anvils, and a magnet ------------------------

void EmberGame::bossForge(float dt) {
    Boss& b = boss_;
    const float floor = arenaFloor();
    const float ground = floor - b.radius;
    const float toward = hero_.position.x > b.position.x ? 1.0f : -1.0f;

    if (b.state == kRest) {
        if (std::fabs(hero_.position.x - b.position.x) > 3.5f) {
            b.position.x += toward * (2.4f + 0.6f * b.phase) * dt;
        }
        b.position.y = ground;
        if (b.timer <= 0.0f) {
            b.state = kAct;
            b.pattern = (b.pattern + 1) % 3;
            b.step = 0;
            b.timer = 0.0f;
        }
        return;
    }
    auto finish = [&](float rest) {
        b.state = kRest;
        b.timer = rest * 0.7f - 0.3f * b.phase;
    };

    if (b.pattern == 1) {  // leap and quake
        if (b.step % 2 == 0) {
            if (b.timer > 0.0f) return;
            b.velocity = {clampf((hero_.position.x - b.position.x) / 1.0f, -9.0f, 9.0f), -19.0f};
            b.anchor = {hero_.position.x, floor};
            events_.sound(Sfx::EmberLeap, b.position);
            ++b.step;
        } else {
            b.velocity.y += 40.0f * dt;
            b.position = b.position + b.velocity * dt;
            if (b.position.y >= ground && b.velocity.y > 0.0f) {
                b.position.y = ground;
                for (float dir : {-1.0f, 1.0f}) {
                    if (Hazard* h = addHazard(HazardKind::Wave, {b.position.x + dir * b.half().x, floor},
                                              0.05f, 1.6f, 0.6f)) {
                        h->speed = dir * (9.0f + 1.0f * b.phase);
                    }
                }
                events_.add(Cue::Slam, {b.position.x, floor}, 1.0f);
                events_.sound(Sfx::EmberQuake, {b.position.x, floor});
                events_.sound(Sfx::EmberFireWave, {b.position.x, floor});
                b.timer = 0.6f;
                if (++b.step >= 2 * (2 + b.phase / 2)) finish(2.2f);
            }
        }
    } else if (b.pattern == 2) {  // molten anvils that leave burning ground
        if (b.timer > 0.0f) return;
        const float flight = 1.15f;
        const Vec2 from{b.position.x, b.position.y - b.radius};
        const float aim = hero_.position.x + (b.step % 2 == 0 ? 0.0f : rng_.range(-6.0f, 6.0f));
        const Vec2 velocity{(aim - from.x) / flight, (floor - 0.5f - from.y) / flight - 15.0f * flight};
        shoot(Shot::Anvil, from, velocity, 0.0f, true, 3.0f);
        events_.sound(Sfx::EmberAnvil, from);
        b.timer = 0.42f;
        if (++b.step >= 4 + b.phase) finish(2.4f);
    } else {  // the magnet draws the hero in, then it bursts
        if (b.step == 0) {
            b.step = 1;
            b.timer = 1.7f;
            if (Hazard* h = addHazard(HazardKind::Blast, b.position, 1.7f, 0.2f, 4.2f + 0.3f * b.phase)) {
                h->cry = Sfx::EmberMagnetBurst;
            }
            events_.sound(Sfx::EmberMagnet, b.position);
        } else if (b.timer > 0.0f) {
            // Drags, but a walking hero can still pull away.
            const float reach = (3.6f + 0.6f * b.phase) * dt;
            const float nx = hero_.position.x + clampf(b.position.x - hero_.position.x, -reach, reach);
            constexpr float half = Hero::kWidth * 0.5f;
            if (hero_.dashTime <= 0.0f &&
                !boxBlocked(nx - half, hero_.position.y - Hero::kHeight, nx + half, hero_.position.y)) {
                hero_.position.x = nx;
            }
        } else {
            finish(2.6f);
        }
    }
}

// --- The Snuffer: a bit of everything, in the dark ------------------------------

void EmberGame::bossSnuffer(float dt) {
    Boss& b = boss_;
    const BossRoom& room = world_.boss(b.index);
    const float floor = arenaFloor();
    const float middle = room.x + World::kArenaW * 0.5f;

    auto glide = [&](Vec2 goal, float rate) {
        b.position.x = approach(b.position.x, goal.x, rate, dt);
        b.position.y = approach(b.position.y, goal.y, rate, dt);
    };

    if (b.state == kRest) {
        glide(b.anchor, 2.5f);
        if (b.timer <= 0.0f) {
            b.state = kAct;
            b.pattern = (b.pattern + 1) % 4;
            b.step = 0;
            b.timer = 0.0f;
        }
        return;
    }
    auto finish = [&](float rest) {
        b.state = kRest;
        b.timer = rest * 0.75f - 0.3f * b.phase;
        b.anchor = {clampf(hero_.position.x + (rng_.chance(0.5f) ? 3.5f : -3.5f), room.x + 4.0f,
                           room.x + World::kArenaW - 4.0f),
                    floor - 2.4f};
    };

    if (b.pattern == 1) {  // hungry orbs
        glide({middle, floor - 8.0f}, 2.5f);
        if (b.timer > 0.0f) return;
        const float a = -kPi * 0.5f + (b.step - 2) * 0.7f;
        shoot(Shot::Orb, b.position + fromAngle(a) * 2.0f, fromAngle(a) * 6.0f, 0.0f, true, 5.0f);
        events_.sound(Sfx::EmberOrb, b.position);
        b.timer = 0.3f;
        if (++b.step >= 4 + 2 * b.phase) finish(3.0f);
    } else if (b.pattern == 2) {  // spokes of dark
        glide({middle, floor - 6.5f}, 3.0f);
        if (b.step == 0) {
            b.step = 1;
            b.timer = 0.8f;
        } else if (b.step == 1 && b.timer <= 0.0f) {
            const int beams = 2 + b.phase / 2 + (b.phase > 0 ? 1 : 0);
            const float turn = (rng_.chance(0.5f) ? 1.0f : -1.0f) * (0.55f + 0.08f * b.phase);
            const float start = rng_.range(0.0f, kTau);
            for (int i = 0; i < beams; ++i) {
                if (Hazard* h = addHazard(HazardKind::Beam, b.position, 1.1f, 4.0f, 30.0f)) {
                    h->angle = start + kTau * i / beams;
                    h->speed = turn;
                    if (i == 0) h->cry = Sfx::EmberDarkBeam;
                }
            }
            events_.sound(Sfx::EmberShadowWarn, b.position);
            b.step = 2;
            b.timer = 5.1f;
        } else if (b.step == 2 && b.timer <= 0.0f) {
            finish(2.6f);
        }
    } else if (b.pattern == 3) {  // shadow spikes chase, then tides from both walls
        glide({middle, floor - 8.0f}, 2.0f);
        if (b.timer > 0.0f) return;
        const int spikes = 6 + 2 * b.phase;
        if (b.step < spikes) {
            if (Hazard* h = addHazard(HazardKind::Root, {hero_.position.x, floor}, 0.7f, 0.4f, 0.75f)) {
                h->cry = Sfx::EmberShadowSpike;
            }
            events_.sound(Sfx::EmberShadowWarn, {hero_.position.x, floor});
            b.timer = 0.42f - 0.05f * b.phase;
        } else {
            const bool left = (b.step - spikes) % 2 == 0;
            const float x = left ? room.x + 2.0f : room.x + World::kArenaW - 2.0f;
            if (Hazard* h = addHazard(HazardKind::Wave, {x, floor}, 0.8f, 3.0f, 0.6f)) {
                h->speed = left ? 10.0f : -10.0f;
            }
            events_.sound(Sfx::EmberTide, {x, floor});
            b.timer = 1.1f;
        }
        if (++b.step >= spikes + 1 + b.phase) finish(3.2f);
    } else {  // it falls on the hero and bursts
        if (b.step == 0) {
            b.anchor = {hero_.position.x, floor - 8.0f};
            b.step = 1;
            b.timer = 0.9f;
        } else if (b.step == 1) {
            b.anchor.x = approach(b.anchor.x, hero_.position.x, 5.0f, dt);
            glide(b.anchor, 6.0f);
            if (b.timer <= 0.0f) {
                b.step = 2;
                b.timer = 0.35f;
                events_.sound(Sfx::EmberPlummet, b.position);
            }
        } else if (b.step == 2) {
            if (b.timer > 0.0f) return;
            b.position.y += 26.0f * dt;
            if (b.position.y >= floor - b.radius) {
                b.position.y = floor - b.radius;
                if (Hazard* h = addHazard(HazardKind::Blast, b.position, 0.45f, 0.2f, 3.6f)) {
                    h->cry = Sfx::EmberVoidBurst;
                }
                events_.add(Cue::Slam, {b.position.x, floor}, 1.0f);
                events_.sound(Sfx::EmberSlam, {b.position.x, floor});
                b.step = 3;
                b.timer = 0.8f;
            }
        } else if (b.timer <= 0.0f) {
            b.state = kRest;  // stays grounded a while
            b.timer = 2.2f - 0.3f * b.phase;
            b.anchor = b.position;
        }
    }
}
