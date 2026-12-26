#pragma once

#include <vector>

#include "games/block_stack/block_stack_game.h"
#include "ui/game_screen.h"

class BlockStackScreen : public GameScreen {
public:
    explicit BlockStackScreen(App& app);

private:
    struct Offcut {
        StackBlock block;
        StackArc arc;
        float y;       // classic: height; orbit: radius
        float speed;
        float age;
        int side;
        Color color;
    };

    void start() override;
    void showReady() override;
    void tick(float dt) override;
    void playKey(Key key, bool down) override;
    void readyKey(Key key) override;
    void drawWorld(Renderer& r) override;
    void drawHud(Renderer& r) override;
    void drawReady(Renderer& r) override;
    void drawOver(Renderer& r) override;
    int score() const override { return game_.height(); }
    const char* bestKey() const override;

    void reset();
    void drawTower(Renderer& r);
    void drawRings(Renderer& r);
    static Color pieceColor(int level);

    BlockStackGame game_;
    StackMode mode_ = StackMode::Classic;
    std::vector<Offcut> offcuts_;

    float viewX_ = 1380.0f;  // screen x of the tower's axis
    float camera_ = 0.0f;    // world height at the focus line
    float zoom_ = 1.0f;
    float flash_ = 0.0f;     // perfect-drop ripple
    float shake_ = 0.0f;
    DropResult lastResult_ = DropResult::Trimmed;
};
