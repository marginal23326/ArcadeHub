// The guardians and the Snuffer. Each takes turns through a short list of attacks, with a
// breather between them in which it can be reached.

#include <algorithm>
#include <cmath>

#include "games/emberdeep/ember_game.h"

namespace {

// The later ones are met by a far stronger hero, so they last much longer.
constexpr float kBossHp[World::kBosses] = {1200.0f, 3400.0f, 9100.0f, 15600.0f, 3100.0f};
constexpr float kBossRadius[World::kBosses] = {1.9f, 1.35f, 1.95f, 1.6f, 1.4f};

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
    // Guardians can be met in any order: each one the hero has already bested
    // makes the next a little sturdier.
    boss_.hp = boss_.maxHp = kBossHp[index] * (index == World::kFinalBoss ? 1.0f : 1.0f + 0.25f * embers());
    boss_.radius = kBossRadius[index];
    boss_.state = kIntro;
    boss_.timer = 1.8f;
    // It appears at the far side of the room from the door.
    const float side = room.side > 0 ? 8.0f : room.side < 0 ? World::kArenaW - 8.0f : World::kArenaW * 0.5f;
    const float height = index == 1 || index >= 3 ? 6.0f : boss_.radius;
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
    {0.15f, 1.25f, 1.15f, 0.7f},  // the Matron's head and rib cage
    {-0.08f, 1.25f, 1.33f, 0.6f},  // the Warden's husk; hands, crown and cocoon are for show
    {0.0f, 1.5f, 1.0f, 0.45f},    // the Colossus, shoulders to fists
    {0.25f, 1.05f, 1.2f, 0.75f},  // the Snuffer's bell and shroud
    {0.0f, 1.05f, 0.95f, 0.75f},  // the Moth's body; its wings are for show
};

}  // namespace

Vec2 Boss::middle() const { return {position.x, position.y - kBody[index].lift * radius}; }

float Boss::lunge() const {
    if (index != 0 || state != kAct || pattern != 3 || beaten()) return 0.0f;
    switch (step % 5) {
        case 2: {
            const float left = clampf(timer / kLungeOut, 0.0f, 1.0f);
            return 1.0f - left * left * left;
        }
        case 3: return 1.0f;
        case 4: {
            const float left = clampf(timer / kLungeBack, 0.0f, 1.0f);
            return left * left * (3.0f - 2.0f * left);
        }
        default: return 0.0f;
    }
}

Vec2 Boss::lungeHead() const {
    const Vec2 home{position.x, position.y - kNeck * radius};
    return home + (anchor - home) * lunge();
}

Vec2 Boss::half() const {
    const float wider = index == 1 ? 0.4f * gape : 0.0f;  // the Warden's husk splits open
    return {(kBody[index].halfW + wider) * radius, kBody[index].halfH * radius};
}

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
    boss_.dark = 0.0f;
    // What it guarded is the hero's from this moment, so quitting during the show
    // loses nothing. The last one only counts when the run ends with it.
    if (index != World::kFinalBoss) {
        bosses_ |= 1u << index;
        ++pending_;
        if (index == 0) abilities_ |= kWings;
        if (index == 1) abilities_ |= kClaws;
        if (index == 4) abilities_ |= kGlide;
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
    if (index == World::kFinalBoss) {
        bosses_ |= 1u << index;
        won_ = true;
        events_.add(Cue::Victory, at);
    } else if (index != 2) {
        events_.add(Cue::Ability, at, index == 0 ? kWings : index == 1 ? kClaws : kGlide);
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
    if (boss_.phase > boss_.broken) staggerBoss();
    if (boss_.stagger > 0.0f) {  // reeling: it neither acts nor hurts to touch
        reelBoss(dt);
        return;
    }
    // The Warden and the Colossus count down their own bellows.
    if (boss_.index != 1 && boss_.index != 2) boss_.roar = std::max(0.0f, boss_.roar - dt);

    switch (boss_.index) {
        case 0: bossBramble(dt * pace); break;
        case 1: bossPrism(dt * pace); break;
        case 2: bossForge(dt * pace); break;
        case 4: bossMoth(dt * pace); break;
        default: bossSnuffer(dt * pace); break;
    }

    const BossRoom& room = world_.boss(boss_.index);
    boss_.position.x = clampf(boss_.position.x, room.x + 1 + boss_.half().x,
                              room.x + World::kArenaW - 1 - boss_.half().x);

    // The Warden can be struck anywhere on its husk but only crushes with the
    // heart of it, or its drag across the floor could hardly be jumped.
    const float reach = boss_.index == 1 ? 0.15f - (boss_.half().x - 0.95f * boss_.radius) : 0.15f;
    if (boss_.gap(hero_.center(), {reach, 0.45f}) <= 0.0f) {  // a little kind to the hero
        hurt(boss_.index == 2 || boss_.index == 3 ? 2 : 1, boss_.position);  // the big two hit hard
    }
}

// A third of its strength gone: whatever it was doing falls apart.
void EmberGame::staggerBoss() {
    Boss& b = boss_;
    b.broken = b.phase;
    b.stagger = Boss::kStagger;
    b.state = kRest;
    b.step = b.decoyCount = 0;
    b.dark = b.roar = 0.0f;
    b.anchor = {b.position.x, arenaFloor() - 2.6f};
    gust_ = 0.0f;
    for (Projectile& p : projectiles_) {
        if (p.hostile) p.alive = false;
    }
    for (Hazard& h : hazards_) h.alive = false;
    events_.add(Cue::Stagger, b.position, static_cast<float>(b.index));
}

void EmberGame::reelBoss(float dt) {
    Boss& b = boss_;
    // How high each one's middle rests once it has come down, in radii.
    static constexpr float kSlumped[World::kBosses] = {1.0f, 1.3f, 1.0f, 1.0f, 1.75f};
    b.position.y = approach(b.position.y, arenaFloor() - kSlumped[b.index] * b.radius, 9.0f, dt);
    b.gape = approach(b.gape, 1.0f, 9.0f, dt);
    b.splay = approach(b.splay, -0.2f, 8.0f, dt);
    b.lean = approach(b.lean, 0.0f, 8.0f, dt);
    b.jaw = approach(b.jaw, 0.8f, 8.0f, dt);
    b.crouch = approach(b.crouch, 1.0f, 10.0f, dt);
    b.heft = approach(b.heft, 0.0f, 10.0f, dt);
    b.strike = approach(b.strike, 0.0f, 8.0f, dt);
    b.grip = approach(b.grip, 0.0f, 8.0f, dt);
    b.recoil = approach(b.recoil, 0.0f, 8.0f, dt);

    b.stagger -= dt;
    if (b.stagger > 0.0f) return;
    b.stagger = 0.0f;
    b.timer = 1.4f;
    // It gets up furious. The Warden and the Colossus bellow from their own rest.
    if (b.index == 1 || b.index == 2) return;
    b.roar = 1.2f;
    events_.sound(b.index == 0 ? Sfx::EmberRoarBramble : b.index == 4 ? Sfx::EmberRoarPrism : Sfx::EmberRoarSnuffer,
                  b.position);
    for (int i = 0; i < 6; ++i) events_.add(Cue::Explode, b.position + fromAngle(i * kTau / 6) * 2.0f, 0.7f);
}

// --- Bramble Matron: roots, hatching pods, a lunging bite, a racing head ---------------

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
            b.pattern = (b.pattern + 1) % 4;
            b.step = 0;
            b.timer = 0.0f;
        }
        return;
    }
    // The bite follows the hero as it coils, then commits.
    const auto aim = [&] {
        const Vec2 home{b.position.x, b.position.y - Boss::kNeck * b.radius};
        Vec2 d = hero_.center() - home;
        const float far = length(d);
        if (far > 10.0f) d = d * (10.0f / far);
        return Vec2{clampf(home.x + d.x, room.x + 2.0f, room.x + World::kArenaW - 2.0f),
                    std::min(home.y + d.y, floor - 0.7f)};
    };
    if (b.pattern == 3) {
        const int stage = b.step % 5;
        if (stage == 1 && b.timer > 0.3f) b.anchor = aim();
        const bool biting = (stage == 2 && b.lunge() > 0.5f) || (stage == 3 && b.timer > Boss::kLungeHold - 0.1f);
        if (biting && length(hero_.center() - b.lungeHead()) < 1.4f) hurt(1, b.lungeHead());
    }
    if (b.timer > 0.0f) return;
    const float rest = 2.0f - 0.35f * b.phase;

    if (b.pattern == 3) {  // devour: once, and more often as she is hurt
        switch (b.step % 5) {
            case 0:
                b.anchor = aim();
                b.timer = Boss::kLungeAim;
                events_.sound(Sfx::EmberWhipWarn, b.position);
                break;
            case 1:
                b.timer = Boss::kLungeOut;
                events_.sound(Sfx::EmberWhip, b.position);
                break;
            case 2:
                b.timer = Boss::kLungeHold;
                events_.add(Cue::Explode, b.anchor, 0.6f);
                events_.sound(Sfx::EmberPodBurst, b.anchor);
                break;
            case 3: b.timer = Boss::kLungeBack; break;
            default: b.timer = 0.1f; break;
        }
        if (++b.step >= 5 * (1 + b.phase)) {
            b.state = kRest;
            b.timer = rest;
        }
        return;
    }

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

// --- Prism Warden: a split geode with one great eye and long crystal hands ------

void EmberGame::bossPrism(float dt) {
    Boss& b = boss_;
    const BossRoom& room = world_.boss(b.index);
    const float floor = arenaFloor();
    const float middle = room.x + World::kArenaW * 0.5f;
    const float left = room.x + 2.0f, right = room.x + World::kArenaW - 2.0f;

    auto glide = [&](Vec2 goal, float rate) {
        b.position.x = approach(b.position.x, goal.x, rate, dt);
        b.position.y = approach(b.position.y, goal.y, rate, dt);
    };

    // What the body is reaching for; it is eased there below.
    float gape = 0.0f, splay = 0.0f, lean = 0.0f;
    auto posture = [&] {
        b.gape = approach(b.gape, gape, gape > b.gape ? 9.0f : 6.0f, dt);
        b.splay = approach(b.splay, splay, 8.0f, dt);
        b.lean = approach(b.lean, lean, 6.0f, dt);
        for (float& t : b.talons) t = std::min(1.0f, t + dt * 0.8f);
    };

    if (b.state == kRest) {
        // Wounded, it splits wide and shrieks.
        if (b.phase > b.roared) {
            b.roared = b.phase;
            b.roar = 1.2f;
            b.timer = std::max(b.timer, 1.4f);
            events_.sound(Sfx::EmberRoarPrism, b.position);
            events_.sound(Sfx::EmberMirror, b.position);
            for (int i = 0; i < 6; ++i) events_.add(Cue::Explode, b.position + fromAngle(i * kTau / 6) * 2.0f, 0.7f);
        }
        if (b.roar > 0.0f) {
            b.roar -= dt;
            gape = 1.0f;
            splay = 1.0f;
        }
        // Sinks low to gather itself: the moment to strike.
        glide(b.anchor, 2.5f);
        posture();
        if (b.timer <= 0.0f) {
            b.state = kAct;
            b.pattern = (b.pattern + 1) % 6;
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
        for (int i = 0; i < b.decoyCount; ++i) {  // the reflections break like glass
            events_.add(Cue::Explode, b.decoys[i], 1.6f);
            events_.sound(Sfx::EmberCrystalHit, b.decoys[i]);
        }
        b.decoyCount = 0;
    };
    // A talon or a spear of crystal, its point at `at`, that will fly along `angle`.
    auto splinter = [&](Vec2 at, float angle, float warn, float speed, float length_) {
        Hazard* h = addHazard(HazardKind::Splinter, at, warn, 1.4f, length_);
        if (h) {
            h->angle = angle;
            h->speed = speed;
        }
        return h;
    };

    if (b.pattern == 1) {  // the gaze: the husk opens and the eye sweeps the hall
        glide({middle, floor - 6.5f}, 3.5f);
        gape = 1.0f;
        splay = 0.8f;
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
    } else if (b.pattern == 2) {  // talons: its fingers leave its hands and stab from above
        const float side = hero_.position.x < middle ? 1.0f : -1.0f;
        glide({middle + side * 5.0f, floor - 6.5f}, 2.5f);
        splay = 1.0f;
        gape = 0.25f;
        if (b.timer > 0.0f) {
            posture();
            return;
        }
        if (b.step >= 3 + b.phase) {
            finish(2.6f);
        } else {
            // One closes on the hero, the other two cut off a step either way.
            const float warn = 0.8f - 0.07f * b.phase;
            const float at = hero_.position.x;
            for (int k = -1; k <= 1; ++k) {
                const float x = clampf(at + k * 2.4f, room.x + 1.5f, room.x + World::kArenaW - 1.5f);
                splinter({x, floor - 7.0f - (k ? 0.5f : 0.0f)}, kPi * 0.5f, warn + (k ? 0.16f : 0.0f), 26.0f,
                         Hazard::kTalon);
            }
            b.talons[b.step % 2] = 0.0f;
            events_.sound(Sfx::EmberShard, b.position);
            b.timer = 0.95f - 0.08f * b.phase;
            ++b.step;
        }
    } else if (b.pattern == 3) {  // mirror images, all of them shooting
        const float spread = 8.0f;
        gape = 0.6f;
        splay = 0.4f;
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
    } else if (b.pattern == 4) {  // reliquary: a cage of spears closes round the hero
        glide({middle, floor - 8.0f}, 2.5f);
        splay = -1.0f;  // its hands clasp, as if holding something small
        if (b.timer > 0.0f) {
            posture();
            return;
        }
        if (b.step >= 2 + (b.phase > 0 ? 1 : 0)) {
            finish(2.6f);
        } else {
            constexpr int kBars = 9;  // a half ring, from one side over to the other
            constexpr float kReach = 4.6f;
            const float warn = 1.05f - 0.1f * b.phase;
            const int open = 1 + rng_.below(kBars - 3);  // two bars are missing: go that way
            const Vec2 heart = hero_.center();
            for (int i = 0; i < kBars; ++i) {
                if (i == open || i == open + 1) continue;
                const float a = kPi + kPi * i / (kBars - 1);
                Vec2 at = heart + fromAngle(a) * kReach;
                at.y = std::min(at.y, floor - 0.6f);
                if (at.x < room.x + 1.2f || at.x > room.x + World::kArenaW - 1.2f) continue;
                splinter(at, std::atan2(heart.y - at.y, heart.x - at.x), warn, 17.0f, Hazard::kSpear);
            }
            events_.sound(Sfx::EmberBeamCharge, heart);
            b.timer = warn + 0.8f;
            ++b.step;
        }
    } else if (b.pattern == 5) {  // crown rain
        glide({middle, floor - 9.0f}, 2.0f);
        gape = 0.8f;
        splay = 1.0f;
        if (b.timer > 0.0f) {
            posture();
            return;
        }
        const float x = b.step % 3 == 0 ? hero_.position.x : rng_.range(left, right);
        if (Hazard* h = addHazard(HazardKind::Blast, {x, floor - 0.3f}, 1.0f, 0.16f, 0.9f)) {
            h->angle = 1.0f;  // drawn as a falling crystal
            h->cry = Sfx::EmberCrystalHit;
        }
        events_.sound(Sfx::EmberCrystalWarn, {x, floor});
        b.timer = 0.17f - 0.02f * b.phase;
        if (++b.step >= 18 + 6 * b.phase) finish(2.6f);
    } else {  // the drag: it tips over and rakes its claws across the floor
        const float far = hero_.position.x < middle ? room.x + 4.0f : room.x + World::kArenaW - 4.0f;
        const float near = room.x + World::kArenaW - (far - room.x);
        splay = -0.4f;
        if (b.step == 0) {
            b.anchor = {near, floor - 1.5f};
            b.velocity = {far, 0.0f};
            b.step = 1;
            b.timer = 0.9f;
            events_.sound(Sfx::EmberSweep, b.anchor);
        } else if (b.step == 1) {
            glide(b.anchor, 4.0f);
            lean = far > near ? -0.7f : 0.7f;  // rears back
            gape = 0.5f;
            if (b.timer <= 0.0f) {
                b.step = 2;
                b.timer = 0.0f;
            }
        } else {
            const float dir = b.velocity.x > b.position.x ? 1.0f : -1.0f;
            lean = dir;
            gape = 1.0f;
            b.position.x += dir * (11.0f + 2.0f * b.phase) * dt;
            b.position.y = floor - 1.5f;
            // Hurt, it leaves a furrow that sprouts behind it.
            if (b.phase > 0 && b.timer <= 0.0f) {
                if (Hazard* h = addHazard(HazardKind::Spire, {b.position.x - dir * 1.5f, floor}, 0.75f, 0.35f, 0.45f)) {
                    h->speed = 1.2f;
                    h->cry = Sfx::EmberCrystalHit;
                }
                b.timer = 0.3f;
            }
            if ((dir > 0 && b.position.x >= b.velocity.x) || (dir < 0 && b.position.x <= b.velocity.x)) {
                finish(1.8f);
            }
        }
    }
    posture();
}

// --- Forge Colossus: hammer, saws, mortars, breath and magnet -------------------

void EmberGame::bossForge(float dt) {
    Boss& b = boss_;
    const BossRoom& room = world_.boss(b.index);
    const float floor = arenaFloor();
    const float ground = floor - b.radius;
    const float toward = hero_.position.x > b.position.x ? 1.0f : -1.0f;
    const float left = room.x + 1.5f, right = room.x + World::kArenaW - 1.5f;

    // What the body is reaching for; it is eased there below.
    float jaw = 0.1f, heft = 0.0f, strike = 0.0f, crouch = 0.0f, grip = 0.0f;
    float snap = 7.0f;  // how briskly the hammer moves
    auto posture = [&] {
        auto ease = [&](float& value, float goal, float rate) { value = approach(value, goal, rate, dt); };
        ease(b.jaw, jaw, 10.0f);
        ease(b.heft, heft, snap);
        ease(b.strike, strike, strike > b.strike ? 30.0f : 5.0f);
        ease(b.crouch, crouch, 12.0f);
        ease(b.grip, grip, 6.0f);
        ease(b.recoil, 0.0f, 8.0f);
        for (float& cog : b.cog) cog = std::min(1.0f, cog + dt * 0.45f);
    };

    if (b.state == kRest) {
        if (b.phase > b.roared) {  // wounded, it throws its plates and bellows
            b.roared = b.phase;
            b.roar = 1.3f;
            b.timer = std::max(b.timer, 1.5f);
            events_.sound(Sfx::EmberRoarForge, b.position);
            events_.add(Cue::Slam, {b.position.x, floor}, 1.0f);
            for (int i = 0; i < 4; ++i) {
                events_.add(Cue::Explode, b.position + Vec2{(i - 1.5f) * 0.9f, i % 2 ? -0.8f : 0.2f}, 1.0f);
            }
        }
        if (b.roar > 0.0f) {
            b.roar -= dt;
            jaw = 1.0f;
            crouch = -0.5f;
            heft = 0.55f;
            grip = 1.0f;
        } else if (std::fabs(hero_.position.x - b.position.x) > b.half().x + 0.8f) {
            b.position.x += toward * (2.4f + 0.6f * b.phase) * dt;
        }
        b.position.y = ground;
        posture();
        if (b.timer <= 0.0f) {
            b.state = kAct;
            b.pattern = (b.pattern + 1) % 6;
            b.step = 0;
            b.timer = b.pattern == 2 ? 0.45f : 0.0f;
        }
        return;
    }
    auto finish = [&](float rest) {
        b.state = kRest;
        b.timer = rest * 0.7f - 0.25f * b.phase;
    };

    if (b.pattern == 1) {  // hammerfall: the floor splits and fire marches out of it
        if (b.step % 2 == 0) {  // raising it
            heft = 1.0f;
            crouch = -0.3f;
            jaw = 0.5f;
            if (b.step == 0 && b.velocity.x == 0.0f) {
                b.velocity.x = toward;
                b.timer = 0.8f - 0.08f * b.phase;
                events_.sound(Sfx::EmberRumble, b.position);
            } else if (b.timer <= 0.0f) {
                const float way = b.velocity.x;
                const Vec2 foot{b.position.x + way * b.half().x, floor};
                auto fissure = [&](float dir) {
                    for (int i = 0; i < 9; ++i) {
                        const float x = b.position.x + dir * (b.half().x + 0.4f + i * 1.8f);
                        if (x <= left || x >= right) break;
                        if (Hazard* h = addHazard(HazardKind::Geyser, {x, floor}, 0.35f + 0.11f * i, 0.4f, 0.35f)) {
                            h->angle = dir;  // drawn with the split in the floor
                            if (i % 3 == 0) h->cry = Sfx::EmberSizzle;
                        }
                    }
                };
                fissure(way);
                if (b.phase > 0) fissure(-way);
                events_.add(Cue::Slam, foot, 1.0f);
                events_.sound(Sfx::EmberSlam, foot);
                events_.sound(Sfx::EmberQuake, foot);
                b.strike = 1.0f;
                b.heft = 0.0f;
                b.timer = 0.75f;
                ++b.step;
            }
        } else {  // buried in the floor
            strike = 1.0f;
            crouch = 0.8f;
            snap = 20.0f;
            if (b.timer <= 0.0f) {
                if (++b.step >= (b.phase > 1 ? 4 : 2)) {
                    b.velocity = {};
                    finish(2.6f);
                } else {  // again, toward wherever the hero has got to
                    b.velocity.x = toward;
                    b.timer = 0.6f;
                }
            }
        }
    } else if (b.pattern == 2) {  // leap and quake
        if (b.step % 2 == 0) {
            crouch = 1.0f;
            if (b.timer <= 0.0f) {
                b.velocity = {clampf((hero_.position.x - b.position.x) / 1.0f, -9.0f, 9.0f), -19.0f};
                b.anchor = {hero_.position.x, floor};
                events_.sound(Sfx::EmberLeap, b.position);
                ++b.step;
            }
        } else {
            crouch = -0.9f;
            heft = 0.8f;
            jaw = 0.6f;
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
                b.crouch = 1.0f;
                b.velocity = {};
                b.timer = 0.6f;
                if (++b.step >= 2 * (2 + b.phase / 2)) finish(2.2f);
            }
        }
    } else if (b.pattern == 3) {  // it tears the saws off its shoulders and bowls them
        crouch = 0.35f;
        jaw = 0.45f;
        if (b.timer > 0.0f) {
            posture();
            return;
        }
        if (b.step >= 2 + b.phase) {
            finish(2.6f);
        } else {
            const Vec2 at{b.position.x + toward * (b.half().x + 0.3f), floor - Hazard::kCogRadius};
            if (Hazard* h = addHazard(HazardKind::Cog, at, 0.6f, 4.0f, Hazard::kCogRadius)) {
                h->speed = toward * (7.0f + 0.8f * b.phase);
                h->angle = b.phase > 0 ? 1.0f : 0.0f;  // bounces left off the walls
                h->cry = Sfx::EmberSweep;
            }
            b.cog[toward > 0.0f ? 1 : 0] = 0.0f;
            events_.sound(Sfx::EmberAnvil, at);
            b.timer = 1.0f - 0.08f * b.phase;
            ++b.step;
        }
    } else if (b.pattern == 4) {  // its stacks lob molten ingots that leave burning ground
        crouch = 0.6f;
        grip = 0.4f;
        if (b.timer > 0.0f) {
            posture();
            return;
        }
        const float flight = 1.15f;
        const float stack = (b.step % 2 ? 1.0f : -1.0f) * 0.7f * b.radius;
        const Vec2 from{b.position.x + stack, b.position.y - b.radius * 1.4f};
        const float aim = hero_.position.x + (b.step % 2 == 0 ? 0.0f : rng_.range(-6.0f, 6.0f));
        const Vec2 velocity{(aim - from.x) / flight, (floor - 0.5f - from.y) / flight - 15.0f * flight};
        shoot(Shot::Anvil, from, velocity, 0.0f, true, 3.0f);
        events_.add(Cue::Explode, from, 0.7f);
        events_.sound(Sfx::EmberAnvil, from);
        b.recoil = 1.0f;
        b.crouch = 1.0f;
        b.timer = 0.42f;
        if (++b.step >= 4 + b.phase) finish(2.4f);
    } else if (b.pattern == 5) {  // it draws breath, then lashes fire along the floor
        const Vec2 maw{b.position.x, b.position.y + 0.05f};
        constexpr float kDraw = 0.9f;
        const float sweep = 0.75f - 0.05f * b.phase;
        jaw = 1.0f;
        if (b.step % 2 == 0) {
            b.velocity.x = b.step == 0 ? toward : -b.velocity.x;
            if (Hazard* h = addHazard(HazardKind::Breath, maw, kDraw, sweep, 0.4f)) {
                h->speed = b.velocity.x;
                h->angle = floor - maw.y;  // how far down the floor is
                h->cry = Sfx::EmberFireWave;
            }
            events_.sound(Sfx::EmberBeamCharge, maw);
            b.timer = kDraw + sweep + 0.25f;
            ++b.step;
        } else {
            crouch = b.timer > sweep + 0.25f ? -0.6f : 0.7f;  // rears back, then leans in
            if (b.phase > 0 && b.timer <= 0.25f && b.timer + dt > 0.25f) {  // the floor stays alight
                for (const float out : {4.0f, 8.0f}) {
                    const float x = b.position.x + b.velocity.x * out;
                    if (x > left && x < right) addHazard(HazardKind::Pool, {x, floor}, 0.3f, 1.8f, 0.9f);
                }
            }
            if (b.timer <= 0.0f) {
                if (++b.step >= (b.phase > 1 ? 4 : 2)) {  // and a second, the other way
                    b.velocity = {};
                    finish(2.4f);
                }
            }
        }
    } else {  // the magnet draws the hero in, then it bursts
        grip = 1.0f;
        jaw = 0.75f;
        crouch = 0.3f;
        if (b.step == 0) {
            b.step = 1;
            b.timer = 1.7f;
            if (Hazard* h = addHazard(HazardKind::Blast, b.position, 1.7f, 0.2f, 4.5f + 0.3f * b.phase)) {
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
    // The hammer stays on the side it was last swung to.
    if (b.pattern == 1 && b.velocity.x != 0.0f) b.aim = approach(b.aim, b.velocity.x, 12.0f, dt);
    posture();
}

// --- Gale Moth: eye volleys, a driving wind, lightning, talons and the stoop ----

void EmberGame::bossMoth(float dt) {
    Boss& b = boss_;
    const BossRoom& room = world_.boss(b.index);
    const float floor = arenaFloor();
    const float left = room.x + 3.5f, right = room.x + World::kArenaW - 3.5f;
    const float middle = room.x + World::kArenaW * 0.5f;
    auto glide = [&](Vec2 goal, float rate) {
        b.position.x = approach(b.position.x, goal.x, rate, dt);
        b.position.y = approach(b.position.y, goal.y, rate, dt);
    };
    auto finish = [&](float rest) {
        b.state = kRest;
        b.timer = rest - 0.25f * b.phase;
        b.anchor = {clampf(hero_.position.x + (rng_.chance(0.5f) ? 3.5f : -3.5f), left, right), floor - 2.4f};
    };

    if (b.state == kRest) {  // its eyes shut and wings hang low: the moment to strike
        glide(b.anchor, 2.6f);
        if (b.timer <= 0.0f) {
            b.state = kAct;
            b.pattern = (b.pattern + 1) % 5;
            b.step = 0;
            b.timer = 0.0f;
            b.anchor = {hero_.position.x < middle ? right : left, floor - 5.0f};
        }
        return;
    }
    if (b.pattern == 1) {  // the eyes in its wings take turns loosing quills
        glide({clampf(hero_.position.x, left, right), floor - 7.0f}, 2.0f);
        if (b.timer > 0.0f) return;
        if (b.step > 0) {
            Vec2 from = b.wingEye(b.step % 2 ? -1.0f : 1.0f);
            from.x = clampf(from.x, room.x + 1.5f, room.x + World::kArenaW - 1.5f);
            const Vec2 to = hero_.center() - from;
            const float aim = std::atan2(to.y, to.x);
            const int wing = 2 + b.phase / 2;
            for (int i = -wing; i <= wing; ++i) {
                shoot(Shot::Feather, from, fromAngle(aim + i * 0.28f) * 8.5f, 1.0f, true, 2.6f);
            }
            events_.sound(Sfx::EmberWingbeat, from);
        }
        b.timer = 0.85f;
        if (++b.step >= 4 + b.phase) finish(2.2f);
    } else if (b.pattern == 2) {  // the gale: braced on one side, it blows the hero away
        glide(b.anchor, 3.0f);
        const float away = b.anchor.x > middle ? -1.0f : 1.0f;
        if (b.step == 0) {
            b.step = 1;
            b.timer = 0.9f;
            events_.sound(Sfx::EmberTide, b.position);
        } else if (b.timer <= 0.0f) {
            gust_ = away * (3.6f + 0.6f * b.phase);
            gustTime_ = 0.6f;
            // A low one to jump, then a high one to stay under.
            const float y = floor - (b.step % 2 ? 0.55f : 3.0f);
            shoot(Shot::Feather, {b.position.x + away * 1.5f, y}, {away * (8.0f + b.phase), 0.0f}, 1.0f, true, 4.0f);
            b.timer = 0.55f;
            if (++b.step >= 8 + b.phase) finish(2.4f);
        }
    } else if (b.pattern == 3) {  // it strings its dust across the hall and lights it
        glide({middle, floor - 8.0f}, 3.0f);
        if (b.step == 0) {
            b.step = 1;
            b.timer = 0.7f;
            b.velocity = {rng_.range(1.0f, 4.0f), rng_.chance(0.5f) ? 1.0f : 0.0f};  // where, and which end is up
            events_.sound(Sfx::EmberBeamCharge, b.position);
        } else if (b.timer <= 0.0f) {
            if (b.step > (b.phase ? 2 : 1)) {
                finish(2.4f);
                return;
            }
            // Stand under a high knot. The second web swaps high for low.
            constexpr float kSpan = 3.2f;
            const int flip = (static_cast<int>(b.velocity.y) + b.step) % 2;
            auto knot = [&](int i) {
                return Vec2{room.x + b.velocity.x + i * kSpan, floor - ((i + flip) % 2 ? 5.2f : 0.4f)};
            };
            for (int i = 0; knot(i + 1).x < room.x + World::kArenaW - 1.0f; ++i) {
                const Vec2 span = knot(i + 1) - knot(i);
                if (Hazard* h = addHazard(HazardKind::Arc, knot(i), 1.15f + 0.07f * i, 0.22f, length(span))) {
                    h->angle = std::atan2(span.y, span.x);
                    if (i % 4 == 0) h->cry = Sfx::EmberZap;
                }
            }
            events_.sound(Sfx::EmberShadowWarn, b.position);
            b.timer = 1.6f;
            ++b.step;
        }
    } else if (b.pattern == 4) {  // it hangs over the hero, then drops on its talons
        const int s = b.step % 5;
        const Vec2 high{clampf(hero_.position.x, left, right), floor - 9.0f};
        if (s == 0) {
            ++b.step;
            b.timer = 1.0f - 0.1f * b.phase;
            events_.sound(Sfx::EmberWingbeat, b.position);
        } else if (s == 1) {
            glide(high, 5.0f);
            if (b.timer <= 0.0f) {
                ++b.step;
                b.timer = 0.45f;
                b.anchor = {high.x, floor - b.radius * 0.75f};
                events_.sound(Sfx::EmberShadowWarn, b.anchor);
            }
        } else if (s == 2) {  // locked on: get out from under
            glide({b.anchor.x, high.y}, 9.0f);
            if (b.timer <= 0.0f) {
                ++b.step;
                events_.sound(Sfx::EmberPlummet, b.position);
            }
        } else if (s == 3) {
            b.position.x = approach(b.position.x, b.anchor.x, 20.0f, dt);
            b.position.y += 30.0f * dt;
            if (b.position.y < b.anchor.y) return;
            b.position.y = b.anchor.y;
            for (const float dir : {-1.0f, 1.0f}) {
                if (Hazard* h = addHazard(HazardKind::Wave, {b.position.x + dir * b.half().x, floor}, 0.05f, 1.3f,
                                          0.55f)) {
                    h->speed = dir * (8.0f + b.phase);
                    h->angle = 1.0f;  // drawn as grit, not fire
                }
            }
            events_.add(Cue::Slam, {b.position.x, floor}, 1.0f);
            events_.sound(Sfx::EmberSlam, {b.position.x, floor});
            ++b.step;
            b.timer = 1.3f - 0.2f * b.phase;  // talons stuck fast: strike now
        } else if (b.timer <= 0.0f) {
            ++b.step;
            b.timer = 0.0f;
            if (b.step >= (b.phase > 1 ? 10 : 5)) finish(1.8f);
        }
    } else {  // it lines up, shivers, and stoops across the hall
        const float from = b.anchor.x > room.x + World::kArenaW * 0.5f ? right : left;
        const float to = from == right ? left : right;
        const float low = floor - 1.3f;
        if (b.step == 0) {
            b.step = 1;
            b.timer = 1.0f;
            b.anchor.y = hero_.position.y < floor - 2.0f ? hero_.center().y : low;
        } else if (b.step == 1 || b.step == 3) {
            glide(b.anchor, 6.0f);
            if (b.timer <= 0.0f) {
                ++b.step;
                events_.sound(Sfx::EmberPlummet, b.position);
            }
        } else {
            const float goal = b.step == 2 ? to : from;
            const float way = goal > b.position.x ? 1.0f : -1.0f;
            b.position.x += way * (14.0f + 2.0f * b.phase) * dt;
            if (b.phase > 0 && std::fmod(std::fabs(b.position.x), 4.0f) < 0.22f) {
                shoot(Shot::Feather, b.position, {0.0f, -6.0f}, 1.0f, true, 1.0f);
            }
            if ((goal - b.position.x) * way <= 0.0f) {
                b.position.x = goal;
                if (b.step == 2 && b.phase > 1) {  // hurt, it comes back again
                    b.step = 3;
                    b.timer = 0.7f;
                    b.anchor = {goal, low};
                } else {
                    finish(2.6f);
                }
            }
        }
    }
}

// --- The Snuffer: it snuffs, swings its lanterns, rends, and puts out the light --

void EmberGame::bossSnuffer(float dt) {
    Boss& b = boss_;
    const BossRoom& room = world_.boss(b.index);
    const float floor = arenaFloor();
    const float middle = room.x + World::kArenaW * 0.5f;
    // The side of the room the hero is not on.
    const float away = hero_.position.x < middle ? 1.0f : -1.0f;

    auto glide = [&](Vec2 goal, float rate) {
        b.position.x = approach(b.position.x, goal.x, rate, dt);
        b.position.y = approach(b.position.y, goal.y, rate, dt);
    };
    const bool lightsOut = b.state == kAct && b.pattern == 0 && b.step <= 4 + b.phase;
    b.dark = saturate(b.dark + dt * (lightsOut ? 1.3f : -2.5f));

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

    if (b.pattern == 1) {  // the snuffing: a great snuffer comes down over the hero
        glide({middle + away * 7.0f, floor - 7.0f}, 2.5f);
        if (b.timer > 0.0f) return;
        if (b.step >= (b.phase ? 3 : 2)) {  // spent, it sinks to the floor: the moment to strike
            finish(3.6f);
            b.anchor.y = floor - b.radius;
            return;
        }
        const float warn = 1.25f - 0.1f * b.phase;
        if (Hazard* h = addHazard(HazardKind::Snuff, {hero_.position.x, floor}, warn, 0.7f, 1.9f)) {
            h->cry = Sfx::EmberPlummet;
        }
        events_.sound(Sfx::EmberShadowWarn, {hero_.position.x, floor});
        b.timer = warn + 0.75f;
        ++b.step;
    } else if (b.pattern == 2) {  // gibbet lanterns: jump them low, stand under them high
        glide({middle, floor - 8.5f}, 3.0f);
        if (b.step == 0) {
            const int count = b.phase == 0 ? 2 : 3;
            constexpr float spread = 6.0f;  // wide enough a swing to sweep the ledges too
            const float pace = 1.7f + 0.2f * b.phase;
            const float life = 2.0f * kTau / pace;  // ends level, at a far side
            for (int i = 0; i < count; ++i) {
                const float x = middle + spread * (count == 2 ? i * 2.0f - 1.0f : i - 1.0f);
                if (Hazard* h = addHazard(HazardKind::Lantern, {x, floor - 14.7f}, 1.1f, life, 14.0f)) {
                    h->angle = i % 2 ? 0.75f : -0.75f;
                    h->speed = pace;
                    if (i == 0) h->cry = Sfx::EmberSweep;
                }
            }
            events_.sound(Sfx::EmberOrb, b.position);
            b.step = 1;
            b.timer = 1.1f + life;
        } else if (b.timer <= 0.0f) {
            finish(2.6f);
        }
    } else if (b.pattern == 3) {  // its claws rend the air in threes
        glide({middle + away * 5.0f, floor - 6.5f}, 2.5f);
        if (b.timer > 0.0f) return;
        if (b.step >= 3 + b.phase) {
            finish(2.8f);
            return;
        }
        const float warn = 0.75f - 0.05f * b.phase;
        const float slant = rng_.range(0.95f, 1.3f);
        const float bend = b.step % 2 ? 1.5f : -1.5f;
        // `offset` is how far from the hero it passes, measured at its middle.
        auto rake = [&](float angle, float offset, Sfx cry) {
            const Vec2 across{-std::sin(angle), std::cos(angle)};
            const Vec2 middle = hero_.center() + across * (offset - bend);
            if (Hazard* h = addHazard(HazardKind::Rend, middle, warn, 0.36f, 10.0f)) {
                h->angle = angle;
                h->speed = bend;
                h->cry = cry;
            }
        };
        const float angle = b.step % 2 ? slant : kPi - slant;
        for (int k = -1; k <= 1; ++k) rake(angle, k * 3.4f, k == 0 ? Sfx::EmberShadowSpike : Sfx::Count);
        if (b.phase == 2 && b.step % 2) {  // crossed, once it is badly hurt
            for (const float offset : {-2.6f, 2.6f}) rake(kPi - angle, offset, Sfx::Count);
        }
        events_.sound(Sfx::EmberShadowWarn, hero_.center());
        b.timer = warn + 0.22f;
        ++b.step;
    } else {  // it drinks the light, and bites from the dark
        glide({middle + away * 4.0f, floor - 8.5f}, 3.0f);
        if (b.timer > 0.0f) return;
        if (b.step == 0) {
            b.step = 1;
            b.timer = 1.2f;
            events_.sound(Sfx::EmberRoarSnuffer, b.position);
            events_.sound(Sfx::EmberDarkBeam, b.position);
        } else if (b.step <= 3 + b.phase) {
            const float warn = 0.8f - 0.05f * b.phase;
            const Vec2 at{hero_.position.x, std::min(hero_.center().y, floor - 0.8f)};
            if (Hazard* h = addHazard(HazardKind::Maw, at, warn, 0.22f, 1.9f)) h->cry = Sfx::EmberVoidBurst;
            events_.sound(Sfx::EmberShadowWarn, at);
            b.timer = 0.95f - 0.05f * b.phase;
            ++b.step;
        } else {
            finish(2.8f);
        }
    }
}
