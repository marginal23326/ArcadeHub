#pragma once

#include "games/jelly_jar/jelly_jar_game.h"
#include "ui/game_screen.h"
#include "ui/particles.h"

class JellyJarScreen : public GameScreen {
public:
    explicit JellyJarScreen(App& app);

private:
    static constexpr int kPopups = 8;
    static constexpr float kPopupTime = 0.9f;

    // A merge: a flash of light and the points it earned.
    struct Popup {
        Vec2 at;
        int points = 0;
        int chain = 0;
        int tier = 0;
        float age = kPopupTime;
    };

    void start() override;
    void showReady() override;
    void tick(float dt) override;
    void playKey(Key key, bool down) override;
    void drawWorld(Renderer& r) override;
    void drawHud(Renderer& r) override;
    void drawReady(Renderer& r) override;
    void drawOver(Renderer& r) override;
    int score() const override { return game_.score(); }
    const char* bestKey() const override { return "JELLY_HIGHSCORE"; }

    void restart();
    void fillDemo();
    void autopilot(float dt);
    void steer(float dt);
    void tryDrop();
    void react(const JellyEvents& events);

    void drawJar(Renderer& r);
    void drawGuide(Renderer& r);
    void drawJellies(Renderer& r);
    void drawDropper(Renderer& r);
    void drawEffects(Renderer& r);
    void drawSizeWheel(Renderer& r, const Rect& card);
    int sizeReached() const;  // largest size ever made

    JellyJarGame game_;
    Particles particles_;
    Popup popups_[kPopups];
    int nextPopup_ = 0;

    float aimX_ = JellyJarGame::kWidth * 0.5f;
    float holdTime_ = 0.0f;   // how long an arrow has been held
    bool dropQueued_ = false; // OK pressed while the dropper was reloading
    float reload_ = 0.0f;     // since the last drop, for the pop-in of the next jelly

    float demoTarget_ = JellyJarGame::kWidth * 0.5f;
    float demoWait_ = 0.0f;

    float time_ = 0.0f;
    float jarX_;
    float shake_ = 0.0f;
    float rumble_ = 0.0f;  // the jar rocking after the player's own shake
    float thudWait_ = 0.0f;   // keeps landing sounds from piling up
    float newSize_ = 0.0f;    // shows the "new size" banner while positive
    float shownScore_ = 0.0f; // the counter rolls up to the score
    float hudFade_ = 0.0f;    // the panels appear once the jar is out of their way
};
