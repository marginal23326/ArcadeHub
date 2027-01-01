// Sound effects, footsteps and which music plays.
#include "games/emberdeep/screen/common.h"

using namespace screenparts;

void EmberScreen::sound(Sfx id, float volume, float pitch, float gap) {
    float& last = heard_[static_cast<int>(id)];
    if (phase_ != Phase::Playing || volume <= 0.05f || time_ - last < gap) return;
    last = time_;
    app_.mixer().play(id, pitch, std::min(volume, 1.0f));
}

// Sounds that follow what the hero is doing rather than a single moment.
void EmberScreen::heroSounds() {
    const Hero& hero = game_.hero();
    const int stride = static_cast<int>(run_ / kPi);
    if (stride != stride_ && run_ > 0.0f && hero.dashTime <= 0.0f) {
        static constexpr Sfx kSteps[] = {Sfx::EmberStep1, Sfx::EmberStep2, Sfx::EmberStep3};
        sound(kSteps[app_.rng().below(3)], 0.9f, 1.0f, 0.1f);
    }
    stride_ = stride;
    if (hero.wall != 0 && !hero.grounded && hero.velocity.y > 1.0f) sound(Sfx::EmberSlide, 1.0f, 1.0f, 0.2f);

    if (hero.healing > 0.0f && wasHealing_ <= 0.0f) sound(Sfx::EmberHealCharge);
    if (hero.healing <= 0.0f && wasHealing_ > 0.0f) app_.mixer().stop(Sfx::EmberHealCharge);
    if (hero.recalling <= 0.0f && wasRecalling_ > 0.0f) app_.mixer().stop(Sfx::EmberRecallCharge);
    if (game_.hushed() <= 0.0f && wasHushed_ > 0.0f) sound(Sfx::EmberHushEnd);
    wasHealing_ = hero.healing;
    wasRecalling_ = hero.recalling;
    wasHushed_ = game_.hushed();
}

// The region's theme, or the guardian's while one is awake.
void EmberScreen::updateMusic(float level) {
    // Moss, fens, heights, halls, crystal, forge, heart.
    static constexpr Music kRegionMusic[kRegionCount] = {Music::Moss,    Music::Crystal, Music::Moss, Music::Heart,
                                                         Music::Crystal, Music::Forge,   Music::Heart};
    Music track = Music::Moss;  // also the title screen
    if (phase_ != Phase::Ready && !growing_) {
        if (game_.won()) track = Music::Count;  // the fanfare has the floor
        else if (game_.boss().beaten()) track = Music::Count;  // let it die in peace
        else if (!game_.boss().active()) track = kRegionMusic[region_];
        else track = game_.boss().index == World::kFinalBoss ? Music::Final : Music::Boss;
    }
    app_.mixer().music(track, level);
}
