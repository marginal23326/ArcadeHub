// Setting up a new or adopted run.
#include "games/emberdeep/game/common.h"

using namespace gameparts;

void EmberGame::resetRun(uint32_t seed) {
    seed_ = worldSeed(seed);
    if (seed_ == grownSeed_) {
        world_ = grown_;
    } else {
        world_.generate(seed_);
        grown_ = world_;
        grownSeed_ = seed_;
    }
    rng_.reseed(seed_ * 2654435761u);
    hero_ = Hero{};
    events_.count = 0;
    abilities_ = 0;
    for (uint8_t& l : levels_) l = 0;
    levels_[static_cast<int>(Perk::Blade)] = 1;
    nearMapmaker_ = -1;
    vigor_ = glim_ = bought_ = deaths_ = pending_ = choiceCount_ = 0;
    charge_ = time_ = deadTime_ = sealedWait_ = 0.0f;
    chests_ = broken_ = 0;
    lit_ = 1;
    bosses_ = 0;
    for (uint32_t& s : seen_) s = 0;
    relics_ = waystones_ = mapped_ = levers_ = secrets_ = trials_ = 0;
    wicks_ = wave_ = 0;
    nearWaystone_ = trial_ = -1;
    waveWait_ = shellWait_ = gust_ = gustTime_ = 0.0f;
    wet_ = jumpHeld_ = false;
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

void EmberGame::adopt(uint32_t seed, World&& grown) {
    grown_ = std::move(grown);
    grownSeed_ = worldSeed(seed);
}
