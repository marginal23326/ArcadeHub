#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "app/screen.h"
#include "audio/mixer.h"
#include "core/rng.h"
#include "gfx/renderer.h"
#include "storage/save_data.h"

// Services the host (Android, or a desktop harness) provides.
class AssetSource {
public:
    virtual ~AssetSource() = default;
    virtual std::vector<uint8_t> load(const char* path) = 0;
};

// Owns the shared services and the active screen. Not thread safe: everything
// except Mixer::render runs on the game thread.
class App {
public:
    bool init(AssetSource& assets, const std::string& savePath, const std::string& legacyPath,
              uint32_t seed);

    void handleKey(const KeyEvent& event);
    void update(float dt);
    void draw(int framebufferWidth, int framebufferHeight);
    void suspend();

    Renderer& renderer() { return renderer_; }
    Mixer& mixer() { return mixer_; }
    SaveData& save() { return save_; }
    Rng& rng() { return rng_; }

    bool held(Key key) const { return held_[static_cast<int>(key)]; }
    void open(ScreenId id) { pending_ = id; hasPending_ = true; }  // applied after the frame

    bool soundEnabled() const { return save_.get("SOUND", 1) != 0; }
    void setSoundEnabled(bool enabled);
    bool fpsEnabled() const { return save_.get("SHOW_FPS", 0) != 0; }
    void setFpsEnabled(bool enabled) { save_.set("SHOW_FPS", enabled ? 1 : 0); }

    void requestExit() { exitRequested_ = true; }
    bool takeExitRequest();

private:
    void applyPending();

    Renderer renderer_;
    Mixer mixer_;
    SaveData save_;
    Rng rng_;
    std::unique_ptr<Screen> screen_;
    ScreenId pending_ = ScreenId::Hub;
    bool hasPending_ = false;
    bool exitRequested_ = false;
    bool held_[static_cast<int>(Key::Count)] = {};

    float fpsTime_ = 0.0f;
    int fpsFrames_ = 0;
    int fps_ = 0;
};
