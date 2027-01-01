// The number key powers.
#include "games/emberdeep/game/common.h"

using namespace gameparts;

namespace {

constexpr float kWardTime = 12.0f;
constexpr float kHushTime = 3.5f;
constexpr float kRecallTime = 1.4f;

}  // namespace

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
        case Art::Recall: return !boss_.active() && trial_ < 0 && hero_.recalling <= 0.0f && hero_.grounded;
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
