#include "ui/game_screen.h"

#include <cstdio>

GameScreen::GameScreen(App& app, const char* title, Color accent)
    : app_(app), title_(title), accent_(accent) {}

void GameScreen::setPhase(Phase phase) {
    phase_ = phase;
    phaseTime_ = 0.0f;
}

void GameScreen::beginRun() {
    newBest_ = false;
    setPhase(Phase::Playing);
    start();
    app_.mixer().play(Sfx::Perfect, 1.05f);
}

void GameScreen::showTitle() {
    setPhase(Phase::Ready);
    showReady();
    app_.mixer().play(Sfx::Select);
}

void GameScreen::update(float dt) {
    if (phase_ == Phase::Paused) return;
    phaseTime_ += dt;
    tick(dt);
}

void GameScreen::onKey(Key key, bool down) {
    Mixer& mixer = app_.mixer();
    if (phase_ == Phase::Playing) {
        if (key == Key::Back) {
            if (down) pause();
        } else {
            playKey(key, down);
        }
        return;
    }
    if (!down) return;

    switch (phase_) {
        case Phase::Ready:
            if (key == Key::Ok) {
                if (mayStart()) beginRun();
            } else if (key == Key::Back) {
                mixer.play(Sfx::Select);
                app_.open(ScreenId::Hub);
            } else {
                readyKey(key);
            }
            break;
        case Phase::Paused:
            if (resumes(key)) {
                setPhase(Phase::Playing);
                mixer.play(Sfx::Select);
            } else if (key == Key::Back) {
                commitBest();
                showTitle();
            }
            break;
        case Phase::Over:
            if (key == Key::Ok && phaseTime_ >= kRetryDelay) {
                beginRun();
            } else if (key == Key::Back) {
                showTitle();
            }
            break;
        case Phase::Playing:
            break;
    }
}

void GameScreen::pause() {
    if (phase_ != Phase::Playing) return;
    setPhase(Phase::Paused);
    onPause();  // may cut running effects, so the click comes after
    app_.mixer().play(Sfx::Select);
}

void GameScreen::onSuspend() {
    if (phase_ == Phase::Playing) setPhase(Phase::Paused);
    if (phase_ == Phase::Paused) onPause();
    commitBest();
}

void GameScreen::commitBest() {
    if (phase_ == Phase::Ready) return;
    if (app_.save().raise(bestKey(), score())) newBest_ = true;
}

void GameScreen::finishRun(bool sting) {
    if (phase_ != Phase::Playing) return;
    setPhase(Phase::Over);
    commitBest();
    app_.save().flush();
    if (!sting) return;
    const int which = static_cast<int>(Sfx::GameOver1) + app_.rng().below(4);
    app_.mixer().play(static_cast<Sfx>(which));
}

void GameScreen::shakeScreen(Renderer& r, float reach, float amount) {
    if (amount <= 0.0f) return;
    Rng& rng = app_.rng();
    const float y = rng.range(-reach, reach) * amount;  // one at a time: argument order varies by compiler
    const float x = rng.range(-reach, reach) * amount;
    r.translate(x, y);
}

Rect GameScreen::drawModal(Renderer& r, float width, float height, float centerX, float dim) {
    r.fillScreen(theme::kBackground.alpha(dim));
    const Rect card{centerX - width * 0.5f, (Renderer::kHeight - height) * 0.5f, width, height};
    ui::panel(r, card);
    r.roundRect({card.cx() - 40.0f, card.y + 28.0f, 80.0f, 8.0f}, 4.0f, accent_);
    return card;
}

Rect GameScreen::drawTitleCard(Renderer& r, const char* tagline) {
    const Rect card{96.0f, 72.0f, 760.0f, 936.0f};
    ui::panel(r, card);
    r.roundRect({card.x + 56.0f, card.y + 56.0f, 80.0f, 8.0f}, 4.0f, accent_);
    r.text(TextStyle::Title, title_, card.x + 56.0f, card.y + 138.0f, theme::kText);
    r.text(TextStyle::Body, tagline, card.x + 56.0f, card.y + 224.0f, theme::kTextDim);
    return card;
}

void GameScreen::drawBest(Renderer& r, const Rect& card, float y) {
    ui::stat(r, "BEST", best(), card.x + 56.0f, y, Align::Left, accent_, TextStyle::Title);
}

void GameScreen::drawTitleFooter(Renderer& r, const Rect& card, const char* arrows,
                                 const char* arrowLabel) {
    const Rect button{card.x + 56.0f, card.bottom() - 188.0f, card.w - 112.0f, 88.0f};
    r.roundRect(button, 22.0f, accent_);
    r.text(TextStyle::Label, "Press OK to play", button.cx(), button.cy(), theme::kBackground,
           Align::Center);
    if (arrows) {
        ui::hints(r, card.cx(), card.bottom() - 48.0f, {{arrows, arrowLabel}, {"BACK", "Menu"}});
    } else {
        ui::hints(r, card.cx(), card.bottom() - 48.0f, {{"BACK", "Menu"}});
    }
}

void GameScreen::drawOver(Renderer& r) {
    const Rect card = drawModal(r, 640.0f, 520.0f);
    char text[32];
    r.text(TextStyle::Heading, "Game Over", card.cx(), card.y + 100.0f, theme::kText, Align::Center);
    std::snprintf(text, sizeof(text), "%d", score());
    r.text(TextStyle::Display, text, card.cx(), card.y + 232.0f, accent_, Align::Center);
    drawRecordLine(r, card, 344.0f);
    drawRetryHints(r, card, 60.0f);
}

void GameScreen::drawRecordLine(Renderer& r, const Rect& card, float y) {
    if (newBest_) {
        r.text(TextStyle::Body, "NEW BEST", card.cx(), card.y + y, theme::kGold, Align::Center);
        return;
    }
    char text[32];
    std::snprintf(text, sizeof(text), "Best %d", best());
    r.text(TextStyle::Body, text, card.cx(), card.y + y, theme::kTextDim, Align::Center);
}

void GameScreen::drawRetryHints(Renderer& r, const Rect& card, float lift, const char* retry) {
    if (phaseTime_ < kRetryDelay) return;
    ui::hints(r, card.cx(), card.bottom() - lift, {{"OK", retry}, {"BACK", "Title"}});
}

void GameScreen::drawPause(Renderer& r) {
    const Rect card = drawModal(r, 640.0f, 320.0f);
    r.text(TextStyle::Heading, "Paused", card.cx(), card.y + 112.0f, theme::kText, Align::Center);
    r.text(TextStyle::Body, title_, card.cx(), card.y + 172.0f, theme::kTextDim, Align::Center);
    ui::hints(r, card.cx(), card.bottom() - 60.0f, {{"OK", "Resume"}, {"BACK", "Quit run"}});
}

void GameScreen::draw(Renderer& r) {
    drawWorld(r);
    switch (phase_) {
        case Phase::Ready:
            drawReady(r);
            break;
        case Phase::Playing:
            drawHud(r);
            break;
        case Phase::Paused:
            drawHud(r);
            drawPause(r);
            break;
        case Phase::Over:
            drawHud(r);
            drawOver(r);
            break;
    }
}
