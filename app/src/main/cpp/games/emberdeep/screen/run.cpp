// Starting, growing, saving and leaving a run.
#include "games/emberdeep/screen/common.h"

using namespace screenparts;

EmberScreen::EmberScreen(App& app)
    : GameScreen(app, "Emberdeep", theme::kEmberdeep), toastColor_(theme::kText) {
    showReady();
}

EmberScreen::~EmberScreen() { app_.mixer().music(Music::Count); }

void EmberScreen::reset() {
    growing_ = false;
    growth_.reset();
    particles_.clear();
    for (Effect& e : effects_) e.life = 0.0f;
    banner_ = Banner{};
    travel_ = false;
    regionWait_ = 0.0f;
    shake_ = flash_ = freeze_ = run_ = squash_ = trailAlpha_ = toastTime_ = victoryTime_ = 0.0f;
    for (float& t : heard_) t = -100.0f;
    stride_ = glimStreak_ = 0;
    wasHealing_ = wasRecalling_ = wasHushed_ = 0.0f;
    choiceTime_ = 0.0f;
    wings_ = 1.0f;
    glide_ = 0.0f;
    dirty_ = false;
}

void EmberScreen::showReady() {
    reset();
    menu_ = EmberGame::hasSave(app_.save()) ? 0 : 1;
    confirmErase_ = false;
}

bool EmberScreen::mayStart() {
    // Starting over throws a saved run away, so it takes a second press.
    if (menu_ == 1 && EmberGame::hasSave(app_.save()) && !confirmErase_) {
        confirmErase_ = true;
        app_.mixer().play(Sfx::Error, 1.0f, 0.6f);
        return false;
    }
    return true;
}

void EmberScreen::start() {
    reset();
    growing_ = true;
    resuming_ = menu_ == 0 && EmberGame::hasSave(app_.save());
    seed_ = resuming_ ? EmberGame::savedSeed(app_.save()) : app_.rng().next() & 0x7FFFFFFF;
    if (game_.hasGrown(seed_)) return;
    growth_ = std::make_unique<Growth>();
    growth_->thread = std::thread([job = growth_.get(), seed = EmberGame::worldSeed(seed_)] {
        job->world.generate(seed, &job->stop);
        job->done = true;
    });
}

void EmberScreen::grow() {
    growing_ = false;
    if (growth_) {
        growth_->thread.join();
        game_.adopt(seed_, std::move(growth_->world));
        growth_.reset();
    }
    if (!(resuming_ && game_.load(app_.save()))) {
        game_.newRun(seed_);
        store();
    }
    menu_ = 0;
    confirmErase_ = false;
    follow(0.0f, true);
    const Vec2 here = game_.hero().center();
    region_ = lastRegion_ = game_.world().region(static_cast<int>(here.x), static_cast<int>(here.y));
    regionBlend_ = 1.0f;
    say(ember::biome(region_).name, ember::biome(region_).detail);
}

void EmberScreen::store() {
    if (growing_ || game_.won()) return;  // nothing new to keep yet
    game_.store(app_.save());
    app_.save().flush();
    dirty_ = false;
}

// Only a finished climb has a time worth keeping.
void EmberScreen::commitBest() {
    if (phase_ == Phase::Ready || growing_ || !game_.won()) return;
    const int previous = best();
    if (previous > 0 && score() >= previous) return;
    app_.save().set(bestKey(), score());
    newBest_ = true;
}

void EmberScreen::onPause() {
    travel_ = false;
    store();
    app_.mixer().stop(Sfx::Count);
    updateMusic(0.35f);
}
