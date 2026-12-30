#pragma once

#include "games/orbit_hop/orbit_hop_art.h"
#include "games/orbit_hop/orbit_hop_game.h"
#include "ui/fx.h"
#include "ui/game_screen.h"
#include "ui/goals.h"

class OrbitHopScreen : public GameScreen {
public:
    explicit OrbitHopScreen(App& app);
    ~OrbitHopScreen() override;

private:
    static constexpr int kTrail = 24;

    void start() override;
    void showReady() override;
    void tick(float dt) override;
    void playKey(Key key, bool down) override;
    void readyKey(Key key) override;
    void onPause() override;
    void drawWorld(Renderer& r) override;
    void drawHud(Renderer& r) override;
    void drawReady(Renderer& r) override;
    void drawOver(Renderer& r) override;
    int score() const override { return game_.score(); }
    const char* bestKey() const override { return "ORBIT_HIGHSCORE"; }

    void restart();
    void handle(const OrbitEvents& events, bool demo);
    void recordReach();  // the distance record
    // `all` also records what a showing banner was holding back.
    void checkGoals(bool all = false);
    void music(float level);
    int ship() const;
    void drawSpace(Renderer& r);
    void drawAim(Renderer& r);
    void drawShip(Renderer& r);
    float demoShift() const;

    OrbitHopGame game_;
    Fx fx_;
    Goals goals_;
    Vec2 trail_[kTrail]{};
    int trailHead_ = 0;
    float time_ = 0.0f;
    float wait_ = 0.0f;  // the demo's patience
    float shake_ = 0.0f;
    float flash_ = 0.0f;
    float railFlash_[2] = {};
    float zoneFade_ = 1.0f;
    float banner_ = 99.0f;  // seconds since the banner appeared
    char bannerTop_[32] = {};
    const char* bannerText_ = "";
    int zone_ = 0;
    int zoneFrom_ = 0;
    int launches_ = 0;
    const char* toast_ = nullptr;
    float toastAge_ = 99.0f;
    const char* ending_ = "";
};
