#pragma once

#include "app/app.h"
#include "app/screen.h"

class HubScreen : public Screen {
public:
    explicit HubScreen(App& app);

    void update(float dt) override;
    void draw(Renderer& r) override;
    void onKey(Key key, bool down) override;

private:
    static constexpr int kGames = 4;

    void drawCard(Renderer& r, int index);

    App& app_;
    int selected_;
    bool onSettings_ = false;
    int setting_ = 0;  // 0 sound, 1 FPS counter
    float focus_[kGames] = {};
    float time_ = 0.0f;
};
