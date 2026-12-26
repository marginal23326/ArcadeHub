#pragma once

#include <EGL/egl.h>
#include <android/native_window.h>

// OpenGL ES 2 context and window surface. The context outlives the surface, so
// GL resources survive the app going to the background.
class EglSurfaceHolder {
public:
    // Creates the surface (and the context if needed). Sets *newContext when GL
    // resources have to be (re)created.
    bool attach(ANativeWindow* window, bool* newContext);
    void detach();   // drop the surface, keep the context
    void destroy();  // drop everything
    bool swap();     // false if the surface or context must be rebuilt

    bool ready() const { return surface_ != EGL_NO_SURFACE; }
    int width() const { return width_; }
    int height() const { return height_; }

private:
    // Frames are rendered at this height and scaled up by the display hardware.
    static constexpr int kRenderHeight = 720;

    EGLDisplay display_ = EGL_NO_DISPLAY;
    EGLConfig config_ = nullptr;
    EGLContext context_ = EGL_NO_CONTEXT;
    EGLSurface surface_ = EGL_NO_SURFACE;
    int width_ = 0;
    int height_ = 0;
};
