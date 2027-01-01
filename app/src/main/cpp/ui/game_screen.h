#pragma once

#include "app/app.h"
#include "app/screen.h"
#include "ui/widgets.h"

// The flow every game shares:
//   Ready --OK--> Playing --BACK--> Paused --OK--> Playing
//   Playing --(run ends)--> Over --OK--> Playing
// BACK always goes one level up: Paused/Over -> Ready -> Hub.
class GameScreen : public Screen {
public:
    enum class Phase { Ready, Playing, Paused, Over };

    GameScreen(App& app, const char* title, Color accent);

    void update(float dt) final;
    void draw(Renderer& r) final;
    void onKey(Key key, bool down) final;
    void onSuspend() final;

protected:
    virtual void start() = 0;                        // begin a new run
    virtual void showReady() {}                      // returned to the title state
    virtual void tick(float dt) = 0;                 // every frame unless paused
    virtual void playKey(Key key, bool down) = 0;    // input while playing
    virtual void readyKey(Key) {}                    // input on the title screen
    virtual bool mayStart() { return true; }         // OK on the title screen
    virtual void drawWorld(Renderer& r) = 0;
    virtual void drawHud(Renderer&) {}               // while a run is on screen
    virtual void drawReady(Renderer& r) = 0;
    virtual void drawOver(Renderer& r);
    virtual void onPause() {}  // just paused, or about to lose the foreground
    virtual void drawPause(Renderer& r);
    virtual bool resumes(Key key) const { return key == Key::Ok; }
    virtual int score() const = 0;
    virtual const char* bestKey() const = 0;         // save key of the high score

    void pause();
    void finishRun(bool sting = true);  // ends the run and records the score
    int best() const { return app_.save().get(bestKey()); }
    virtual void commitBest();  // keeps score() if it beats the saved best

    // Jolts whatever is drawn next by up to `reach * amount` on each axis.
    void shakeScreen(Renderer& r, float reach, float amount);

    // Title screen: a card on the left (returned), the game's preview on the right.
    Rect drawTitleCard(Renderer& r, const char* tagline);
    void drawBest(Renderer& r, const Rect& card, float y);
    void drawTitleFooter(Renderer& r, const Rect& card, const char* arrows, const char* arrowLabel);

    // Results card lines: the record `y` below its top, and, once a retry is
    // accepted, the buttons `lift` above its bottom.
    void drawRecordLine(Renderer& r, const Rect& card, float y);
    void drawRetryHints(Renderer& r, const Rect& card, float lift, const char* retry = "Retry");

    // Centred card used by the pause and game-over states.
    Rect drawModal(Renderer& r, float width, float height, float centerX = Renderer::kWidth * 0.5f,
                   float dim = 0.6f);

    App& app_;
    const char* title_;
    Color accent_;
    Phase phase_ = Phase::Ready;
    float phaseTime_ = 0.0f;  // seconds since the last phase change
    bool newBest_ = false;

    // Retry is ignored for this long, so a late press does not skip the result.
    static constexpr float kRetryDelay = 0.6f;

private:
    void setPhase(Phase phase);
    void beginRun();
    void showTitle();  // leaves a paused or finished run
};
