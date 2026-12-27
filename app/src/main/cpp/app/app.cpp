#include "app/app.h"

#include <cstdio>

#include "games/block_stack/block_stack_screen.h"
#include "games/echo_runner/echo_runner_screen.h"
#include "games/emberdeep/ember_screen.h"
#include "games/hub/hub_screen.h"
#include "games/jelly_jar/jelly_jar_screen.h"
#include "games/orbit_hop/orbit_hop_screen.h"
#include "games/snake/snake_screen.h"
#include "ui/theme.h"

namespace {

std::unique_ptr<Screen> makeScreen(ScreenId id, App& app) {
    switch (id) {
        case ScreenId::Hub: return std::make_unique<HubScreen>(app);
        case ScreenId::JellyJar: return std::make_unique<JellyJarScreen>(app);
        case ScreenId::BlockStack: return std::make_unique<BlockStackScreen>(app);
        case ScreenId::EchoRunner: return std::make_unique<EchoRunnerScreen>(app);
        case ScreenId::OrbitHop: return std::make_unique<OrbitHopScreen>(app);
        case ScreenId::Snake: return std::make_unique<SnakeScreen>(app);
        case ScreenId::Emberdeep: return std::make_unique<EmberScreen>(app);
    }
    return std::make_unique<HubScreen>(app);
}

struct SfxFile {
    Sfx id;
    const char* path;
};

constexpr SfxFile kSounds[] = {
    {Sfx::Select, "sfx/select.wav"},       {Sfx::Error, "sfx/error.wav"},
    {Sfx::Place, "sfx/place.wav"},         {Sfx::Perfect, "sfx/perfect.wav"},
    {Sfx::Swoosh, "sfx/swoosh.wav"},       {Sfx::Attach, "sfx/attach.wav"},
    {Sfx::Pop, "sfx/pop.wav"},
    {Sfx::GameOver1, "sfx/gameover1.wav"}, {Sfx::GameOver2, "sfx/gameover2.wav"},
    {Sfx::GameOver3, "sfx/gameover3.wav"}, {Sfx::GameOver4, "sfx/gameover4.wav"},
};

}  // namespace

bool App::init(AssetSource& assets, const std::string& savePath, const std::string& legacyPath,
               uint32_t seed) {
    rng_.reseed(seed);
    if (!renderer_.font().parse(assets.load("font.bin"))) return false;
    for (const SfxFile& sound : kSounds) mixer_.load(sound.id, assets.load(sound.path));
    save_.open(savePath, legacyPath);

    mixer_.setEnabled(soundEnabled());
    screen_ = makeScreen(ScreenId::Hub, *this);
    return true;
}

void App::setSoundEnabled(bool enabled) {
    save_.set("SOUND", enabled ? 1 : 0);
    mixer_.setEnabled(enabled);
}

void App::handleKey(const KeyEvent& event) {
    held_[static_cast<int>(event.key)] = event.down;
    if (event.key == Key::Menu) {
        if (event.down) setFpsEnabled(!fpsEnabled());
    } else {
        screen_->onKey(event.key, event.down);
    }
    applyPending();
}

void App::update(float dt) {
    fpsTime_ += dt;
    ++fpsFrames_;
    if (fpsTime_ >= 1.0f) {
        fps_ = static_cast<int>(fpsFrames_ / fpsTime_ + 0.5f);
        fpsTime_ = 0.0f;
        fpsFrames_ = 0;
    }
    screen_->update(clampf(dt, 0.0f, 0.05f));  // never jump far after a hitch
    applyPending();
}

void App::draw(int framebufferWidth, int framebufferHeight) {
    renderer_.beginFrame(framebufferWidth, framebufferHeight, theme::kBackground);
    screen_->draw(renderer_);
    if (fpsEnabled()) {
        char text[16];
        std::snprintf(text, sizeof(text), "%d FPS", fps_);
        renderer_.text(TextStyle::Caption, text, 24.0f, 28.0f, theme::kTextFaint);
    }
    renderer_.endFrame();
}

void App::suspend() {
    screen_->onSuspend();
    for (bool& key : held_) key = false;
    save_.flush();
}

bool App::takeExitRequest() {
    const bool requested = exitRequested_;
    exitRequested_ = false;
    return requested;
}

void App::applyPending() {
    if (!hasPending_) return;
    hasPending_ = false;
    screen_ = makeScreen(pending_, *this);
    save_.flush();
}
