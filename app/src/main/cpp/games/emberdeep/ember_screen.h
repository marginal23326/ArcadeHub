#pragma once

#include <atomic>
#include <cmath>
#include <memory>
#include <thread>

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
        int relic = -1;   // Relic, -1 for none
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
    // The record is the fastest win, in milliseconds: lower is better.
    int score() const override { return static_cast<int>(std::lround(game_.time() * 1000.0f)); }
    const char* bestKey() const override { return "DEEP_BEST_TIME"; }
    void commitBest() override;

    // A world growing on its own thread. That thread touches nothing here but
    // `world` and the two flags, so the game and the save stay this thread's
    // alone. Dropping a Growth stops its thread and waits for it.
    struct Growth {
        World world;
        std::atomic<bool> stop{false}, done{false};
        std::thread thread;
        ~Growth() {
            stop = true;
            if (thread.joinable()) thread.join();
        }
    };

    void reset();
    void grow();  // load or begin the run asked for, its world now grown
    void react();
    // Plays only during a run, and not again within `gap` seconds.
    void sound(Sfx id, float volume = 1.0f, float pitch = 1.0f, float gap = 0.05f);
    void heroSounds();
    void updateMusic(float level = 1.0f);
    void store();
    void follow(float dt, bool snap);
    Effect& effect(Cue cue, Vec2 at, float life);
    void say(const char* text, Color color);

    void drawTitle(Renderer& r);
    void drawEffects(Renderer& r);
    void drawHeroAndAllies(Renderer& r);
    // Charted tiles inside `view` (in tiles), drawn `scale` pixels each from `origin`.
    void drawMap(Renderer& r, Vec2 origin, float scale, const Rect& view, bool full);
    Rect chartedBounds() const;  // in tiles
    void drawTravel(Renderer& r);
    bool openTravel();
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
    float time_ = 0.0f, shake_ = 0.0f, flash_ = 0.0f, run_ = 0.0f, squash_ = 0.0f;
    float freeze_ = 0.0f;  // a held breath when a slam lands
    float wings_ = 1.0f, glide_ = 0.0f;  // since the air jump; how far the glider is open
    float heard_[static_cast<int>(Sfx::Count)] = {};  // when each sound last played
    int stride_ = 0;       // footfalls of the current walk
    int glimStreak_ = 0;   // motes gathered in a row, each a little higher
    float wasHealing_ = 0.0f, wasRecalling_ = 0.0f, wasHushed_ = 0.0f;
    float regionBlend_ = 1.0f;
    int region_ = 0, lastRegion_ = 0;
    float regionWait_ = 0.0f;  // borders wander, so a new land has to last
    bool growing_ = false;     // a run is asked for and its world is not ready
    bool resuming_ = false;    // that run is the saved one
    uint32_t seed_ = 0;        // and this is its seed
    std::unique_ptr<Growth> growth_;  // empty if the game already has the world
    bool travel_ = false;      // choosing a bell to ride to
    int travelPick_ = 0;

    const char* toast_ = "";
    char toastText_[64] = {};
    Color toastColor_;
    float toastTime_ = 0.0f;

    int cursor_ = 0;          // upgrade card under the cursor
    float choiceTime_ = 0.0f;
    float cardFocus_[3] = {};  // how far each card has risen to the cursor, 0 to 1
    int menu_ = 0;            // title screen: 0 continue, 1 new run
    bool confirmErase_ = false;
    float victoryTime_ = 0.0f;
    bool dirty_ = false;      // progress not yet written
};
