// Android entry point (android.app.NativeActivity).
//
// The main thread only receives lifecycle callbacks and remote key presses and
// hands them to the game thread, which owns the app, GL and audio.
#include <android/asset_manager.h>
#include <android/input.h>
#include <android/keycodes.h>
#include <android/log.h>
#include <android/looper.h>
#include <android/native_activity.h>
#include <android/window.h>

#include <chrono>
#include <condition_variable>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "app/app.h"
#include "platform/android/audio_output.h"
#include "platform/android/egl_surface.h"

namespace {

class ApkAssets : public AssetSource {
public:
    explicit ApkAssets(AAssetManager* manager) : manager_(manager) {}

    std::vector<uint8_t> load(const char* path) override {
        std::vector<uint8_t> data;
        AAsset* asset = AAssetManager_open(manager_, path, AASSET_MODE_BUFFER);
        if (!asset) return data;
        data.resize(static_cast<size_t>(AAsset_getLength(asset)));
        const int read = AAsset_read(asset, data.data(), data.size());
        if (read != static_cast<int>(data.size())) data.clear();
        AAsset_close(asset);
        return data;
    }

private:
    AAssetManager* manager_;
};

bool mapKey(int32_t code, Key& key) {
    switch (code) {
        case AKEYCODE_DPAD_UP:
        case AKEYCODE_W: key = Key::Up; return true;
        case AKEYCODE_DPAD_DOWN:
        case AKEYCODE_S: key = Key::Down; return true;
        case AKEYCODE_DPAD_LEFT:
        case AKEYCODE_A: key = Key::Left; return true;
        case AKEYCODE_DPAD_RIGHT:
        case AKEYCODE_D: key = Key::Right; return true;
        case AKEYCODE_DPAD_CENTER:
        case AKEYCODE_ENTER:
        case AKEYCODE_NUMPAD_ENTER:
        case AKEYCODE_SPACE:
        case AKEYCODE_BUTTON_A: key = Key::Ok; return true;
        case AKEYCODE_BACK:
        case AKEYCODE_ESCAPE:
        case AKEYCODE_BUTTON_B: key = Key::Back; return true;
        case AKEYCODE_MENU: key = Key::Menu; return true;
        default: break;
    }
    // Number keys, from the top row or a number pad.
    int digit = -1;
    if (code >= AKEYCODE_0 && code <= AKEYCODE_9) digit = code - AKEYCODE_0;
    if (code >= AKEYCODE_NUMPAD_0 && code <= AKEYCODE_NUMPAD_9) digit = code - AKEYCODE_NUMPAD_0;
    if (digit < 0) return false;
    key = static_cast<Key>(static_cast<int>(Key::Num0) + digit);
    return true;
}

struct NativeApp {
    ANativeActivity* activity = nullptr;
    AInputQueue* inputQueue = nullptr;  // main thread only
    std::thread thread;

    std::mutex mutex;
    std::condition_variable wake;  // main -> game
    std::condition_variable ack;   // game -> main
    // Everything below is guarded by `mutex`.
    ANativeWindow* window = nullptr;       // wanted
    ANativeWindow* boundWindow = nullptr;  // in use by the game thread
    bool resumed = false;                  // wanted
    bool active = false;                   // applied by the game thread
    bool focusLost = false;
    bool quit = false;
    std::vector<KeyEvent> keys;

    void run();
};

void NativeApp::run() {
    ApkAssets assets(activity->assetManager);
    const std::string files = activity->internalDataPath;
    const auto seed = static_cast<uint32_t>(
        std::chrono::steady_clock::now().time_since_epoch().count());

    App app;
    const bool initialised = app.init(assets, files + "/arcadehub.sav",
                                      files + "/../shared_prefs/ArcadeHubPrefs.xml", seed);
    if (!initialised) {
        __android_log_print(ANDROID_LOG_ERROR, "ArcadeHub", "could not load assets");
        ANativeActivity_finish(activity);
    }

    AudioOutput audio(app.mixer());
    EglSurfaceHolder egl;
    bool glReady = false;
    auto previous = std::chrono::steady_clock::now();
    std::vector<KeyEvent> events;

    for (;;) {
        bool wantResumed;
        bool lostFocus;
        {
            std::unique_lock<std::mutex> lock(mutex);
            // Sleep unless there is something to do.
            wake.wait(lock, [this] {
                return quit || window != boundWindow || resumed != active || focusLost ||
                       !keys.empty() || (active && boundWindow);
            });
            if (quit) break;
            if (window != boundWindow) {
                egl.detach();
                boundWindow = window;
                previous = std::chrono::steady_clock::now();
                ack.notify_all();
            }
            wantResumed = resumed;
            lostFocus = focusLost;
            focusLost = false;
            events.swap(keys);
        }

        if (initialised) {
            for (const KeyEvent& event : events) app.handleKey(event);
            if (lostFocus) app.suspend();
            if (app.takeExitRequest()) ANativeActivity_finish(activity);
        }
        events.clear();

        if (wantResumed != active) {
            if (wantResumed) {
                if (initialised) audio.start();
                previous = std::chrono::steady_clock::now();
            } else {
                if (initialised) app.suspend();  // also writes the save file
                audio.stop();
            }
            std::lock_guard<std::mutex> lock(mutex);
            active = wantResumed;
            ack.notify_all();
        }

        // A new window, or recovering from a failure. Only this thread writes
        // boundWindow, and the window stays valid until it is released above.
        if (initialised && boundWindow && !egl.ready()) {
            bool newContext = false;
            if (egl.attach(boundWindow, &newContext) && newContext) {
                app.renderer().destroyGl(true);
                glReady = app.renderer().createGl();
                if (!glReady) egl.destroy();  // start over on the next pass
            }
        }

        if (!active || !glReady || !egl.ready()) {
            // Nothing to draw. Do not spin if the surface could not be created.
            if (active && boundWindow) std::this_thread::sleep_for(std::chrono::milliseconds(100));
            continue;
        }

        const auto now = std::chrono::steady_clock::now();
        const float dt = std::chrono::duration<float>(now - previous).count();
        previous = now;

        audio.recover(dt);
        app.update(dt);
        app.draw(egl.width(), egl.height());
        if (!egl.swap()) {
            app.renderer().destroyGl(true);
            egl.destroy();  // rebuilt on the next pass
            glReady = false;
        }
    }

    if (initialised) app.suspend();
    audio.stop();
    if (glReady && egl.ready()) app.renderer().destroyGl(false);
    egl.destroy();
}

NativeApp* self(ANativeActivity* activity) { return static_cast<NativeApp*>(activity->instance); }

int onInputReady(int, int, void* data) {
    auto* app = static_cast<NativeApp*>(data);
    AInputEvent* event = nullptr;
    while (app->inputQueue && AInputQueue_getEvent(app->inputQueue, &event) >= 0) {
        if (AInputQueue_preDispatchEvent(app->inputQueue, event)) continue;
        int handled = 0;
        Key key;
        if (AInputEvent_getType(event) == AINPUT_EVENT_TYPE_KEY &&
            mapKey(AKeyEvent_getKeyCode(event), key)) {
            handled = 1;
            const int32_t action = AKeyEvent_getAction(event);
            const bool press = action == AKEY_EVENT_ACTION_DOWN && AKeyEvent_getRepeatCount(event) == 0;
            if (press || action == AKEY_EVENT_ACTION_UP) {
                std::lock_guard<std::mutex> lock(app->mutex);
                app->keys.push_back({key, press});
                app->wake.notify_one();
            }
        }
        AInputQueue_finishEvent(app->inputQueue, event, handled);
    }
    return 1;  // keep receiving
}

void onInputQueueCreated(ANativeActivity* activity, AInputQueue* queue) {
    NativeApp* app = self(activity);
    app->inputQueue = queue;
    AInputQueue_attachLooper(queue, ALooper_forThread(), ALOOPER_POLL_CALLBACK, onInputReady, app);
}

void onInputQueueDestroyed(ANativeActivity* activity, AInputQueue* queue) {
    AInputQueue_detachLooper(queue);
    self(activity)->inputQueue = nullptr;
}

void onWindowCreated(ANativeActivity* activity, ANativeWindow* window) {
    NativeApp* app = self(activity);
    std::lock_guard<std::mutex> lock(app->mutex);
    app->window = window;
    app->wake.notify_one();
}

// The window must not be used after this returns, so wait for the game thread.
void onWindowDestroyed(ANativeActivity* activity, ANativeWindow*) {
    NativeApp* app = self(activity);
    std::unique_lock<std::mutex> lock(app->mutex);
    app->window = nullptr;
    app->wake.notify_one();
    app->ack.wait(lock, [app] { return app->boundWindow == nullptr; });
}

void setResumed(ANativeActivity* activity, bool resumed) {
    NativeApp* app = self(activity);
    std::unique_lock<std::mutex> lock(app->mutex);
    app->resumed = resumed;
    app->wake.notify_one();
    // Pausing waits, so scores are on disk before the process can be killed.
    if (!resumed) app->ack.wait(lock, [app] { return !app->active; });
}

void onResume(ANativeActivity* activity) { setResumed(activity, true); }
void onPause(ANativeActivity* activity) { setResumed(activity, false); }

void onFocusChanged(ANativeActivity* activity, int focused) {
    if (focused) return;
    NativeApp* app = self(activity);
    std::lock_guard<std::mutex> lock(app->mutex);
    app->focusLost = true;
    app->wake.notify_one();
}

void onDestroy(ANativeActivity* activity) {
    NativeApp* app = self(activity);
    {
        std::lock_guard<std::mutex> lock(app->mutex);
        app->quit = true;
        app->wake.notify_one();
    }
    app->thread.join();
    delete app;
    activity->instance = nullptr;
}

}  // namespace

extern "C" __attribute__((visibility("default"))) void ANativeActivity_onCreate(
    ANativeActivity* activity, void*, size_t) {
    auto* app = new NativeApp();
    app->activity = activity;
    activity->instance = app;

    ANativeActivityCallbacks* callbacks = activity->callbacks;
    callbacks->onResume = onResume;
    callbacks->onPause = onPause;
    callbacks->onDestroy = onDestroy;
    callbacks->onWindowFocusChanged = onFocusChanged;
    callbacks->onNativeWindowCreated = onWindowCreated;
    callbacks->onNativeWindowDestroyed = onWindowDestroyed;
    callbacks->onInputQueueCreated = onInputQueueCreated;
    callbacks->onInputQueueDestroyed = onInputQueueDestroyed;

    ANativeActivity_setWindowFlags(activity, AWINDOW_FLAG_FULLSCREEN | AWINDOW_FLAG_KEEP_SCREEN_ON, 0);
    app->thread = std::thread(&NativeApp::run, app);
}
