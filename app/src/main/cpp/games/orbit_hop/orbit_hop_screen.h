#pragma once

#include "games/orbit_hop/orbit_hop_game.h"
#include "ui/game_screen.h"
#include "ui/particles.h"

class OrbitHopScreen : public GameScreen {
public:
    explicit OrbitHopScreen(App& app);

private:
    static constexpr int kTrail = 18;

    void start() override;
    void showReady() override;
    void tick(float dt) override;
    void playKey(Key key, bool down) override;
    void drawWorld(Renderer& r) override;
    void drawHud(Renderer& r) override;
    void drawReady(Renderer& r) override;
    int score() const override { return game_.score(); }
    const char* bestKey() const override { return "ORBIT_HIGHSCORE"; }

    void restart();
    void drawPlanets(Renderer& r);
    void drawShip(Renderer& r);

    OrbitHopGame game_;
    Particles particles_;
    Vec2 trail_[kTrail]{};
    int trailHead_ = 0;
    float time_ = 0.0f;
    float praise_ = 0.0f;  // fades the "perfect" label
    Vec2 stars_[70]{};
};
