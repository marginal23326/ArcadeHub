#pragma once

#include <GLES2/gl2.h>

#include <cstdint>
#include <memory>
#include <string_view>

#include "core/color.h"
#include "core/math.h"
#include "gfx/font.h"

struct Rect {
    float x = 0, y = 0, w = 0, h = 0;

    float right() const { return x + w; }
    float bottom() const { return y + h; }
    float cx() const { return x + w * 0.5f; }
    float cy() const { return y + h * 0.5f; }
    Rect inset(float d) const { return {x + d, y + d, w - 2 * d, h - 2 * d}; }
};

enum class Align { Left, Center, Right };

// Batched 2D renderer. All coordinates are in a 1920x1080 design space that is
// letterboxed into the framebuffer. Shapes are anti-aliased by a one pixel
// alpha fringe in the geometry, so the fragment shader stays a single texture
// fetch and a multiply.
//
// Where the surface has a depth buffer, the opaque parts of a frame are drawn
// first, front to back and unblended, and the rest follows in painting order
// with the depth test on. The picture is the same as painting back to front, but
// the GPU skips every pixel that something opaque will cover.
class Renderer {
public:
    static constexpr float kWidth = 1920.0f;
    static constexpr float kHeight = 1080.0f;

    Renderer();

    Font& font() { return font_; }

    bool createGl();
    void destroyGl(bool contextLost);

    void beginFrame(int framebufferWidth, int framebufferHeight, Color clear);
    void endFrame();

    // State stack: translation, uniform scale and opacity.
    void push();
    void pop();
    void translate(float x, float y);
    void scale(float factor, Vec2 pivot);
    void fade(float opacity);

    void rect(const Rect& r, Color color);  // crisp, not anti-aliased
    void verticalGradient(const Rect& r, Color top, Color bottom);
    // Paints the whole framebuffer. Free when nothing has been drawn yet: it
    // becomes a clear instead of a full screen of blended pixels.
    void fillScreen(Color color);
    // A crisp quad with a colour per corner, clockwise from the top left.
    void shadedQuad(const Vec2 (&corners)[4], const Color (&colors)[4]);
    // Atlas art stretched over four corners (clockwise from the art's top left),
    // tinted from `top` to `bottom`. `glow` adds light instead of covering.
    void art(const AtlasArt& a, const Vec2 (&corners)[4], Color top, Color bottom, bool glow = false);
    void roundRect(const Rect& r, float radius, Color color);
    void roundRectOutline(const Rect& r, float radius, float thickness, Color color);
    void circle(Vec2 center, float radius, Color color);
    void ring(Vec2 center, float radius, float thickness, Color color);
    // Angles in radians, clockwise on screen.
    void arc(Vec2 center, float radius, float thickness, float start, float sweep, Color color,
             bool roundCaps = false);
    void line(Vec2 a, Vec2 b, float width, Color color);  // round caps
    // Textured quads: far cheaper than circle() when there are many of them.
    void ellipse(Vec2 center, float radiusX, float radiusY, Color color, float angle = 0.0f);
    void glow(Vec2 center, float radius, Color color);  // soft, fades to nothing
    // The same soft disc, added to what is behind it: light, not paint.
    void light(Vec2 center, float radiusX, float radiusY, Color color);
    void polygon(const Vec2* points, int count, Color color);  // convex
    void quad(Vec2 a, Vec2 b, Vec2 c, Vec2 d, Color color);
    void triangle(Vec2 a, Vec2 b, Vec2 c, Color color);

    // y is the vertical centre of capital letters.
    void text(TextStyle style, std::string_view str, float x, float y, Color color,
              Align align = Align::Left, float sizeFactor = 1.0f);
    float textWidth(TextStyle style, std::string_view str, float sizeFactor = 1.0f) const;

private:
    struct Vertex {
        float x, y, z;
        uint32_t uv;    // u in the low half
        uint32_t rgba;  // premultiplied, red in the low byte
    };
    struct State {
        float scale, x, y, opacity;
    };

    static constexpr int kMaxVertices = 65535;
    // No shape needs more than four and a half indices for each of its vertices.
    static constexpr int kMaxIndices = kMaxVertices * 5;
    static constexpr int kMaxPoints = 160;
    static constexpr int kStackDepth = 8;
    static constexpr int kMaxLayers = 32000;  // as many as a 16-bit depth buffer tells apart

    Vec2 toDevice(Vec2 p) const { return {p.x * state_.scale + state_.x, p.y * state_.scale + state_.y}; }
    void reserve(int vertices);
    // True if a shape of this (premultiplied) alpha goes into the opaque pass.
    // Call after reserve() and before writing its vertices.
    bool openShape(int alpha);
    void triangleIndices(bool opaque, int a, int b, int c);
    void quadIndices(bool opaque, int a, int b, int c, int d);
    void fillIndices(bool opaque, int base, int count);
    // A rectangle of the atlas over four device-space corners, clockwise from its
    // top left, in premultiplied colours.
    void textured(const AtlasArt& cell, const Vec2 (&p)[4], uint32_t top, uint32_t bottom);
    void fillDevice(const Vec2* points, int count, Color color);
    // A fill whose outward miters are already known: vertex i is points[i] -+ miters[i].
    void fillMitred(const Vec2* points, const Vec2* miters, int count, Color color);
    void strokeDevice(const Vec2* points, const Vec2* normals, int count, bool closed,
                      float halfWidth, Color color);
    int cornerSegments(float deviceRadius) const;
    int contour(const Rect& r, float radius, Vec2* points, Vec2* normals) const;
    // Half sizes of the shape are in design units. `soft` marks the radial glow.
    void sprite(const AtlasSprite& s, Vec2 center, float halfX, float halfY, float angle,
                uint32_t rgba, bool soft);
    void flush();

    Font font_;
    std::unique_ptr<Vertex[]> vertices_;
    // Blended triangles fill this from the front in painting order, opaque ones
    // from the back, so that those are read front to back.
    std::unique_ptr<uint16_t[]> indices_;
    int vertexCount_ = 0;
    int blendEnd_ = 0;
    int opaqueBegin_ = kMaxIndices;

    State state_{1.0f, 0.0f, 0.0f, 1.0f};
    State stack_[kStackDepth];
    int depth_ = 0;

    // Painting order as depth. A new layer starts when something opaque follows
    // something blended.
    int layer_ = 0;
    float z_ = 0.0f;
    bool layerUsed_ = false;
    bool useDepth_ = false;

    GLuint program_ = 0;
    GLuint texture_ = 0;
    GLuint vertexBuffer_ = 0;
    GLuint indexBuffer_ = 0;
    GLint scaleUniform_ = -1;
    uint32_t whiteUv_ = 0;
    int framebufferWidth_ = 1;
    int framebufferHeight_ = 1;
};
