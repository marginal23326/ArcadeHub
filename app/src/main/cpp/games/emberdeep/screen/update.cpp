// The per frame tick and the camera.
#include "games/emberdeep/screen/common.h"

using namespace screenparts;

void EmberScreen::follow(float dt, bool snap) {
    const Hero& hero = game_.hero();
    const Vec2 at = hero.center();
    // See where a fall is going, but only once it drops below where the hero last
    // stood, so an ordinary jump never moves the view for it.
    if (snap || hero.grounded || hero.wall != 0) footing_ = hero.position.y;
    const float fallen = clampf(hero.position.y - footing_ - 0.5f, 0.0f, 3.0f);
    lookDown_ = snap ? fallen : approach(lookDown_, fallen, 6.0f, dt);

    Vec2 goal{at.x - kViewW * 0.5f + hero.facing * 2.0f, at.y - kViewH * 0.54f + lookDown_};
    if (game_.boss().active()) {  // the whole arena, held still
        const BossRoom& room = game_.world().boss(game_.boss().index);
        // The floor clear of the hotbar, even if that looks past the bottom of the world.
        goal = {static_cast<float>(room.x), room.y + 3.0f};
    } else {
        goal.x = clampf(goal.x, 0.0f, World::kWidth - kViewW);
        goal.y = clampf(goal.y, 0.0f, World::kHeight - kViewH);
    }
    camera_.x = snap ? goal.x : approach(camera_.x, goal.x, 5.0f, dt);
    camera_.y = snap ? goal.y : approach(camera_.y, goal.y, 8.0f, dt);
}

void EmberScreen::tick(float dt) {
    time_ += dt;
    toastTime_ = std::max(0.0f, toastTime_ - dt);
    shake_ = std::max(0.0f, shake_ - dt);
    flash_ = std::max(0.0f, flash_ - dt);
    squash_ = approach(squash_, 0.0f, 10.0f, dt);
    if (!banner_.open) wings_ += dt;
    glide_ = approach(glide_, game_.gliding() ? 1.0f : 0.0f, 18.0f, dt);
    particles_.update(dt);
    for (Effect& e : effects_) e.age += dt;
    if (banner_.open) banner_.age += dt;
    if (game_.choosing() && !banner_.open) choiceTime_ += dt;
    for (int i = 0; i < 3; ++i) cardFocus_[i] = approach(cardFocus_[i], i == cursor_ ? 1.0f : 0.0f, 14.0f, dt);

    if (phase_ == Phase::Ready) {
        updateMusic();
        return;
    }
    if (growing_) {
        updateMusic();
        if (!growth_ || growth_->done) grow();
        return;
    }
    if (phase_ == Phase::Playing && !banner_.open && freeze_ > 0.0f) {
        freeze_ -= dt;
    } else if (phase_ == Phase::Playing && !banner_.open && !travel_) {
        const int direction = (app_.held(Key::Right) ? 1 : 0) - (app_.held(Key::Left) ? 1 : 0);
        game_.update(dt, direction, app_.held(Key::Down), app_.held(Key::Ok) || app_.held(Key::Up));
        react();
        if (const Boss& boss = game_.boss(); boss.beaten() && boss.fall < Boss::kBurst) {
            shake_ = std::max(shake_, 0.08f + 0.2f * boss.fall / Boss::kBurst);
        }
        if (dirty_) store();
        if (victoryTime_ > 0.0f) {
            victoryTime_ -= dt;
            if (victoryTime_ <= 0.0f) finishRun(false);
        }
    }

    const Hero& hero = game_.hero();
    if (hero.grounded && std::fabs(hero.velocity.x) > 0.5f) run_ += std::fabs(hero.velocity.x) * dt * 1.9f;
    else run_ = 0.0f;
    if (phase_ == Phase::Playing && !banner_.open) heroSounds();
    if (length(hero.position - trail_[0]) > 2.0f) {  // warped: leave no streak behind
        for (Vec2& t : trail_) t = hero.position;
        trailAlpha_ = 0.0f;
    }
    if (hero.dashTime > 0.0f) trailAlpha_ = 1.0f;
    else trailAlpha_ = std::max(0.0f, trailAlpha_ - dt * 5.0f);
    for (int i = 4; i > 0; --i) trail_[i] = trail_[i - 1];
    trail_[0] = hero.position;
    follow(dt, false);

    const int region = game_.world().region(static_cast<int>(hero.position.x), static_cast<int>(hero.position.y - 0.5f));
    regionWait_ = region != region_ ? regionWait_ + dt : 0.0f;
    if (regionWait_ > 0.35f) {
        regionWait_ = 0.0f;
        lastRegion_ = region_;
        region_ = region;
        regionBlend_ = 0.0f;
        if (phase_ == Phase::Playing) {
            say(ember::biome(region).name, ember::biome(region).detail);
            sound(Sfx::EmberRegion, 1.0f, 1.0f, 8.0f);
        }
    }
    regionBlend_ = std::min(1.0f, regionBlend_ + dt * 1.5f);

    // The music steps back for moments that matter.
    updateMusic(game_.hushed() > 0.0f ? 0.2f : game_.dead() || banner_.open ? 0.35f
                                           : game_.choosing()                ? 0.6f
                                                                             : 1.0f);
}
