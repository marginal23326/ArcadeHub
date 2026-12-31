#pragma once

#include <array>
#include <string>

#include "ui/fx.h"
#include "ui/game_screen.h"
#include "ui/goals.h"

// What Echo Runner and Orbit Hop share: missions, the skins they unlock, a
// distance record and zones announced by a banner.
class MissionScreen : public GameScreen {
public:
    static constexpr int kSkins = 5;

    // Everything about the shared screens that differs between the two games.
    struct Style {
        const char* tagline;
        const char* goalsKey;
        const char* skinKey;
        const char* skinNoun;  // what the arrows pick on the title card
        const char* (*skinName)(int);
        const char* allUnlocked;
        float skinTextX;  // clears the preview in the skin picker
        const char* recordKey;
        const char* recordLabel;
        const char* recordUnit;
        const char* retryLabel;
        float resultsWidth;
        Color bannerColor;  // of the small line
        float bannerY;      // centre of the small line; the headline sits below
        float bannerSeconds;
        float zoneFadeRate;
        float pauseMusic;  // volume
    };

    ~MissionScreen() override;

protected:
    // One of the three figures on the results card.
    struct Tally {
        const char* label;
        std::string value;
    };

    MissionScreen(App& app, const char* title, Color accent, const Style& style, const Goal* goals, int goalCount);

    virtual void music(float level) = 0;
    virtual int reach() const = 0;  // this run's distance
    // Hands this run's statistics to award().
    virtual void checkGoals(bool all = false) = 0;
    virtual void drawSkinPreview(Renderer& r, const Rect& box) = 0;
    virtual const char* overHeading() const = 0;
    virtual std::array<Tally, 3> tallies() const = 0;

    void onPause() override;
    void readyKey(Key key) override;
    void drawReady(Renderer& r) override;
    void drawOver(Renderer& r) override;

    int skin() const;
    // `all` also records what a showing toast was holding back.
    void award(const int* stats, bool all);
    bool toasting() const { return toastAge_ < ui::kToastSeconds; }
    void endRun();  // the player died
    void resetEffects();
    void tickEffects(float dt);
    void enterZone(int zone);  // starts the scenery cross-fade
    void showBanner(const char* top, const char* headline);
    void drawBanners(Renderer& r);  // the zone banner and the mission toast

    Fx fx_;
    float time_ = 0.0f;
    float shake_ = 0.0f;
    float flash_ = 0.0f;
    int zone_ = 0;
    int zoneFrom_ = 0;
    float zoneFade_ = 1.0f;

private:
    static constexpr int kUnlockAt[kSkins] = {0, 3, 6, 10, 15};  // missions completed

    void recordReach();

    const Style& style_;
    Goals goals_;
    float banner_ = 99.0f;  // seconds since the banner appeared
    char bannerTop_[32] = {};
    const char* bannerText_ = "";
    const char* toast_ = nullptr;
    float toastAge_ = 99.0f;
};
