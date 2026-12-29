#pragma once

#include "games/emberdeep/ember_game.h"
#include "ui/game_screen.h"
#include "ui/particles.h"

class EmberScreen : public GameScreen {
public:
    explicit EmberScreen(App& app);
    ~EmberScreen() override;

private:
    static constexpr int kEffects = 32;

    struct Effect {
        Cue cue = Cue::Jump;
        Vec2 at, to;  // world pixels
        float value = 0.0f;
        float age = 0.0f, life = 0.0f;
    };

    // Something new was found; the game holds still until it is read.
    struct Banner {
        bool open = false;
        int ability = 0;  // Ability bit, 0 for none
        int art = -1;     // Art, -1 for none
        float age = 0.0f;
    };

    void start() override;
    void showReady() override;
    bool mayStart() override;
    void tick(float dt) override;
    void playKey(Key key, bool down) override;
    void readyKey(Key key) override;
    void onPause() override;
    bool resumes(Key key) const override { return key == Key::Ok || key == Key::Num0; }
    void drawWorld(Renderer& r) override;
    void drawHud(Renderer& r) override;
    void drawReady(Renderer& r) override;
    void drawPause(Renderer& r) override;
    void drawOver(Renderer& r) override;
    int score() const override { return game_.score(); }
    const char* bestKey() const override { return "DEEP_BEST"; }

    void reset();
    void startDemo();
    void demo(float dt);
    void react();
    // Plays only during a run, and not again within `gap` seconds.
    void sound(Sfx id, float volume = 1.0f, float pitch = 1.0f, float gap = 0.05f);
    void heroSounds();
    void updateMusic(float level = 1.0f);
    void watchFrameRate(float dt);
    void store();
    void follow(float dt, bool snap);
    Effect& effect(Cue cue, Vec2 at, float life);
    void say(const char* text, Color color);

    void drawEffects(Renderer& r);
    void drawHeroAndAllies(Renderer& r);
    void drawMap(Renderer& r, Vec2 origin, Vec2 cell, int firstRow, int rows, bool full);
    void drawHotbar(Renderer& r);
    void drawChoices(Renderer& r);
    void drawBanner(Renderer& r);

    EmberGame game_;
    Particles particles_;
    Effect effects_[kEffects];
    int nextEffect_ = 0;
    Banner banner_;

    Vec2 camera_;  // top left corner of the view, in tiles
    float footing_ = 0.0f, lookDown_ = 0.0f;  // where the hero last stood; extra view below
    Vec2 trail_[5];
    float trailAlpha_ = 0.0f;
    // Scenery steps down, and stays down, if frames keep being missed.
    int detail_ = 2, slowFrames_ = 0, timedFrames_ = 0;
    float timed_ = 0.0f;
    float time_ = 0.0f, shake_ = 0.0f, flash_ = 0.0f, run_ = 0.0f, squash_ = 0.0f;
    float heard_[static_cast<int>(Sfx::Count)] = {};  // when each sound last played
    int stride_ = 0;       // footfalls of the current walk
    int glimStreak_ = 0;   // motes gathered in a row, each a little higher
    float wasHealing_ = 0.0f, wasRecalling_ = 0.0f, wasHushed_ = 0.0f;
    float regionBlend_ = 1.0f;
    int region_ = 0, lastRegion_ = 0;

    const char* toast_ = "";
    char toastText_[64] = {};
    Color toastColor_;
    float toastTime_ = 0.0f;

    int cursor_ = 0;          // upgrade card under the cursor
    float choiceTime_ = 0.0f;
    int menu_ = 0;            // title screen: 0 continue, 1 new run
    bool confirmErase_ = false;
    float demoTime_ = 0.0f, demoTurn_ = 0.0f;
    int demoDirection_ = 1;
    float victoryTime_ = 0.0f;
    bool dirty_ = false;      // progress not yet written
};
