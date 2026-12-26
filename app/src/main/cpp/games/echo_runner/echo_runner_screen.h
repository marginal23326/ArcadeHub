#pragma once

#include "games/echo_runner/echo_runner_game.h"
#include "ui/game_screen.h"
#include "ui/particles.h"

class EchoRunnerScreen : public GameScreen {
public:
    explicit EchoRunnerScreen(App& app);

private:
    void start() override;
    void showReady() override;
    void tick(float dt) override;
    void playKey(Key key, bool down) override;
    void drawWorld(Renderer& r) override;
    void drawHud(Renderer& r) override;
    void drawReady(Renderer& r) override;
    int score() const override { return game_.score(); }
    const char* bestKey() const override { return "ECHO_HIGHSCORE"; }

    void autopilot();
    void drawObstacle(Renderer& r, const EchoObstacle& o);
    void drawRunner(Renderer& r);

    EchoRunnerGame game_;
    Particles particles_;
    float blend_ = 0.0f;  // 0 real .. 1 echo, for colour transitions
    float shake_ = 0.0f;
};
