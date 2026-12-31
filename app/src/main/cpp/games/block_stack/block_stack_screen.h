#pragma once

#include <vector>

#include "games/block_stack/block_stack_game.h"
#include "games/block_stack/stack_art.h"
#include "ui/game_screen.h"

class BlockStackScreen : public GameScreen {
public:
    explicit BlockStackScreen(App& app);

private:
    // A loose piece: a trimmed edge, a missed floor or rubble.
    struct Debris {
        float x, y, z;  // tower: world; crane: world x and y
        float vx, vy, vz;
        float width, height, depth;
        float angle, spin, age;
        bool aboutX;
        int side;
        Color color;
        stack::Look look;
    };
    enum class Mote { Spark, Dust, Resident };
    // Particles and popups live in the mode's own space; see anchor().
    struct Particle {
        Mote kind;
        Vec2 position, velocity;
        float age, life, size;
        Color color;
    };
    // What a popup shows. None of them needs reading.
    enum class Badge { Points, Stars, Grown, Heart, Net, Time, Trophy, Topple };
    struct Popup {
        Vec2 position;
        Badge badge;
        int value;
        float age, size;
        Color color;
    };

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
    const char* bestKey() const override;
    const char* floorKey() const;
    const char* zoneKey() const;

    void reset();
    void runDemo(float dt);
    // Sounds and effects for whatever a drop or a landing decided.
    void react(const DropOutcome& out, const StackBlock& moved);
    void celebrate(const DropOutcome& out, Vec2 where, float spread);
    void spawnDebris(const DropOutcome& out, int level);
    void burst(Vec2 where, int count, float speed, Color color, Mote kind);
    void popup(Vec2 where, Badge badge, int value = 0, float size = 1.0f, Color color = theme::kText);
    void chooseSelected();
    void updateEffects(float dt);
    void updateCamera(float dt);

    // Where the newest floor sits, in the mode's own space.
    Vec2 topPoint() const;
    // Screen position of that space's origin.
    Vec2 anchor() const;
    stack::Look lookOf(int index, Special special, Grade grade) const;

    void drawTower(Renderer& r);
    void drawCrane(Renderer& r);
    void drawEffects(Renderer& r);
    void drawPopup(Renderer& r, const Popup& p, Vec2 at);
    void drawSpecialBadge(Renderer& r, Vec2 center, Special special);
    void drawZoneProgress(Renderer& r);
    void drawBalance(Renderer& r);
    void drawBlueprints(Renderer& r);
    void drawBanner(Renderer& r);

    BlockStackGame game_;
    StackMode mode_ = StackMode::Tower;
    std::vector<Debris> debris_;
    std::vector<Particle> particles_;
    std::vector<Popup> popups_;

    float time_ = 0.0f;
    float viewX_ = 1380.0f;  // screen x of the build's axis
    float camera_ = 0.0f;    // world height scrolled
    float cameraX_ = 0.0f;   // crane: horizontal follow
    float zoom_ = 1.0f;
    float flash_ = 0.0f;  // perfect-drop ripple
    float shake_ = 0.0f;
    float squash_ = 0.0f;  // the newest floor settling
    float settleX_ = 0.0f;  // what is left of a quake's push after a drop
    float settleZ_ = 0.0f;
    float bannerAge_ = 10.0f;
    float blueprintAge_ = 0.0f;
    int selected_ = 1;
    int skyFrom_ = 0;
    int skyTo_ = 0;
    float skyBlend_ = 1.0f;

    int floorRecord_ = 0;  // before this run
    bool passedRecord_ = false;

    bool demo_ = true;
    float demoWait_ = 0.0f;
    float demoAim_ = 0.0f;
    float demoError_ = 0.0f;
};
