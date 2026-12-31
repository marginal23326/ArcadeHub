#include "ui/mission_screen.h"

#include <algorithm>
#include <cstdio>

MissionScreen::MissionScreen(App& app, const char* title, Color accent, const Style& style, const Goal* goals,
                             int goalCount)
    : GameScreen(app, title, accent), style_(style), goals_(goals, goalCount, style.goalsKey) {}

MissionScreen::~MissionScreen() { app_.mixer().music(Music::Count); }

int MissionScreen::skin() const {
    return std::max(0, std::min(app_.save().get(style_.skinKey), kSkins - 1));
}

void MissionScreen::readyKey(Key key) {
    if (key != Key::Left && key != Key::Right) return;
    const int done = goals_.completed(app_.save());
    int next = skin();
    for (int i = 0; i < kSkins; ++i) {
        next = (next + (key == Key::Right ? 1 : kSkins - 1)) % kSkins;
        if (done >= kUnlockAt[next]) break;
    }
    app_.mixer().play(next == skin() ? Sfx::Error : Sfx::Select);
    app_.save().set(style_.skinKey, next);
}

void MissionScreen::recordReach() { app_.save().raise(style_.recordKey, reach()); }

void MissionScreen::onPause() {
    checkGoals(true);  // the run may be quit from here
    recordReach();
    music(style_.pauseMusic);
}

void MissionScreen::endRun() {
    checkGoals(true);
    recordReach();
    finishRun(false);  // the death sound stands in for the jingle
}

void MissionScreen::award(const int* stats, bool all) {
    if (!all && toasting()) return;
    const char* latest = nullptr;
    while (const char* done = goals_.check(stats, app_.save())) {
        latest = done;
        if (!all) break;
    }
    if (!latest) return;
    toast_ = latest;
    toastAge_ = 0.0f;
    app_.mixer().play(Sfx::EmberChoice);
}

void MissionScreen::resetEffects() {
    fx_.clear();
    shake_ = flash_ = 0.0f;
    zone_ = zoneFrom_ = 0;
    zoneFade_ = 1.0f;
    banner_ = toastAge_ = 99.0f;
    toast_ = nullptr;
}

void MissionScreen::tickEffects(float dt) {
    time_ += dt;
    toastAge_ += dt;
    banner_ += dt;
    fx_.update(dt);
    shake_ = std::max(0.0f, shake_ - dt);
    flash_ = std::max(0.0f, flash_ - dt * 1.6f);
    zoneFade_ = std::min(1.0f, zoneFade_ + dt * style_.zoneFadeRate);
}

void MissionScreen::enterZone(int zone) {
    zoneFrom_ = zone_;
    zone_ = zone;
    zoneFade_ = 0.0f;
}

void MissionScreen::showBanner(const char* top, const char* headline) {
    std::snprintf(bannerTop_, sizeof(bannerTop_), "%s", top);
    bannerText_ = headline;
    banner_ = 0.0f;
}

void MissionScreen::drawBanners(Renderer& r) {
    if (banner_ < style_.bannerSeconds && phase_ == Phase::Playing) {
        const float alpha = saturate(banner_ * 5.0f) * saturate((style_.bannerSeconds - banner_) * 3.0f);
        const float slide = (1.0f - easeOutCubic(banner_ * 3.0f)) * 120.0f;
        r.text(TextStyle::Caption, bannerTop_, 960.0f - slide, style_.bannerY, style_.bannerColor.alpha(alpha),
               Align::Center);
        r.text(TextStyle::Title, bannerText_, 960.0f + slide, style_.bannerY + 56.0f, theme::kWhite.alpha(alpha),
               Align::Center);
    }
    ui::goalToast(r, toast_, toastAge_, accent_);
}

void MissionScreen::drawReady(Renderer& r) {
    const Rect card = drawTitleCard(r, style_.tagline);
    const float x = card.x + 56.0f;
    drawBest(r, card, card.y + 298.0f);
    const std::string record = std::to_string(app_.save().get(style_.recordKey)) + style_.recordUnit;
    ui::stat(r, style_.recordLabel, record, x + 320.0f, card.y + 298.0f, Align::Left, theme::kText, TextStyle::Title);

    goals_.draw(r, app_.save(), x, card.y + 436.0f, card.w - 112.0f, accent_);

    // The skin picker, with the next one to unlock.
    const int done = goals_.completed(app_.save());
    const Rect box{x, card.y + 612.0f, card.w - 112.0f, 108.0f};
    r.roundRect(box, 20.0f, theme::kSurfaceHigh);
    drawSkinPreview(r, box);
    r.text(TextStyle::Label, style_.skinName(skin()), box.x + style_.skinTextX, box.y + 38.0f, theme::kText);
    int next = 0;
    while (next < kSkins && done >= kUnlockAt[next]) ++next;
    char text[48];
    if (next < kSkins) {
        std::snprintf(text, sizeof(text), "%s: %d more missions", style_.skinName(next), kUnlockAt[next] - done);
    } else {
        std::snprintf(text, sizeof(text), "%s", style_.allUnlocked);
    }
    r.text(TextStyle::Caption, text, box.x + style_.skinTextX, box.y + 78.0f, theme::kTextDim);
    ui::chevron(r, {box.right() - 78.0f, box.cy()}, 18.0f, kPi, accent_);
    ui::chevron(r, {box.right() - 36.0f, box.cy()}, 18.0f, 0.0f, accent_);

    drawTitleFooter(r, card, "<>", style_.skinNoun);
}

void MissionScreen::drawOver(Renderer& r) {
    // Let the wreck be seen before the card covers it.
    if (phaseTime_ < 0.4f) return;
    const Rect card = drawModal(r, style_.resultsWidth, 720.0f);
    r.text(TextStyle::Heading, overHeading(), card.cx(), card.y + 92.0f, theme::kText, Align::Center);
    const float count = easeOutCubic((phaseTime_ - 0.4f) * 1.6f);
    char text[16];
    std::snprintf(text, sizeof(text), "%d", static_cast<int>(score() * count + 0.5f));
    r.text(TextStyle::Display, text, card.cx(), card.y + 204.0f, accent_, Align::Center);
    drawRecordLine(r, card, 300.0f);

    const float left = card.x + 80.0f, third = (card.w - 160.0f) / 3.0f;
    const std::array<Tally, 3> figures = tallies();
    for (int i = 0; i < 3; ++i) {
        ui::stat(r, figures[i].label, figures[i].value, left + third * (i + 0.5f), card.y + 354.0f, Align::Center);
    }
    goals_.draw(r, app_.save(), left, card.y + 472.0f, card.w - 160.0f, accent_);
    ui::goalToast(r, toast_, toastAge_, accent_);
    drawRetryHints(r, card, 52.0f, style_.retryLabel);
}
