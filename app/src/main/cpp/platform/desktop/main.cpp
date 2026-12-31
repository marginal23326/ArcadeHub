// Desktop host, for trying the games on a PC. It plays the part of
// platform/android/main.cpp with an SDL window, keyboard and audio.
#define SDL_MAIN_HANDLED
#include <SDL.h>

#include <cstdio>
#include <string>
#include <vector>

#include "app/app.h"

#ifdef _WIN32
#include <windows.h>

#include "GLES2/gl2.h"
#else
#include <unistd.h>
#endif

namespace {

class FileAssets : public AssetSource {
public:
    explicit FileAssets(std::string root) : root_(std::move(root)) {}

    std::vector<uint8_t> load(const char* path) override {
        std::vector<uint8_t> data;
        FILE* file = std::fopen((root_ + path).c_str(), "rb");
        if (!file) return data;
        std::fseek(file, 0, SEEK_END);
        data.resize(static_cast<size_t>(std::ftell(file)));
        std::fseek(file, 0, SEEK_SET);
        if (std::fread(data.data(), 1, data.size(), file) != data.size()) data.clear();
        std::fclose(file);
        return data;
    }

private:
    std::string root_;
};

bool exists(const std::string& path) {
    SDL_RWops* file = SDL_RWFromFile(path.c_str(), "rb");
    if (file) SDL_RWclose(file);
    return file != nullptr;
}

bool mapKey(SDL_Keycode code, Key& key) {
    switch (code) {
        case SDLK_UP:
        case SDLK_w: key = Key::Up; return true;
        case SDLK_DOWN:
        case SDLK_s: key = Key::Down; return true;
        case SDLK_LEFT:
        case SDLK_a: key = Key::Left; return true;
        case SDLK_RIGHT:
        case SDLK_d: key = Key::Right; return true;
        case SDLK_RETURN:
        case SDLK_KP_ENTER:
        case SDLK_SPACE: key = Key::Ok; return true;
        case SDLK_ESCAPE:
        case SDLK_BACKSPACE: key = Key::Back; return true;
        case SDLK_m: key = Key::Menu; return true;
        default: break;
    }
    int digit = -1;
    if (code >= SDLK_0 && code <= SDLK_9) digit = code - SDLK_0;
    if (code >= SDLK_KP_1 && code <= SDLK_KP_9) digit = code - SDLK_KP_1 + 1;
    if (code == SDLK_KP_0) digit = 0;
    if (digit < 0) return false;
    key = static_cast<Key>(static_cast<int>(Key::Num0) + digit);
    return true;
}

// Paths relative to the program's folder work whatever characters are in it.
void enterProgramFolder() {
#ifdef _WIN32
    wchar_t path[MAX_PATH];
    const DWORD length = GetModuleFileNameW(nullptr, path, MAX_PATH);
    if (length == 0 || length >= MAX_PATH) return;
    if (wchar_t* slash = wcsrchr(path, L'\\')) {
        *slash = 0;
        SetCurrentDirectoryW(path);
    }
#else
    if (char* path = SDL_GetBasePath()) {
        if (chdir(path) != 0) SDL_Log("could not enter %s", path);
        SDL_free(path);
    }
#endif
}

constexpr int kSampleRate = 48000;

void playAudio(void* mixer, Uint8* out, int bytes) {
    static_cast<Mixer*>(mixer)->render(reinterpret_cast<int16_t*>(out), bytes / 4, kSampleRate);
}

int fail(const char* message) {
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "ArcadeHub", message, nullptr);
    return 1;
}

}  // namespace

int main(int, char**) {
    SDL_SetMainReady();
    SDL_SetHint("SDL_WINDOWS_DPI_AWARENESS", "permonitorv2");  // no blurry scaling
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO) != 0) return fail(SDL_GetError());

#ifdef _WIN32
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 1);
#else
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
#endif
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 16);  // lets the renderer skip hidden pixels
    SDL_Window* window = SDL_CreateWindow("ArcadeHub", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                                          1280, 720,
                                          SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI);
    if (!window) return fail(SDL_GetError());
    SDL_GLContext context = SDL_GL_CreateContext(window);
    if (!context) return fail(SDL_GetError());
#ifdef _WIN32
    if (!loadGlFunctions()) return fail("This graphics driver lacks OpenGL 2.1.");
#endif
    SDL_GL_SetSwapInterval(1);

    // Assets and the save file live beside the program. A build from the repo
    // has no copy there and reads the source assets.
    enterProgramFolder();
    const std::string assetRoot = exists("assets/font.bin") ? "assets/" : ARCADEHUB_ASSETS "/";

    FileAssets assets(assetRoot);
    App app;
    if (!app.init(assets, "arcadehub.sav", "", static_cast<uint32_t>(SDL_GetPerformanceCounter()))) {
        return fail("Could not load the assets folder.");
    }
    if (!app.renderer().createGl()) return fail("Could not set up OpenGL.");

    SDL_AudioSpec want{};
    want.freq = kSampleRate;
    want.format = AUDIO_S16SYS;
    want.channels = 2;
    want.samples = 512;
    want.callback = playAudio;
    want.userdata = &app.mixer();
    const SDL_AudioDeviceID audio = SDL_OpenAudioDevice(nullptr, 0, &want, nullptr, 0);
    if (audio) SDL_PauseAudioDevice(audio, 0);

    // The TV runs at 60 Hz, so the games do here too, whatever the monitor does.
    const double step = 1.0 / 60.0;
    double pending = step;
    Uint64 previous = SDL_GetPerformanceCounter();
    bool running = true;
    while (running) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_QUIT) running = false;
            if (event.type == SDL_WINDOWEVENT && event.window.event == SDL_WINDOWEVENT_FOCUS_LOST) {
                app.suspend();  // pauses a run, as leaving the app on the TV does
            }
            if (event.type != SDL_KEYDOWN && event.type != SDL_KEYUP) continue;
            const bool down = event.type == SDL_KEYDOWN;
            if (down && event.key.repeat) continue;
            if (event.key.keysym.sym == SDLK_F11) {
                if (down) {
                    const bool full = SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN_DESKTOP;
                    SDL_SetWindowFullscreen(window, full ? 0 : SDL_WINDOW_FULLSCREEN_DESKTOP);
                }
                continue;
            }
            Key key;
            if (mapKey(event.key.keysym.sym, key)) app.handleKey({key, down});
        }
        if (app.takeExitRequest()) running = false;

        const Uint64 now = SDL_GetPerformanceCounter();
        pending += static_cast<double>(now - previous) / SDL_GetPerformanceFrequency();
        previous = now;
        if (pending < step * 0.9) {  // a little slack keeps a 60 Hz monitor even
            SDL_Delay(1);
            continue;
        }
        if (pending > step * 4) pending = step;  // after a stall, do not race
        do {
            app.update(static_cast<float>(step));
            pending -= step;
        } while (pending >= step * 0.9);

        int width = 0, height = 0;
        SDL_GL_GetDrawableSize(window, &width, &height);
        app.draw(width, height);
        SDL_GL_SwapWindow(window);
    }

    app.suspend();  // writes the save file
    if (audio) SDL_CloseAudioDevice(audio);
    app.renderer().destroyGl(false);
    SDL_GL_DeleteContext(context);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
