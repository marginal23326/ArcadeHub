#include "platform/android/egl_surface.h"

#include <android/log.h>

#include <vector>

namespace {
void logError(const char* what) {
    __android_log_print(ANDROID_LOG_ERROR, "ArcadeHub", "%s failed: 0x%x", what, eglGetError());
}

// The same colour format as `base`, plus a depth buffer for the renderer's opaque
// pass. Returns `base` if there is none; the renderer then draws without it.
EGLConfig withDepthBuffer(EGLDisplay display, EGLConfig base) {
    const EGLint attributes[] = {EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT,
                                 EGL_SURFACE_TYPE,    EGL_WINDOW_BIT,
                                 EGL_DEPTH_SIZE,      16,
                                 EGL_NONE};
    EGLint count = 0;
    if (!eglChooseConfig(display, attributes, nullptr, 0, &count) || count <= 0) return base;
    std::vector<EGLConfig> configs(static_cast<size_t>(count));
    if (!eglChooseConfig(display, attributes, configs.data(), count, &count)) return base;

    const EGLint same[] = {EGL_RED_SIZE,       EGL_GREEN_SIZE, EGL_BLUE_SIZE, EGL_ALPHA_SIZE,
                           EGL_SAMPLE_BUFFERS, EGL_CONFIG_CAVEAT};
    for (EGLint i = 0; i < count; ++i) {
        bool match = true;
        for (const EGLint key : same) {
            EGLint wanted = 0, found = 0;
            eglGetConfigAttrib(display, base, key, &wanted);
            eglGetConfigAttrib(display, configs[i], key, &found);
            match = match && wanted == found;
        }
        if (match) return configs[i];
    }
    return base;
}
}  // namespace

bool EglSurfaceHolder::attach(ANativeWindow* window, bool* newContext) {
    *newContext = false;
    if (display_ == EGL_NO_DISPLAY) {
        display_ = eglGetDisplay(EGL_DEFAULT_DISPLAY);
        if (display_ == EGL_NO_DISPLAY || !eglInitialize(display_, nullptr, nullptr)) {
            logError("eglInitialize");
            display_ = EGL_NO_DISPLAY;
            return false;
        }
        const EGLint attributes[] = {EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT,
                                     EGL_SURFACE_TYPE,    EGL_WINDOW_BIT,
                                     EGL_RED_SIZE,        8,
                                     EGL_GREEN_SIZE,      8,
                                     EGL_BLUE_SIZE,       8,
                                     EGL_NONE};
        EGLint count = 0;
        if (!eglChooseConfig(display_, attributes, &config_, 1, &count) || count == 0) {
            logError("eglChooseConfig");
            return false;
        }
        config_ = withDepthBuffer(display_, config_);
    }
    if (context_ == EGL_NO_CONTEXT) {
        const EGLint attributes[] = {EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE};
        context_ = eglCreateContext(display_, config_, EGL_NO_CONTEXT, attributes);
        if (context_ == EGL_NO_CONTEXT) {
            logError("eglCreateContext");
            return false;
        }
        *newContext = true;
    }

    EGLint format = 0;
    eglGetConfigAttrib(display_, config_, EGL_NATIVE_VISUAL_ID, &format);
    // Clear an earlier scaled size first, so the real window size is read back.
    ANativeWindow_setBuffersGeometry(window, 0, 0, format);
    const int windowWidth = ANativeWindow_getWidth(window);
    const int windowHeight = ANativeWindow_getHeight(window);
    if (windowWidth > 0 && windowHeight > kRenderHeight) {
        ANativeWindow_setBuffersGeometry(window, windowWidth * kRenderHeight / windowHeight,
                                         kRenderHeight, format);
    }

    surface_ = eglCreateWindowSurface(display_, config_, window, nullptr);
    if (surface_ == EGL_NO_SURFACE || !eglMakeCurrent(display_, surface_, surface_, context_)) {
        logError("eglCreateWindowSurface");
        destroy();  // the context may be lost too, so the next try starts over
        return false;
    }
    eglSwapInterval(display_, 1);  // vsync paces the game loop
    eglQuerySurface(display_, surface_, EGL_WIDTH, &width_);
    eglQuerySurface(display_, surface_, EGL_HEIGHT, &height_);
    return true;
}

void EglSurfaceHolder::detach() {
    if (display_ == EGL_NO_DISPLAY) return;
    eglMakeCurrent(display_, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
    if (surface_ != EGL_NO_SURFACE) eglDestroySurface(display_, surface_);
    surface_ = EGL_NO_SURFACE;
}

void EglSurfaceHolder::destroy() {
    detach();
    if (context_ != EGL_NO_CONTEXT) eglDestroyContext(display_, context_);
    if (display_ != EGL_NO_DISPLAY) eglTerminate(display_);
    context_ = EGL_NO_CONTEXT;
    display_ = EGL_NO_DISPLAY;
}

bool EglSurfaceHolder::swap() {
    if (eglSwapBuffers(display_, surface_)) {
        eglQuerySurface(display_, surface_, EGL_WIDTH, &width_);
        eglQuerySurface(display_, surface_, EGL_HEIGHT, &height_);
        return true;
    }
    logError("eglSwapBuffers");
    return false;
}
