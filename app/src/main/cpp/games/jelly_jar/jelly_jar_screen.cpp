#include "games/jelly_jar/jelly_jar_screen.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "games/jelly_jar/jelly_art.h"

namespace {

using Game = JellyJarGame;

constexpr float kJarY = 250.0f;  // screen y of the danger line
constexpr float kPlayX = (Renderer::kWidth - Game::kWidth) * 0.5f;
constexpr float kReadyX = 1060.0f;  // clear of the title card
constexpr float kOverX = 230.0f;    // beside the result
constexpr float kRailY = -172.0f;
constexpr float kAimStep = 12.0f;
constexpr float kSideX = 1404.0f;
constexpr float kSideWidth = 420.0f;
constexpr Color kGlass = rgb(0x3B465B);
const char* const kTopKey = "JELLY_TOP";

// The glass itself is drawn after the jellies, so it frames them.
void drawGlass(Renderer& r) {
    const float w = Game::kWidth, h = Game::kHeight, c = Game::kCorner;
    constexpr float t = 14.0f;
    const float o = t * 0.5f;
    r.line({-o, -30.0f}, {-o, h - c}, t, kGlass);
    r.line({w + o, -30.0f}, {w + o, h - c}, t, kGlass);
    r.line({c, h + o}, {w - c, h + o}, t, kGlass);
    r.arc({c, h - c}, c + o, t, kPi * 0.5f, kPi * 0.5f, kGlass);
    r.arc({w - c, h - c}, c + o, t, 0.0f, kPi * 0.5f, kGlass);
    r.roundRect({22.0f, 40.0f, 12.0f, 420.0f}, 6.0f, theme::kText.alpha(0.07f));
    r.roundRect({22.0f, 484.0f, 12.0f, 60.0f}, 6.0f, theme::kText.alpha(0.07f));
}

}  // namespace

JellyJarScreen::JellyJarScreen(App& app)
    : GameScreen(app, "Jelly Jar", theme::kJellyJar), jarX_(kReadyX) {
    fillDemo();
}

void JellyJarScreen::restart() {
    game_.reset(app_.rng());
    particles_.clear();
    for (Popup& p : popups_) p.age = kPopupTime;
    aimX_ = demoTarget_ = Game::kWidth * 0.5f;
    holdTime_ = reload_ = shake_ = rumble_ = thudWait_ = newSize_ = demoWait_ = shownScore_ = hudFade_ = 0.0f;
    dropQueued_ = false;
}

void JellyJarScreen::start() { restart(); }

void JellyJarScreen::showReady() { fillDemo(); }

// The title screen opens on a jar that already has a few jellies in it.
void JellyJarScreen::fillDemo() {
    restart();
    for (int i = 0; i < 44; ++i) {
        game_.drop(app_.rng().range(0.0f, Game::kWidth), app_.rng());
        for (int f = 0; f < 61; ++f) game_.update(1.0f / 60.0f);
    }
}

void JellyJarScreen::tryDrop() {
    aimX_ = Game::clampX(aimX_, Game::tierRadius(game_.current()));
    dropQueued_ = !game_.drop(aimX_, app_.rng());
    if (dropQueued_) return;
    reload_ = 0.0f;
    if (phase_ == Phase::Playing) app_.mixer().play(Sfx::Swoosh, 1.7f, 0.3f);
}

void JellyJarScreen::playKey(Key key, bool down) {
    if (!down) return;
    Mixer& mixer = app_.mixer();
    switch (key) {
        case Key::Left:
        case Key::Right:
            // A tap nudges; holding is handled in steer().
            holdTime_ = 0.0f;
            aimX_ = Game::clampX(aimX_ + (key == Key::Left ? -kAimStep : kAimStep),
                                 Game::tierRadius(game_.current()));
            break;
        case Key::Ok:
            if (game_.ready()) {
                tryDrop();
            } else {
                // One early press is remembered; a flurry of them jams the dropper.
                const bool already = game_.jammed();
                dropQueued_ = !game_.rush();
                if (!dropQueued_ && !already) mixer.play(Sfx::Error, 0.8f, 0.8f);
            }
            break;
        case Key::Down:
            game_.swap();
            reload_ = 0.0f;
            mixer.play(Sfx::Select, 1.3f);
            break;
        case Key::Up:
            if (game_.shake(app_.rng())) {
                rumble_ = 0.9f;
                mixer.play(Sfx::Swoosh, 0.6f);
                mixer.play(Sfx::Perfect, 0.7f);
            } else {
                mixer.play(Sfx::Error, 1.0f, 0.5f);
            }
            break;
        default: break;
    }
}

void JellyJarScreen::steer(float dt) {
    const int direction = (app_.held(Key::Right) ? 1 : 0) - (app_.held(Key::Left) ? 1 : 0);
    if (direction == 0) {
        holdTime_ = 0.0f;
        return;
    }
    holdTime_ += dt;
    constexpr float kDelay = 0.14f;
    if (holdTime_ < kDelay) return;
    const float speed = lerp(340.0f, 960.0f, saturate((holdTime_ - kDelay) / 0.45f));
    aimX_ = Game::clampX(aimX_ + direction * speed * dt, Game::tierRadius(game_.current()));
}

// Plays the title-screen demo: aim at a twin, or anywhere, then drop.
void JellyJarScreen::autopilot(float dt) {
    aimX_ = approach(aimX_, demoTarget_, 8.0f, dt);
    demoWait_ -= dt;
    if (demoWait_ > 0.0f) return;
    tryDrop();
    demoWait_ = 1.05f;

    demoTarget_ = app_.rng().range(60.0f, Game::kWidth - 60.0f);
    for (int i = 0; i < Game::kCapacity; ++i) {
        const Jelly& j = game_.jellies()[i];
        if (j.alive && j.tier == game_.current()) demoTarget_ = j.position.x;
    }
    demoTarget_ = Game::clampX(demoTarget_, Game::tierRadius(game_.current()));
}

int JellyJarScreen::sizeReached() const {
    const int saved = app_.save().get(kTopKey, Game::kDropTiers - 1);
    return std::max(Game::kDropTiers - 1, std::min(saved, Game::kTiers - 1));
}

void JellyJarScreen::react(const JellyEvents& events) {
    const bool live = phase_ == Phase::Playing;
    Mixer& mixer = app_.mixer();
    for (int i = 0; i < events.mergeCount; ++i) {
        const JellyMerge& m = events.merges[i];
        const int tier = std::min(m.tier, Game::kTiers - 1);
        particles_.burst(app_.rng(), m.at, jelly::color(tier), 6 + tier * 2, 260.0f + tier * 60.0f);
        popups_[nextPopup_] = {m.at, m.points, m.chain, tier, 0.0f};
        nextPopup_ = (nextPopup_ + 1) % kPopups;
        if (!live) continue;

        // Deeper for big jellies, climbing with every link of a chain.
        const float link = 1.0f + 0.09f * std::min(m.chain - 1, 8);
        mixer.play(Sfx::Pop, (1.45f - 0.08f * tier) * link);
        if (tier >= 6) {
            mixer.play(Sfx::Perfect, 0.8f + 0.05f * m.chain);
            shake_ = std::max(shake_, 0.12f + 0.03f * (tier - 6));
        }
        if (m.tier >= Game::kTiers) continue;  // the two largest just popped
        if (tier > sizeReached()) newSize_ = 2.2f;
        if (tier > app_.save().get(kTopKey, -1)) app_.save().set(kTopKey, tier);
    }
    if (live && events.thud > 0.0f && thudWait_ <= 0.0f && events.mergeCount == 0) {
        mixer.play(Sfx::Place, app_.rng().range(0.8f, 1.0f), 0.15f + 0.35f * events.thud);
        thudWait_ = 0.12f;
    }
}

void JellyJarScreen::tick(float dt) {
    time_ += dt;
    reload_ += dt;
    shake_ = std::max(0.0f, shake_ - dt);
    rumble_ = std::max(0.0f, rumble_ - dt);
    thudWait_ = std::max(0.0f, thudWait_ - dt);
    newSize_ = std::max(0.0f, newSize_ - dt);
    particles_.update(dt);
    for (Popup& p : popups_) p.age += dt;

    const float target = phase_ == Phase::Ready ? kReadyX : phase_ == Phase::Over ? kOverX : kPlayX;
    jarX_ = approach(jarX_, target, 8.0f, dt);
    shownScore_ = approach(shownScore_, static_cast<float>(game_.score()), 12.0f, dt);
    hudFade_ = std::min(1.0f, hudFade_ + dt * 2.5f);

    if (phase_ == Phase::Over) return;
    if (phase_ == Phase::Ready) {
        autopilot(dt);
    } else {
        steer(dt);
        if (dropQueued_) tryDrop();
    }

    const JellyEvents events = game_.update(dt);
    react(events);

    if (phase_ == Phase::Ready) {
        if (events.full || game_.danger() > 0.3f) fillDemo();
    } else if (events.full) {
        shake_ = 0.35f;
        finishRun();
    }
}

void JellyJarScreen::drawJar(Renderer& r) {
    const float w = Game::kWidth, h = Game::kHeight, c = Game::kCorner;
    r.rect({0.0f, -24.0f, w, h - c + 24.0f}, theme::kSurface);
    r.roundRect({0.0f, h - 2.0f * c, w, 2.0f * c}, c, theme::kSurface);

    // Dashed danger line, pulsing red while something sits above it.
    const float danger = game_.danger();
    const bool alarm = danger > 0.02f && phase_ != Phase::Ready;
    const float pulse = 0.6f + 0.4f * std::sin(time_ * (8.0f + danger * 10.0f));
    const Color line = alarm ? theme::kDanger.alpha(pulse) : theme::kTextFaint.alpha(0.45f);
    for (int i = 0; i < 17; ++i) r.rect({i * 40.0f + 2.0f, -3.0f, 16.0f, alarm ? 6.0f : 4.0f}, line);
}

void JellyJarScreen::drawGuide(Renderer& r) {
    const float radius = Game::tierRadius(game_.current());
    const float x = Game::clampX(aimX_, radius);
    int partner = -1;
    const float y = game_.landingY(x, radius, &partner);
    const bool twin = partner >= 0 && game_.jellies()[partner].tier == game_.current();
    const Color color = jelly::color(game_.current());

    for (float dot = Game::kDropY + radius + 26.0f; dot < y - radius - 8.0f; dot += 34.0f) {
        r.ellipse({x, dot}, 5.0f, 5.0f, color.alpha(0.45f));
    }
    r.ring({x, y}, radius - 2.0f, twin ? 5.0f : 3.0f, color.alpha(twin ? 0.9f : 0.30f));
    if (twin) {
        const Jelly& other = game_.jellies()[partner];
        const float grow = 6.0f + 4.0f * std::sin(time_ * 9.0f);
        r.ring(other.position, other.radius + grow, 5.0f, theme::kText.alpha(0.75f));
    }
}

void JellyJarScreen::drawJellies(Renderer& r) {
    const Vec2 watch{aimX_, Game::kDropY};
    for (int i = 0; i < Game::kCapacity; ++i) {
        const Jelly& j = game_.jellies()[i];
        if (!j.alive) continue;

        jelly::Face face;
        face.squash = j.wobble * std::cos(j.wobbleTime * 22.0f);
        // Each leans its own way a little, and into its movement.
        face.tilt = ((i * 37) % 11 - 5) * 0.028f + clampf(j.velocity.x / 1400.0f, -0.4f, 0.4f);
        const bool falling = j.velocity.y > 260.0f;
        face.look = falling ? Vec2{0.0f, 0.8f} : normalize(watch - j.position);
        face.blink = std::fmod(time_ + i * 1.73f, 4.3f) < 0.12f;
        if (phase_ == Phase::Over) face.mood = jelly::Mood::Dizzy;
        else if (j.overTime > 0.25f) face.mood = jelly::Mood::Worried;

        jelly::draw(r, j.position, j.radius, j.tier, face);
    }
}

void JellyJarScreen::drawDropper(Renderer& r) {
    const float radius = Game::tierRadius(game_.current());
    const bool playing = phase_ == Phase::Playing || phase_ == Phase::Paused;
    const bool jammed = game_.jammed();
    // A jammed dropper rattles.
    const float x = Game::clampX(aimX_, radius) + (jammed ? std::sin(time_ * 50.0f) * 6.0f : 0.0f);
    r.line({20.0f, kRailY}, {Game::kWidth - 20.0f, kRailY}, 6.0f, theme::kSurfaceHigh);
    r.roundRect({x - 34.0f, kRailY - 14.0f, 68.0f, 28.0f}, 14.0f, jammed ? theme::kDanger : kGlass);

    const bool ready = game_.ready();
    const float pop = easeOutCubic(reload_ / Game::kDropDelay);
    if (ready) r.line({x, kRailY + 12.0f}, {x, Game::kDropY - radius}, 4.0f, kGlass);
    jelly::Face face;
    face.look = {0.0f, 0.8f};
    face.blink = std::fmod(time_, 3.1f) < 0.12f;
    r.push();
    r.fade(ready ? 1.0f : 0.55f);
    jelly::draw(r, {x, Game::kDropY + std::sin(time_ * 4.0f) * 3.0f},
                radius * (0.5f + 0.5f * pop), game_.current(), face);
    r.pop();

    // Say why, and what to do about it.
    if (playing && jammed) {
        const float cx = clampf(x, 190.0f, Game::kWidth - 190.0f);
        r.text(TextStyle::Label, "Jammed! Stop tapping", cx, kRailY - 44.0f, theme::kDanger,
               Align::Center);
    }
}

void JellyJarScreen::drawEffects(Renderer& r) {
    for (const Popup& p : popups_) {
        if (p.age >= 0.35f) continue;
        const float t = p.age / 0.35f;
        r.glow(p.at, Game::tierRadius(p.tier) * (1.6f + t), theme::kText.alpha(0.55f * (1.0f - t)));
    }
    particles_.draw(r);
    if (phase_ == Phase::Ready) return;
    for (const Popup& p : popups_) {
        if (p.age >= kPopupTime) continue;
        const float t = p.age / kPopupTime;
        const float y = p.at.y - 30.0f - easeOutCubic(t) * 80.0f;
        const float alpha = saturate((1.0f - t) * 2.5f);
        char text[32];
        std::snprintf(text, sizeof(text), "+%d", p.points);
        // A dark copy behind keeps the number readable on any colour.
        const TextStyle style = p.chain > 1 ? TextStyle::Heading : TextStyle::Label;
        r.text(style, text, p.at.x + 3.0f, y + 3.0f, theme::kBackground.alpha(alpha * 0.8f),
               Align::Center);
        r.text(style, text, p.at.x, y, (p.chain > 1 ? theme::kGold : theme::kText).alpha(alpha),
               Align::Center);
    }
}

void JellyJarScreen::drawWorld(Renderer& r) {
    r.push();
    float dx = 0.0f, dy = 0.0f;
    // The rumble lasts longer than a knock, so it is scaled by its own measure.
    const float force = std::max(shake_, rumble_ * 0.75f);
    if (force > 0.0f) {
        dx = std::sin(time_ * 61.0f) * force * 40.0f;
        dy = std::cos(time_ * 47.0f) * force * 30.0f;
    }
    r.translate(jarX_ + dx, kJarY + dy);
    drawJar(r);
    if (phase_ == Phase::Playing || phase_ == Phase::Paused) drawGuide(r);
    drawJellies(r);
    drawGlass(r);
    if (phase_ != Phase::Over) drawDropper(r);
    drawEffects(r);

    const float danger = game_.danger();
    if (phase_ == Phase::Playing && danger > 0.3f) {
        char text[8];
        std::snprintf(text, sizeof(text), "%d",
                      static_cast<int>(std::ceil((1.0f - danger) * Game::kOverLimit)));
        r.text(TextStyle::Display, text, Game::kWidth * 0.5f, 74.0f, theme::kDanger, Align::Center);
    }
    r.pop();
}

void JellyJarScreen::drawSizeWheel(Renderer& r, const Rect& card) {
    ui::panel(r, card);
    const Vec2 center{card.cx(), card.cy() + 6.0f};
    r.text(TextStyle::Caption, "SIZES", center.x, center.y, theme::kTextFaint, Align::Center);
    const int reached = sizeReached();
    for (int i = 0; i < Game::kTiers; ++i) {
        const Vec2 at = center + fromAngle(-kPi * 0.5f + kTau * i / Game::kTiers) * 166.0f;
        const float radius = 17.0f + i * 2.9f;
        if (i <= reached) jelly::draw(r, at, radius, i);
        else jelly::drawLocked(r, at, radius);
        if (i == game_.biggest() && i >= Game::kDropTiers) r.ring(at, radius + 8.0f, 4.0f, accent_);
    }
}

void JellyJarScreen::drawHud(Renderer& r) {
    if (phase_ == Phase::Over) return;
    char text[32];
    r.push();
    r.fade(saturate(hudFade_ * 2.0f - 1.0f));

    r.text(TextStyle::Caption, "SCORE", 96.0f, 96.0f, theme::kTextFaint);
    std::snprintf(text, sizeof(text), "%d", static_cast<int>(shownScore_ + 0.5f));
    const float fit = std::min(1.0f, 440.0f / r.textWidth(TextStyle::Display, text));
    r.text(TextStyle::Display, text, 96.0f, 188.0f, theme::kText, Align::Left, fit);
    ui::stat(r, "BEST", std::max(best(), game_.score()), 96.0f, 296.0f, Align::Left, accent_);

    if (game_.chain() > 1) {
        std::snprintf(text, sizeof(text), "CHAIN \xC3\x97%d", Game::chainMultiplier(game_.chain()));
        r.text(TextStyle::Title, text, 96.0f, 488.0f, theme::kGold);
        r.roundRect({96.0f, 546.0f, 300.0f, 12.0f}, 6.0f, theme::kSurfaceHigh);
        r.roundRect({96.0f, 546.0f, 300.0f * game_.chainLeft(), 12.0f}, 6.0f, theme::kGold);
    }
    if (newSize_ > 0.0f) {
        r.text(TextStyle::Heading, "NEW SIZE!", 96.0f, 660.0f,
               accent_.alpha(saturate(newSize_ * 2.0f)));
    }

    if (phase_ == Phase::Playing) {
        ui::hints(r, 330.0f, 952.0f, {{"<>", "Aim"}, {"OK", "Drop"}});
        ui::hints(r, 330.0f, 1018.0f, {{"^", "Shake"}, {"v", "Swap"}});
    }

    const Rect nextCard{kSideX, 64.0f, kSideWidth, 224.0f};
    ui::panel(r, nextCard);
    r.text(TextStyle::Caption, "NEXT", nextCard.x + 32.0f, nextCard.y + 40.0f, theme::kTextFaint);
    jelly::draw(r, {nextCard.cx(), nextCard.cy() + 14.0f}, Game::tierRadius(game_.next()),
                game_.next());

    const Rect shakeCard{kSideX, 312.0f, kSideWidth, 150.0f};
    const float charge = game_.charge();
    const bool full = charge >= 1.0f;
    ui::panel(r, shakeCard);
    if (full) {
        const float pulse = 0.5f + 0.5f * std::sin(time_ * 6.0f);
        r.roundRectOutline(shakeCard.inset(2.0f), theme::kRadius - 2.0f, 4.0f,
                           accent_.alpha(0.35f + 0.65f * pulse));
    }
    r.text(TextStyle::Caption, "SHAKE", shakeCard.x + 32.0f, shakeCard.y + 44.0f, theme::kTextFaint);
    r.text(TextStyle::Caption, full ? "Press UP" : "Merge to charge", shakeCard.right() - 32.0f,
           shakeCard.y + 44.0f, full ? accent_ : theme::kTextDim, Align::Right);
    const Rect bar{shakeCard.x + 32.0f, shakeCard.y + 86.0f, shakeCard.w - 64.0f, 28.0f};
    r.roundRect(bar, 14.0f, theme::kSurfaceHigh);
    if (charge > 0.0f) {
        r.roundRect({bar.x, bar.y, std::max(bar.h, bar.w * charge), bar.h}, 14.0f,
                    full ? accent_ : accent_.alpha(0.6f));
    }

    drawSizeWheel(r, {kSideX, 486.0f, kSideWidth, 530.0f});
    r.pop();
}

void JellyJarScreen::drawReady(Renderer& r) {
    const Rect card = drawTitleCard(r, "Merge twins. Grow the biggest jelly.");
    drawBest(r, card, card.y + 320.0f);

    r.text(TextStyle::Caption, "BIGGEST", card.right() - 180.0f, card.y + 320.0f, theme::kTextFaint,
           Align::Center);
    const Vec2 biggest{card.right() - 180.0f, card.y + 400.0f};
    const int made = app_.save().get(kTopKey, -1);
    if (made < 0) jelly::drawLocked(r, biggest, 58.0f);
    else jelly::draw(r, biggest, 58.0f, made);

    const char* rows[4] = {"Aim with LEFT and RIGHT, OK to drop",
                           "Two alike fuse into a bigger one",
                           "Set up one drop to merge many times",
                           "Don't let the jar fill past the line"};
    float y = card.y + 512.0f;
    for (int i = 0; i < 4; ++i, y += 58.0f) {
        r.ellipse({card.x + 66.0f, y}, 11.0f, 11.0f, jelly::color(i * 2));
        r.text(TextStyle::Caption, rows[i], card.x + 96.0f, y, theme::kText);
    }
    drawTitleFooter(r, card, nullptr, nullptr);
}

void JellyJarScreen::drawOver(Renderer& r) {
    // The result sits to the right so the full jar stays visible.
    const Rect card = drawModal(r, 640.0f, 700.0f, 1400.0f, 0.0f);
    char text[32];
    r.text(TextStyle::Heading, "Jar's Full!", card.cx(), card.y + 100.0f, theme::kText,
           Align::Center);
    std::snprintf(text, sizeof(text), "%d", score());
    r.text(TextStyle::Display, text, card.cx(), card.y + 224.0f, accent_, Align::Center);
    if (newBest_) {
        r.text(TextStyle::Body, "NEW BEST", card.cx(), card.y + 330.0f, theme::kGold, Align::Center);
    } else {
        std::snprintf(text, sizeof(text), "Best %d", best());
        r.text(TextStyle::Body, text, card.cx(), card.y + 330.0f, theme::kTextDim, Align::Center);
    }

    const float left = card.cx() - 140.0f, right = card.cx() + 140.0f;
    r.text(TextStyle::Caption, "BIGGEST", left, card.y + 408.0f, theme::kTextFaint, Align::Center);
    jelly::draw(r, {left, card.y + 500.0f}, 56.0f, game_.biggest());
    r.text(TextStyle::Caption, "BEST CHAIN", right, card.y + 408.0f, theme::kTextFaint,
           Align::Center);
    std::snprintf(text, sizeof(text), "\xC3\x97%d", Game::chainMultiplier(game_.bestChain()));
    r.text(TextStyle::Title, text, right, card.y + 500.0f, theme::kText, Align::Center);

    if (phaseTime_ >= kRetryDelay) {
        ui::hints(r, card.cx(), card.bottom() - 60.0f, {{"OK", "Retry"}, {"BACK", "Title"}});
    }
}
