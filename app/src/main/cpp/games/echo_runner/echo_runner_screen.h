#pragma once

#include "games/echo_runner/echo_runner_art.h"
#include "games/echo_runner/echo_runner_game.h"
#include "ui/mission_screen.h"

class EchoRunnerScreen : public MissionScreen {
public:
    explicit EchoRunnerScreen(App& app);

private:
    static constexpr int kHistory = 16;

    void start() override;
    void showReady() override;
    void tick(float dt) override;
    void playKey(Key key, bool down) override;
    void drawWorld(Renderer& r) override;
    void drawHud(Renderer& r) override;
    int score() const override { return game_.score(); }
    const char* bestKey() const override { return "ECHO_HIGHSCORE"; }
    int reach() const override { return game_.metres(); }
    void checkGoals(bool all = false) override;
    void music(float level) override;
    void drawSkinPreview(Renderer& r, const Rect& box) override;
    const char* overHeading() const override { return "Wiped Out"; }
    std::array<Tally, 3> tallies() const override;

    void autopilot();
    void handle(const EchoEvents& events, bool demo);
    echoart::Pose pose(int age) const;
    void drawRunners(Renderer& r);
    void drawHints(Renderer& r);

    EchoRunnerGame game_;
    echoart::Pose history_[kHistory]{};
    int head_ = 0;
    float stride_ = 0.0f;  // run cycle
    float blend_ = 0.0f;   // 0 real .. 1 echo, for colour transitions
    bool wasEcho_ = false;
};
