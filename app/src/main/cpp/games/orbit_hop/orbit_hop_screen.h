#pragma once

#include "games/orbit_hop/orbit_hop_art.h"
#include "games/orbit_hop/orbit_hop_game.h"
#include "ui/mission_screen.h"

class OrbitHopScreen : public MissionScreen {
public:
    explicit OrbitHopScreen(App& app);

private:
    static constexpr int kTrail = 24;

    void start() override;
    void showReady() override;
    void tick(float dt) override;
    void playKey(Key key, bool down) override;
    void drawWorld(Renderer& r) override;
    void drawHud(Renderer& r) override;
    int score() const override { return game_.score(); }
    const char* bestKey() const override { return "ORBIT_HIGHSCORE"; }
    int reach() const override { return game_.height(); }
    void checkGoals(bool all = false) override;
    void music(float level) override;
    void drawSkinPreview(Renderer& r, const Rect& box) override;
    const char* overHeading() const override { return ending_; }
    std::array<Tally, 3> tallies() const override;

    void restart();
    void handle(const OrbitEvents& events, bool demo);
    void drawSpace(Renderer& r);
    void drawAim(Renderer& r);
    void drawShip(Renderer& r);
    float demoShift() const;

    OrbitHopGame game_;
    Vec2 trail_[kTrail]{};
    int trailHead_ = 0;
    float wait_ = 0.0f;  // the demo's patience
    float railFlash_[2] = {};
    int launches_ = 0;
    const char* ending_ = "";
};
