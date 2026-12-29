#include "games/emberdeep/ember_game.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

namespace {

constexpr float kGravity = 52.0f;
constexpr float kJumpSpeed = 19.4f;   // about 3.6 tiles
constexpr float kAirJumpSpeed = 17.5f;
constexpr float kMaxFall = 22.0f;
constexpr float kRunSpeed = 8.0f;
constexpr float kDashSpeed = 19.0f;
constexpr float kDashTime = 0.22f;
constexpr float kSlamSpeed = 30.0f;
constexpr float kEps = 0.001f;
constexpr float kDoubleTap = 0.26f;
constexpr float kRemoteSlack = 0.2f;  // a key dropped this close to a jump is not a stop
constexpr float kHealTime = 0.6f;
constexpr float kDeathTime = 1.6f;

const PerkInfo kPerks[static_cast<int>(Perk::Count)] = {
    {"Sword", "Hits enemies close to you", 3},
    {"Fireball", "Shoots the nearest enemy", 3},
    {"Fireflies", "Glowing bugs circle you", 3},
    {"Ice Ring", "Hurts and slows enemies", 3},
    {"Lightning", "Jumps from enemy to enemy", 3},
    {"Bombs", "Throws bombs that explode", 3},
    {"Extra Heart", "One more heart", 5},
    {"Stronger", "Hit 20% harder", 5},
    {"Rapid Fire", "Attack 15% more often", 4},
    {"Magnet", "Grab gems from far away", 2},
    {"Fast Feet", "Run faster", 3},
    {"Quick Energy", "Energy fills faster", 3},
    {"Full Health", "Fill all your hearts", 999},
};

const ArtInfo kArts[static_cast<int>(Art::Count)] = {
    {"Heal", "Stand still to get a heart back", 1},
    {"Big Boom", "Blasts everything near you", 3},
    {"Shield", "Blocks the next hit", 1},
    {"Stop Time", "Enemies freeze. You can move", 2},
    {"Big Beam", "A huge beam straight ahead", 2},
    {"Go Back", "Jump back to your lantern", 0},
};

constexpr float kWardTime = 12.0f;
constexpr float kHushTime = 3.5f;
constexpr float kRecallTime = 1.4f;

int floorInt(float v) { return static_cast<int>(std::floor(v)); }

bool solid(Tile t) {
    return t == Tile::Rock || t == Tile::Cracked || t == Tile::Door || t == Tile::Seal ||
           t == Tile::Veil;
}

}  // namespace

const PerkInfo& perkInfo(Perk perk) { return kPerks[static_cast<int>(perk)]; }
const ArtInfo& artInfo(Art art) { return kArts[static_cast<int>(art)]; }

const char* EmberGame::bossName(int index) {
    static const char* const kNames[World::kBosses] = {"Bramble Matron", "Prism Warden",
                                                       "Forge Colossus", "The Snuffer"};
    return kNames[std::max(0, std::min(index, World::kBosses - 1))];
}

// --- Run setup -------------------------------------------------------------

void EmberGame::resetRun(uint32_t seed) {
    seed_ = seed ? seed : 1;
    world_.generate(seed_);
    rng_.reseed(seed_ * 2654435761u);
    hero_ = Hero{};
    events_.count = 0;
    abilities_ = 0;
    for (uint8_t& l : levels_) l = 0;
    levels_[static_cast<int>(Perk::Blade)] = 1;
    vigor_ = glim_ = total_ = bought_ = deaths_ = pending_ = choiceCount_ = 0;
    charge_ = time_ = deadTime_ = sealedWait_ = 0.0f;
    chests_ = broken_ = 0;
    lit_ = 1;
    bosses_ = 0;
    for (uint32_t& s : seen_) s = 0;
    checkpoint_ = 0;
    sealOpen_ = won_ = false;
    shade_ = Shade{};
    ward_ = hush_ = lanceWait_ = 0.0f;
    arts_ = 0;
    hero_.position = safe_ = {world_.startX(), world_.startY()};
    hero_.hp = maxHp();
    carry_ = lastDirection_ = tapDirection_ = 0;
    sinceDirection_ = sinceJump_ = sinceTap_ = sinceDown_ = 1.0f;
    coyote_ = buffer_ = dropTime_ = dashCool_ = kick_ = hurtLock_ = downHeld_ = spikeWait_ = slamWait_ = 0.0f;
    airJump_ = airDash_ = leaping_ = false;
    for (float& w : weaponWait_) w = 0.0f;
    orbit_ = 0.0f;
    nearLantern_ = -1;
    resetFoes();
    resetBoss();
    resetVents();
}

void EmberGame::newRun(uint32_t seed) { resetRun(seed); }

bool EmberGame::hasSave(const SaveData& save) { return save.get("DEEP_RUN") != 0; }

void EmberGame::clearSave(SaveData& save) { save.set("DEEP_RUN", 0); }

void EmberGame::store(SaveData& save) const {
    auto put = [&](const char* key, int value) { save.set(std::string("DEEP_") + key, value); };
    put("RUN", 1);
    put("SEED", static_cast<int>(seed_));
    put("ABILITIES", abilities_);
    put("ARTS", arts_);
    for (int i = 0; i < static_cast<int>(Perk::Count); ++i) {
        char key[16];
        std::snprintf(key, sizeof(key), "PERK%d", i);
        put(key, levels_[i]);
    }
    put("VIGOR", vigor_);
    put("HP", dead() ? maxHp() : hero_.hp);
    put("GLIM", glim_);
    put("TOTAL", total_);
    put("BOUGHT", bought_);
    put("DEATHS", deaths_);
    put("PENDING", pending_);
    int offer = 0;  // the open choice, a hex digit per card
    for (int i = choiceCount_; i-- > 0;) offer = offer * 16 + static_cast<int>(choices_[i]) + 1;
    put("OFFER", offer);
    put("CHARGE", static_cast<int>(charge_ * 1000.0f));
    put("TIME", static_cast<int>(std::lround(time_ * 1000.0f)));
    put("CHESTS_LO", static_cast<int>(static_cast<uint32_t>(chests_)));
    put("CHESTS_HI", static_cast<int>(static_cast<uint32_t>(chests_ >> 32)));
    put("BROKEN_LO", static_cast<int>(static_cast<uint32_t>(broken_)));
    put("BROKEN_HI", static_cast<int>(static_cast<uint32_t>(broken_ >> 32)));
    put("LIT", static_cast<int>(lit_));
    put("BOSSES", static_cast<int>(bosses_));
    put("SEEN0", static_cast<int>(seen_[0]));
    put("SEEN1", static_cast<int>(seen_[1]));
    put("SEEN2", static_cast<int>(seen_[2]));
    put("SEEN3", static_cast<int>(seen_[3]));
    put("CHECKPOINT", checkpoint_);
    put("SEAL", sealOpen_ ? 1 : 0);
    put("SHADE_GLIM", shade_.glim);
    put("SHADE_X", static_cast<int>(shade_.position.x * 100.0f));
    put("SHADE_Y", static_cast<int>(shade_.position.y * 100.0f));
}

bool EmberGame::load(const SaveData& save) {
    if (!hasSave(save)) return false;
    auto get = [&](const char* key) { return save.get(std::string("DEEP_") + key); };
    resetRun(static_cast<uint32_t>(get("SEED")));

    abilities_ = static_cast<uint8_t>(get("ABILITIES") & 15);
    arts_ = static_cast<uint8_t>(get("ARTS"));
    for (int i = 0; i < static_cast<int>(Perk::Count); ++i) {
        char key[16];
        std::snprintf(key, sizeof(key), "PERK%d", i);
        levels_[i] = static_cast<uint8_t>(std::max(0, std::min(get(key), 99)));
    }
    vigor_ = get("VIGOR");
    glim_ = get("GLIM");
    total_ = get("TOTAL");
    bought_ = get("BOUGHT");
    deaths_ = get("DEATHS");
    pending_ = std::max(0, std::min(get("PENDING"), 8));
    charge_ = clampf(get("CHARGE") / 1000.0f, 0.0f, static_cast<float>(kPips));
    time_ = get("TIME") / 1000.0f;
    auto pair = [&](const char* lo, const char* hi) {
        return static_cast<uint64_t>(static_cast<uint32_t>(get(lo))) |
               static_cast<uint64_t>(static_cast<uint32_t>(get(hi))) << 32;
    };
    chests_ = pair("CHESTS_LO", "CHESTS_HI");
    lit_ = static_cast<uint32_t>(get("LIT")) | 1u;
    bosses_ = static_cast<uint32_t>(get("BOSSES"));
    for (int i = 0; i < 4; ++i) {
        const char* const keys[4] = {"SEEN0", "SEEN1", "SEEN2", "SEEN3"};
        seen_[i] = static_cast<uint32_t>(get(keys[i]));
    }
    const uint64_t broken = pair("BROKEN_LO", "BROKEN_HI");
    for (int i = 0; i < static_cast<int>(world_.cracks().size()) && i < 64; ++i) {
        if ((broken >> i) & 1u) breakCrack(i);
    }
    if (get("SEAL")) openSeal();
    events_.count = 0;

    const int lanterns = static_cast<int>(world_.lanterns().size());
    checkpoint_ = std::max(0, std::min(get("CHECKPOINT"), lanterns - 1));
    const Lantern& at = world_.lanterns()[checkpoint_];
    hero_.position = safe_ = {at.x + 0.5f, at.y + 1.0f};
    hero_.hp = std::max(1, std::min(get("HP"), maxHp()));
    shade_.glim = std::max(0, get("SHADE_GLIM"));
    shade_.position = {get("SHADE_X") / 100.0f, get("SHADE_Y") / 100.0f};
    for (int offer = get("OFFER"); offer > 0 && choiceCount_ < 3; offer /= 16) {
        const int perk = offer % 16 - 1;
        if (perk >= 0 && perk < static_cast<int>(Perk::Count)) {
            choices_[choiceCount_++] = static_cast<Perk>(perk);
        }
    }
    if (choosing()) events_.add(Cue::Choice, hero_.center());
    return true;
}

// --- Test support ------------------------------------------------------------

void EmberGame::place(Vec2 feet, uint8_t abilities) {
    hero_ = Hero{};
    hero_.position = safe_ = feet;
    abilities_ = abilities;
    hero_.hp = maxHp();
    carry_ = lastDirection_ = tapDirection_ = 0;
    sinceDirection_ = sinceJump_ = sinceTap_ = sinceDown_ = 1.0f;
    coyote_ = buffer_ = dropTime_ = dashCool_ = kick_ = hurtLock_ = downHeld_ = spikeWait_ = slamWait_ = 0.0f;
    airJump_ = airDash_ = leaping_ = false;
    deadTime_ = 0.0f;
    ward_ = hush_ = 0.0f;
}

void EmberGame::openCracks() {
    for (int i = 0; i < static_cast<int>(world_.cracks().size()); ++i) breakCrack(i);
}

void EmberGame::openSeal() {
    sealOpen_ = true;
    for (int index : world_.seal()) world_.setIndex(index, Tile::Platform);
}

void EmberGame::giveEverything() {
    abilities_ = kSlam | kDash | kWings | kClaws;
    arts_ = 0xFF;
    for (int i = 0; i < static_cast<int>(Perk::Mend); ++i) {
        levels_[i] = static_cast<uint8_t>(kPerks[i].max);
    }
    hero_.hp = maxHp();
}

// --- Input --------------------------------------------------------------------

void EmberGame::press(int direction) {
    if (dead() || choosing()) return;
    leaping_ = false;
    if (has(kDash) && direction == tapDirection_ && sinceTap_ < kDoubleTap) {
        hero_.facing = direction;
        dash();
        tapDirection_ = 0;
        return;
    }
    tapDirection_ = direction;
    sinceTap_ = 0.0f;
}

void EmberGame::jump() {
    if (dead() || choosing()) return;
    hero_.healing = hero_.recalling = 0.0f;
    buffer_ = 0.12f;
    sinceJump_ = 0.0f;
    // The direction last held rides along, even if the remote let go of it.
    if (sinceDirection_ < kRemoteSlack) carry_ = lastDirection_;
}

void EmberGame::leap(int direction) {
    if (dead() || choosing()) return;
    jump();
    carry_ = hero_.facing = direction;
    leaping_ = true;
}

void EmberGame::down() {
    if (dead() || choosing()) return;
    // A double tap casts the Flare. Only a tap with nothing else to do starts one,
    // so dropping through a ledge and then diving never spends the focus.
    const bool twice = sinceDown_ < kDoubleTap && hero_.grounded;
    sinceDown_ = 1.0f;
    if (twice && charge_ >= kPips) {
        cast(Art::Flare);
        return;
    }
    if (nearLantern_ >= 0 && hero_.grounded) {  // rest
        hero_.hp = maxHp();
        resetFoes();
        events_.add(Cue::Lantern, hero_.center(), 1.0f);
        if (canUpgrade() && glim_ >= kindleCost()) {
            glim_ -= kindleCost();
            ++bought_;
            ++pending_;
            offerPerks();
        }
        return;
    }
    if (hero_.grounded) {
        const int ty = floorInt(hero_.position.y + 0.1f);
        const int x0 = floorInt(hero_.position.x - Hero::kWidth * 0.5f);
        const int x1 = floorInt(hero_.position.x + Hero::kWidth * 0.5f - kEps);
        bool platform = false, rock = false, cracked = false;
        for (int x = x0; x <= x1; ++x) {
            const Tile t = world_.at(x, ty);
            platform |= t == Tile::Platform;
            cracked |= t == Tile::Cracked;
            rock |= solid(t) && t != Tile::Cracked;
        }
        if (platform && !rock && !cracked) {
            events_.sound(Sfx::EmberDrop, hero_.position);
            dropTime_ = 0.22f;
            hero_.grounded = false;
            coyote_ = 0.0f;
        } else if (cracked && has(kSlam)) {  // hop, then come down hard
            hero_.velocity.y = -9.0f;
            hero_.grounded = false;
            coyote_ = 0.0f;
            hero_.slamming = true;
            slamWait_ = kSlamCool;
            events_.sound(Sfx::EmberDive, hero_.position);
        } else {
            sinceDown_ = 0.0f;
        }
    } else if (has(kSlam) && !hero_.slamming && slamWait_ <= 0.0f) {
        hero_.slamming = true;
        slamWait_ = kSlamCool;
        hero_.dashTime = 0.0f;
        hero_.velocity = {0.0f, kSlamSpeed * 0.6f};
        carry_ = 0;
        events_.sound(Sfx::EmberDive, hero_.center());
    }
}

float EmberGame::slamDamage() const { return (21.0f + 6.0f * embers()) * might(); }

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
    dashCool_ = 0.45f;
    carry_ = 0;
    events_.add(Cue::Dash, hero_.center());
}

bool EmberGame::owns(Art art) const {
    if (art == Art::Mend || art == Art::Flare || art == Art::Recall) return true;
    return (arts_ >> static_cast<int>(art)) & 1;
}

bool EmberGame::canCast(Art art) const {
    if (dead() || !owns(art) || charge_ < artInfo(art).cost) return false;
    switch (art) {
        case Art::Mend: return hero_.hp < maxHp() && hero_.healing <= 0.0f && hero_.grounded;
        case Art::Ward: return ward_ <= 0.0f;
        case Art::Hush: return hush_ <= 0.0f;
        case Art::Lance: return lanceWait_ <= 0.0f;
        case Art::Recall: return !boss_.active() && hero_.recalling <= 0.0f && hero_.grounded;
        default: return true;
    }
}

void EmberGame::cast(Art art) {
    if (choosing() || dead()) return;
    if (!canCast(art)) {
        events_.add(Cue::Denied, hero_.center(), static_cast<float>(art));
        return;
    }
    switch (art) {
        case Art::Mend: heal(); break;
        case Art::Flare: flare(); break;
        case Art::Ward:
            charge_ -= artInfo(art).cost;
            ward_ = kWardTime;
            events_.add(Cue::Ward, hero_.center());
            break;
        case Art::Hush:
            charge_ -= artInfo(art).cost;
            hush_ = kHushTime;
            events_.add(Cue::Hush, hero_.center());
            break;
        case Art::Lance:
            charge_ -= artInfo(art).cost;
            lance();
            break;
        case Art::Recall:
            hero_.recalling = kEps;
            hero_.healing = 0.0f;
            events_.sound(Sfx::EmberRecallCharge, hero_.center());
            break;
        case Art::Count: break;
    }
}

void EmberGame::heal() {
    if (hero_.healing > 0.0f || charge_ < 1.0f || hero_.hp >= maxHp() || !hero_.grounded) return;
    hero_.healing = kEps;
    hero_.recalling = 0.0f;
}

void EmberGame::flare() {
    if (dead() || choosing() || charge_ < kPips) return;
    charge_ = 0.0f;
    hero_.invulnerable = std::max(hero_.invulnerable, 1.2f);
    const Vec2 at = hero_.center();
    const float damage = (60.0f + 8.0f * embers()) * might();
    for (Enemy& e : enemies_) {
        if (e.alive && length(e.position - at) < 14.0f) damageFoe(e, damage, at);
    }
    if (boss_.active() && length(boss_.position - at) < 20.0f) damageBoss(damage * 2.0f);
    for (Projectile& p : projectiles_) {
        if (p.hostile) p.alive = false;
    }
    for (Hazard& h : hazards_) h.alive = false;
    events_.add(Cue::Flare, at);
}

void EmberGame::lance() {
    const Vec2 at = hero_.center();
    const float facing = static_cast<float>(hero_.facing);
    const float damage = (70.0f + 10.0f * embers()) * might();
    auto inBeam = [&](Vec2 p, float halfW, float halfH) {
        const float ahead = (p.x - at.x) * facing;
        return ahead > -halfW && ahead < 24.0f && std::fabs(p.y - at.y) < 0.9f + halfH;
    };
    for (Enemy& e : enemies_) {
        if (e.alive && inBeam(e.position, e.halfW(), e.halfH())) damageFoe(e, damage, at);
    }
    for (Projectile& p : projectiles_) {
        if (p.alive && p.hostile && inBeam(p.position, p.radius, p.radius)) p.alive = false;
    }
    if (boss_.active() && inBeam(boss_.middle(), boss_.half().x, boss_.half().y)) damageBoss(damage * 1.8f);
    lanceWait_ = 0.5f;
    hero_.invulnerable = std::max(hero_.invulnerable, 0.3f);
    events_.add(Cue::Lance, at, facing);
}

// A warp home: stand still until it takes hold.
void EmberGame::updateRecall(float dt, int direction) {
    if (hero_.recalling <= 0.0f) return;
    if (direction != 0 || !hero_.grounded || boss_.active()) {
        hero_.recalling = 0.0f;
        return;
    }
    hero_.recalling += dt / kRecallTime;
    if (hero_.recalling < 1.0f) return;
    const Lantern& at = world_.lanterns()[checkpoint_];
    const int hp = hero_.hp;
    place({at.x + 0.5f, at.y + 1.0f}, abilities_);
    hero_.hp = hp;
    hero_.invulnerable = 0.6f;
    for (Projectile& p : projectiles_) p.alive = false;
    for (Hazard& h : hazards_) h.alive = false;
    events_.add(Cue::Recall, hero_.center());
}

// --- The hero -----------------------------------------------------------------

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
    const float travel = std::max(std::fabs(v.x), std::fabs(v.y)) * dt;
    const int steps = std::max(1, static_cast<int>(std::ceil(travel / 0.35f)));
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
    if (hero_.grounded || coyote_ > 0.0f) {
        v.y = -kJumpSpeed;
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
        v.y = -kAirJumpSpeed;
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
    const float speed = kRunSpeed * (1.0f + 0.08f * level(Perk::Swift));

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
        v.y = std::min(v.y + kGravity * dt, hero_.slamming ? kSlamSpeed : kMaxFall);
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

    if (hero_.grounded) {
        coyote_ = 0.1f;
        airJump_ = airDash_ = false;
        if (wasSlamming && fallSpeed >= 0.0f) {
            const int ty = floorInt(hero_.position.y + 0.1f);
            const int tx = floorInt(hero_.position.x);
            breakAround(tx, ty, 2);
            hero_.slamming = false;
            events_.add(Cue::Slam, hero_.position);
            for (Enemy& e : enemies_) {
                if (e.alive && std::fabs(e.position.x - hero_.position.x) < 3.0f &&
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
            world_.at(tx + 1, ty) == Tile::Rock && !boss_.active()) {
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

void EmberGame::hurt(int damage, Vec2 from) {
    if (dead() || peaceful_ || boss_.beaten() || hero_.invulnerable > 0.0f || hero_.dashTime > 0.0f) return;
    hero_.healing = hero_.recalling = 0.0f;
    if (ward_ > 0.0f) {
        ward_ = 0.0f;
        hero_.invulnerable = 1.0f;
        events_.add(Cue::WardBreak, hero_.center());
        return;
    }
    hero_.hp -= damage;
    hero_.invulnerable = 1.2f;
    hero_.slamming = false;
    events_.add(Cue::Hurt, hero_.center());
    if (hero_.hp <= 0) {
        die();
        return;
    }
    const float away = hero_.position.x >= from.x ? 1.0f : -1.0f;
    hero_.velocity = {away * 8.0f, -8.0f};
    hurtLock_ = 0.18f;
    hero_.grounded = false;
    coyote_ = 0.0f;
    carry_ = 0;
}

void EmberGame::die() {
    hero_.hp = 0;
    deadTime_ = kDeathTime;
    ++deaths_;
    // What you carried stays behind. Dying again before reaching it loses it.
    shade_.glim = glim_;
    shade_.position = safe_;
    glim_ = 0;
    events_.add(Cue::Death, hero_.center());
}

void EmberGame::respawn() {
    const Lantern& at = world_.lanterns()[checkpoint_];
    const uint8_t abilities = abilities_;
    place({at.x + 0.5f, at.y + 1.0f}, abilities);
    hero_.invulnerable = 1.0f;
    charge_ = std::min(charge_, 1.0f);
    resetBoss();
    resetFoes();
    events_.add(Cue::Respawn, hero_.center());
}

// --- World interaction ---------------------------------------------------------

void EmberGame::breakCrack(int crack) {
    if (crack >= 64 || (broken_ >> crack) & 1u) return;
    broken_ |= 1ull << crack;
    const Crack& c = world_.cracks()[crack];
    for (int index : c.tiles) {
        world_.setIndex(index, c.after);
        events_.add(Cue::Break, {index % World::kWidth + 0.5f, index / World::kWidth + 0.5f});
    }
}

void EmberGame::breakAround(int tx, int ty, int radius) {
    for (int i = 0; i < static_cast<int>(world_.cracks().size()); ++i) {
        for (int index : world_.cracks()[i].tiles) {
            const int x = index % World::kWidth, y = index / World::kWidth;
            if (std::abs(x - tx) <= radius && y - ty <= 1 && ty - y <= radius) {
                breakCrack(i);
                break;
            }
        }
    }
}

void EmberGame::touchThings() {
    const Vec2 at = hero_.center();
    const int chunk = World::chunkAt(at.x, at.y);
    seen_[chunk / 30] |= 1u << (chunk % 30);

    nearLantern_ = -1;
    for (int i = 0; i < static_cast<int>(world_.lanterns().size()); ++i) {
        const Lantern& l = world_.lanterns()[i];
        if (std::fabs(l.x + 0.5f - at.x) < 1.2f && std::fabs(l.y + 0.3f - at.y) < 1.2f) {
            nearLantern_ = i;
            if (checkpoint_ != i) {
                checkpoint_ = i;
                lit_ |= 1u << i;
                hero_.hp = maxHp();
                events_.add(Cue::Lantern, {l.x + 0.5f, l.y + 0.5f});
            }
        }
    }

    for (int i = 0; i < static_cast<int>(world_.chests().size()) && i < 64; ++i) {
        const Chest& c = world_.chests()[i];
        if (chestOpen(i) || std::fabs(c.x + 0.5f - at.x) > 0.9f || std::fabs(c.y + 0.4f - at.y) > 1.0f) {
            continue;
        }
        chests_ |= 1ull << i;
        const Vec2 where{c.x + 0.5f, c.y + 0.5f};
        events_.add(Cue::Chest, where);
        switch (c.loot) {
            case Loot::Perk:
                ++pending_;
                offerPerks();
                break;
            case Loot::Ward:
            case Loot::Hush:
            case Loot::Lance: {
                const Art art = c.loot == Loot::Ward ? Art::Ward : c.loot == Loot::Hush ? Art::Hush : Art::Lance;
                arts_ |= static_cast<uint8_t>(1u << static_cast<int>(art));
                charge_ = static_cast<float>(kPips);  // try it at once
                events_.add(Cue::Ability, where, 0.0f, {static_cast<float>(art), 1.0f});
                break;
            }
            case Loot::Vigor:
                ++vigor_;
                hero_.hp = maxHp();
                events_.add(Cue::Ability, where, 0.0f);
                break;
            case Loot::Slam:
                abilities_ |= kSlam;
                events_.add(Cue::Ability, where, kSlam);
                break;
            case Loot::Dash:
                abilities_ |= kDash;
                events_.add(Cue::Ability, where, kDash);
                break;
        }
    }

    if (shade_.glim > 0 && length(shade_.position - hero_.position) < 1.2f) {
        glim_ += shade_.glim;
        events_.add(Cue::Recover, {shade_.position.x, shade_.position.y - 0.6f},
                    static_cast<float>(shade_.glim));
        shade_.glim = 0;
    }

    if (!sealOpen_ && !world_.seal().empty()) {
        const int index = world_.seal().front();
        const Vec2 seal{index % World::kWidth + 2.0f, static_cast<float>(index / World::kWidth)};
        if (length(seal - hero_.position) < 3.0f) {
            if (embers() >= World::kRegions) {
                openSeal();
                events_.add(Cue::SealOpen, seal);
            } else if (sealedWait_ <= 0.0f) {
                sealedWait_ = 4.0f;
                events_.add(Cue::Sealed, seal);
            }
        }
    }
}

int EmberGame::embers() const {
    int count = 0;
    for (int i = 0; i < World::kRegions; ++i) count += bossDown(i) ? 1 : 0;
    return count;
}

int EmberGame::score() const {
    int bosses = 0;
    for (int i = 0; i < World::kBosses; ++i) bosses += bossDown(i) ? 1 : 0;
    return total_ + bosses * 500 + (won_ ? 2000 : 0);
}

// --- Upgrades ------------------------------------------------------------------

bool EmberGame::canUpgrade() const {
    for (int i = 0; i < static_cast<int>(Perk::Mend); ++i) {
        if (levels_[i] < kPerks[i].max) return true;
    }
    return false;
}

void EmberGame::offerPerks() {
    if (choiceCount_ > 0 || pending_ <= 0 || boss_.beaten()) return;  // after the show
    Perk pool[static_cast<int>(Perk::Count)];
    int weight[static_cast<int>(Perk::Count)];
    int count = 0;
    for (int i = 0; i < static_cast<int>(Perk::Mend); ++i) {
        if (levels_[i] >= kPerks[i].max) continue;
        pool[count] = static_cast<Perk>(i);
        // New weapons turn up more often than small stat bumps.
        weight[count] = i < kWeapons ? (levels_[i] == 0 ? 16 : 12) : 8;
        ++count;
    }
    int filled = 0;
    while (filled < 3 && count > 0) {
        int total = 0;
        for (int i = 0; i < count; ++i) total += weight[i];
        int pick = rng_.below(total);
        int i = 0;
        while (pick >= weight[i]) pick -= weight[i++];
        choices_[filled++] = pool[i];
        pool[i] = pool[count - 1];
        weight[i] = weight[count - 1];
        --count;
    }
    // A rest or a felled guardian has already healed, so only a chest can get this.
    if (filled < 3 && hero_.hp < maxHp()) choices_[filled++] = Perk::Mend;
    if (filled == 0) {  // nothing left to give
        pending_ = 0;
        return;
    }
    choiceCount_ = filled;
    --pending_;
    events_.add(Cue::Choice, hero_.center());
}

void EmberGame::apply(Perk perk) {
    if (perk != Perk::Mend) ++levels_[static_cast<int>(perk)];
    if (perk == Perk::Mend) hero_.hp = maxHp();
    if (perk == Perk::Heart) hero_.hp = std::min(maxHp(), hero_.hp + 1);
}

void EmberGame::choose(int i) {
    if (i < 0 || i >= choiceCount_) return;
    apply(choices_[i]);
    choiceCount_ = 0;
    hero_.invulnerable = std::max(hero_.invulnerable, 0.8f);
    offerPerks();
}

// --- Frame ------------------------------------------------------------------------

void EmberGame::update(float dt, int direction, bool downHeld) {
    if (dt <= 0.0f || won_) return;
    offerPerks();
    if (choosing()) return;
    time_ += dt;
    sealedWait_ = std::max(0.0f, sealedWait_ - dt);
    hush_ = std::max(0.0f, hush_ - dt);

    if (deadTime_ > 0.0f) {
        deadTime_ -= dt;
        updatePickups(dt);
        if (deadTime_ <= 0.0f) respawn();
        return;
    }

    updateHero(dt, direction, downHeld);
    if (peaceful_ || dead()) return;

    touchThings();
    activateFoes();
    updateFoes(dt);
    checkBossRooms();
    updateBoss(dt);
    updateWeapons(dt);
    updateProjectiles(dt);
    updateVents(dt);
    updateHazards(dt);
    updatePickups(dt);
}
