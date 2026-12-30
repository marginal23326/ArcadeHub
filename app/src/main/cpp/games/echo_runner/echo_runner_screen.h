#pragma once

#include "games/echo_runner/echo_runner_art.h"
#include "games/echo_runner/echo_runner_game.h"
#include "ui/fx.h"
#include "ui/game_screen.h"
#include "ui/goals.h"

class EchoRunnerScreen : public GameScreen {
public:
    explicit EchoRunnerScreen(App& app);
    ~EchoRunnerScreen() override;

private:
    static constexpr int kHistory = 16;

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
    const char* bestKey() const override { return "ECHO_HIGHSCORE"; }

    void autopilot();
    void handle(const EchoEvents& events, bool demo);
    void recordReach();  // the distance record
    // `all` also records what a showing banner was holding back.
    void checkGoals(bool all = false);
    void music(float level);
    int skin() const;
    echoart::Pose pose(int age) const;
    void drawRunners(Renderer& r);
    void drawHints(Renderer& r);

    EchoRunnerGame game_;
    Fx fx_;
    Goals goals_;
    echoart::Pose history_[kHistory]{};
    int head_ = 0;
    float time_ = 0.0f;
    float stride_ = 0.0f;  // run cycle
    float blend_ = 0.0f;   // 0 real .. 1 echo, for colour transitions
    float shake_ = 0.0f;
    float flash_ = 0.0f;
    float zoneFade_ = 1.0f;
    float banner_ = 99.0f;  // seconds since the banner appeared
    const char* bannerTop_ = "";
    const char* bannerText_ = "";
    char bannerBuffer_[32] = {};
    int zone_ = 0;
    int zoneFrom_ = 0;
    const char* toast_ = nullptr;
    float toastAge_ = 99.0f;
    bool wasEcho_ = false;
};
