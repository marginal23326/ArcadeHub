// One step of the game.
#include "games/emberdeep/game/common.h"

using namespace gameparts;

void EmberGame::update(float dt, int direction, bool downHeld, bool jumpHeld) {
    if (dt <= 0.0f || won_) return;
    jumpHeld_ = jumpHeld;
    offerPerks();
    if (choosing()) return;
    time_ += dt;
    shellWait_ = std::max(0.0f, shellWait_ - dt);
    sealedWait_ = std::max(0.0f, sealedWait_ - dt);
    hush_ = std::max(0.0f, hush_ - dt);

    if (deadTime_ > 0.0f) {
        deadTime_ -= dt;
        updatePickups(dt);
        if (deadTime_ <= 0.0f) respawn();
        return;
    }

    // A jump carries less far in long steps, and the world is proven for short
    // ones, so a slow frame moves the hero in pieces of about a sixtieth.
    const int pieces = std::max(1, static_cast<int>(std::ceil(dt * 60.0f - 0.25f)));
    for (int i = 0; i < pieces && !dead(); ++i) updateHero(dt / pieces, direction, downHeld);
    if (peaceful_ || dead()) return;

    touchThings();
    touchSites();
    activateFoes();
    updateFoes(dt);
    checkBossRooms();
    updateBoss(dt);
    updateTrial(dt);
    updateWeapons(dt);
    updateProjectiles(dt);
    updateVents(dt);
    updateHazards(dt);
    updatePickups(dt);
}
