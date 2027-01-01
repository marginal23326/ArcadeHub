// Getting hurt, dying and coming back.
#include "games/emberdeep/game/common.h"

using namespace gameparts;

namespace {

constexpr float kDeathTime = 1.6f;

}  // namespace

void EmberGame::hurt(int damage, Vec2 from) {
    if (dead() || peaceful_ || boss_.beaten() || hero_.invulnerable > 0.0f || hero_.dashTime > 0.0f) return;
    hero_.healing = hero_.recalling = 0.0f;
    if (warded() > 0.0f) {
        if (ward_ > 0.0f) ward_ = 0.0f;
        else shellWait_ = 30.0f;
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
    if (trial_ >= 0) endTrial(false);
    resetBoss();
    resetFoes();
    events_.add(Cue::Respawn, hero_.center());
}
