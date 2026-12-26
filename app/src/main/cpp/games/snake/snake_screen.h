#pragma once

#include "games/snake/ai_player.h"
#include "games/snake/snake_game.h"
#include "ui/game_screen.h"
#include "ui/particles.h"

class SnakeScreen : public GameScreen {
public:
    explicit SnakeScreen(App& app);

private:
    static constexpr int kHistory = 10;  // turns kept for the replay
    static constexpr int kRows = 4;      // rows of settings on the title screen

    void start() override;
    void showReady() override;
    void tick(float dt) override;
    void playKey(Key key, bool down) override;
    void readyKey(Key key) override;
    void drawWorld(Renderer& r) override;
    void drawHud(Renderer& r) override;
    void drawReady(Renderer& r) override;
    void drawOver(Renderer& r) override;
    int score() const override;
    const char* bestKey() const override { return bestKey_; }

    void think();
    void takeTurn();
    void remember();
    void drawBoard(Renderer& r, const Board& board, Vec2 origin, float cell, float progress);
    void drawSnake(Renderer& r, const Snake& s, int side, Vec2 origin, float cell, float progress);
    void drawPlayerPanel(Renderer& r, int side, float x);
    void drawBotStats(Renderer& r, int side, float x, float y);
    void drawCountdown(Renderer& r);
    const char* name(int side) const;
    void recordKey(char (&key)[64], const char* kind) const;
    int record(const char* kind) const;

    AiPlayer ai_;
    BotMove bot_[2];  // the answers behind the last turn
    Board board_;
    Board history_[kHistory];
    int historyCount_ = 0;
    int historyNext_ = 0;
    Particles particles_;

    // Settings, remembered between sessions.
    bool botsOnly_ = false;
    int level_ = 3;
    int map_ = 0;
    int speed_ = 0;
    int row_ = 0;
    char bestKey_[64] = {};

    Dir queued_[2]{};
    int queuedCount_ = 0;
    float delay_ = 0.45f;  // seconds per turn
    float turnTime_ = 0.45f;  // length of the turn being waited for
    float elapsed_ = 0.0f;
    float replayTime_ = 0.0f;
    float shake_ = 0.0f;
    float time_ = 0.0f;
    Outcome outcome_ = Outcome::Running;
};
