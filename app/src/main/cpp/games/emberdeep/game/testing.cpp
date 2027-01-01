// Shortcuts for tests and tools.
#include "games/emberdeep/game/common.h"

using namespace gameparts;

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
    abilities_ = kSlam | kDash | kWings | kClaws | kGlide;
    arts_ = 0xFF;
    for (int i = 0; i < static_cast<int>(Perk::Mend); ++i) {
        levels_[i] = static_cast<uint8_t>(kPerks[i].max);
    }
    hero_.hp = maxHp();
}
