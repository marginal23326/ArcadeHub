#include "gfx/renderer.h"

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace {

constexpr const char* kVertexShader = R"(
attribute vec3 aPosition;
attribute vec2 aUv;
attribute vec4 aColor;
uniform vec2 uScale;
varying vec2 vUv;
varying lowp vec4 vColor;
void main() {
    vUv = aUv;
    vColor = aColor;
    gl_Position = vec4(aPosition.xy * uScale + vec2(-1.0, 1.0), aPosition.z, 1.0);
}
)";

// Premultiplied alpha. The UV goes straight into the sampler, which keeps full
// precision on GPUs whose fragment stage is only mediump.
constexpr const char* kFragmentShader = R"(
precision mediump float;
uniform sampler2D uTexture;
varying vec2 vUv;
varying lowp vec4 vColor;
void main() {
    gl_FragColor = vColor * texture2D(uTexture, vUv);
}
)";

GLuint compile(GLenum type, const char* source) {
    const GLuint shader = glCreateShader(type);
    glShaderSource(shader, 1, &source, nullptr);
    glCompileShader(shader);
    GLint ok = GL_FALSE;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        glDeleteShader(shader);
        return 0;
    }
    return shader;
}

constexpr int kMinCircle = 8, kMaxCircle = 64;
constexpr int kMaxCorner = 12;  // segments of a rounded corner
constexpr int kMaxCap = 16;     // segments of the round end of a line

constexpr int circleStart(int n) { return (n * (n - 1) - kMinCircle * (kMinCircle - 1)) / 2; }
constexpr int cornerStart(int segments) { return 2 * (segments - 1) * (segments + 2); }
constexpr int capStart(int segments) { return segments * (segments + 1) / 2; }

// The directions every round shape is built from, so that drawing one needs no
// trigonometry. A "miter" is how far the anti-aliased fringe reaches to each
// side of a point on a shape's outline.
struct Shapes {
    Vec2 circle[circleStart(kMaxCircle + 1)];
    float circleMiter[kMaxCircle + 1];

    // Contour of a rounded rectangle, a quarter turn per corner. `flat` is for
    // the end of an arc whose straight side has no length (a pill or a disc).
    Vec2 corner[cornerStart(kMaxCorner + 1)];
    Vec2 cornerMiter[cornerStart(kMaxCorner + 1)];
    Vec2 cornerFlat[cornerStart(kMaxCorner + 1)];

    // Half turn from -90 to 90 degrees: the end of a line pointing along x.
    Vec2 cap[capStart(kMaxCap + 1)];
    Vec2 capMiter[capStart(kMaxCap + 1)];

    Shapes() {
        for (int n = kMinCircle; n <= kMaxCircle; ++n) {
            for (int i = 0; i < n; ++i) circle[circleStart(n) + i] = fromAngle(kTau * i / n);
            circleMiter[n] = 0.5f / std::cos(kPi / n);
        }
        for (int n = 1; n <= kMaxCorner; ++n) {
            const float step = kPi * 0.5f / n;
            int k = cornerStart(n);
            for (int c = 0; c < 4; ++c) {
                for (int s = 0; s <= n; ++s, ++k) {
                    const float angle = (c + static_cast<float>(s) / n) * (kPi * 0.5f);
                    corner[k] = fromAngle(angle);
                    const float turn = s == 0 ? 1.0f : s == n ? -1.0f : 0.0f;
                    const float tilt = turn * step * 0.25f;
                    const float reach = 0.5f / std::cos(turn != 0.0f ? step * 0.25f : step * 0.5f);
                    cornerMiter[k] = fromAngle(angle + tilt) * reach;
                    cornerFlat[k] = fromAngle(angle + turn * step * 0.5f) * 0.5f;
                }
            }
        }
        for (int n = 1; n <= kMaxCap; ++n) {
            const float step = kPi / n;
            for (int i = 0; i <= n; ++i) {
                const float angle = -kPi * 0.5f + kPi * i / n;
                const float turn = i == 0 ? 1.0f : i == n ? -1.0f : 0.0f;
                const float reach = 0.5f / std::cos(turn != 0.0f ? step * 0.25f : step * 0.5f);
                cap[capStart(n) + i] = fromAngle(angle);
                capMiter[capStart(n) + i] = fromAngle(angle + turn * step * 0.25f) * reach;
            }
        }
    }
};
const Shapes kShapes;

// `v` turned by the angle of the unit vector `by`.
inline Vec2 turned(Vec2 by, Vec2 v) { return {by.x * v.x - by.y * v.y, by.x * v.y + by.y * v.x}; }

inline uint32_t packUv(uint16_t u, uint16_t v) { return u | static_cast<uint32_t>(v) << 16; }

inline uint32_t packRgba(uint32_t r, uint32_t g, uint32_t b, uint32_t a) {
    return r | g << 8 | b << 16 | a << 24;  // the targets are little-endian
}

inline uint32_t premultiply(Color c) {
    const uint32_t a = c.a;
    return packRgba(c.r * a / 255, c.g * a / 255, c.b * a / 255, a);
}

// Premultiplied blending: colour with no alpha is added light.
inline uint32_t premultiplyLight(Color c) { return premultiply(c) & 0x00FFFFFFu; }

inline float layerDepth(int layer) {
    // Two steps of a 16-bit buffer apart, nearer for every later layer.
    return (65000 - 2 * layer) * (2.0f / 65535.0f) - 1.0f;
}

}  // namespace

Renderer::Renderer()
    : vertices_(new Vertex[kMaxVertices]), indices_(new uint16_t[kMaxIndices]) {}

bool Renderer::createGl() {
    const GLuint vertex = compile(GL_VERTEX_SHADER, kVertexShader);
    const GLuint fragment = compile(GL_FRAGMENT_SHADER, kFragmentShader);
    if (!vertex || !fragment) return false;

    program_ = glCreateProgram();
    glAttachShader(program_, vertex);
    glAttachShader(program_, fragment);
    glBindAttribLocation(program_, 0, "aPosition");
    glBindAttribLocation(program_, 1, "aUv");
    glBindAttribLocation(program_, 2, "aColor");
    glLinkProgram(program_);
    glDeleteShader(vertex);
    glDeleteShader(fragment);

    GLint ok = GL_FALSE;
    glGetProgramiv(program_, GL_LINK_STATUS, &ok);
    if (!ok) return false;
    scaleUniform_ = glGetUniformLocation(program_, "uScale");

    glGenTextures(1, &texture_);
    glBindTexture(GL_TEXTURE_2D, texture_);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    // Luminance and alpha sample as (l, l, l, a): shaded art and glyphs share one
    // texture, one shader and one draw call.
    glTexImage2D(GL_TEXTURE_2D, 0, GL_LUMINANCE_ALPHA, font_.atlasWidth, font_.atlasHeight, 0,
                 GL_LUMINANCE_ALPHA, GL_UNSIGNED_BYTE, font_.pixels.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    glGenBuffers(1, &vertexBuffer_);
    glGenBuffers(1, &indexBuffer_);

    whiteUv_ = packUv(static_cast<uint16_t>(2.0f / font_.atlasWidth * 65535.0f),
                      static_cast<uint16_t>(2.0f / font_.atlasHeight * 65535.0f));
    GLint depthBits = 0;
    glGetIntegerv(GL_DEPTH_BITS, &depthBits);
    useDepth_ = depthBits >= 16;
    return true;
}

void Renderer::destroyGl(bool contextLost) {
    if (!contextLost) {
        glDeleteProgram(program_);
        glDeleteTextures(1, &texture_);
        glDeleteBuffers(1, &vertexBuffer_);
        glDeleteBuffers(1, &indexBuffer_);
    }
    program_ = texture_ = vertexBuffer_ = indexBuffer_ = 0;
}

void Renderer::beginFrame(int framebufferWidth, int framebufferHeight, Color clear) {
    framebufferWidth_ = std::max(1, framebufferWidth);
    framebufferHeight_ = std::max(1, framebufferHeight);

    glViewport(0, 0, framebufferWidth_, framebufferHeight_);
    glDisable(GL_SCISSOR_TEST);
    glClearColor(clear.r / 255.0f, clear.g / 255.0f, clear.b / 255.0f, 1.0f);
    glDepthMask(GL_TRUE);
    glClear(useDepth_ ? GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT : GL_COLOR_BUFFER_BIT);

    const float fit = std::min(framebufferWidth_ / kWidth, framebufferHeight_ / kHeight);
    state_ = {fit, (framebufferWidth_ - kWidth * fit) * 0.5f,
              (framebufferHeight_ - kHeight * fit) * 0.5f, 1.0f};
    depth_ = 0;
    vertexCount_ = blendEnd_ = 0;
    opaqueBegin_ = kMaxIndices;
    layer_ = 0;
    z_ = layerDepth(0);
    layerUsed_ = false;
}

void Renderer::endFrame() { flush(); }

void Renderer::push() {
    if (depth_ < kStackDepth) stack_[depth_] = state_;
    ++depth_;
}

void Renderer::pop() {
    if (depth_ > 0 && --depth_ < kStackDepth) state_ = stack_[depth_];
}

void Renderer::translate(float x, float y) {
    state_.x += x * state_.scale;
    state_.y += y * state_.scale;
}

void Renderer::scale(float factor, Vec2 pivot) {
    const Vec2 device = toDevice(pivot);
    state_.scale *= factor;
    state_.x = device.x - pivot.x * state_.scale;
    state_.y = device.y - pivot.y * state_.scale;
}

void Renderer::fade(float opacity) { state_.opacity *= saturate(opacity); }

void Renderer::flush() {
    const int blended = blendEnd_;
    const int opaque = kMaxIndices - opaqueBegin_;
    const int vertices = vertexCount_;
    const uint16_t* opaqueIndices = indices_.get() + opaqueBegin_;
    vertexCount_ = blendEnd_ = 0;
    opaqueBegin_ = kMaxIndices;
    layerUsed_ = true;  // whatever comes next must be nearer than what is drawn now
    if (blended + opaque == 0 || program_ == 0) return;

    glUseProgram(program_);
    glUniform2f(scaleUniform_, 2.0f / framebufferWidth_, -2.0f / framebufferHeight_);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, texture_);

    glBindBuffer(GL_ARRAY_BUFFER, vertexBuffer_);
    glBufferData(GL_ARRAY_BUFFER, vertices * sizeof(Vertex), vertices_.get(), GL_STREAM_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, indexBuffer_);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, (blended + opaque) * sizeof(uint16_t), nullptr,
                 GL_STREAM_DRAW);
    if (blended) {
        glBufferSubData(GL_ELEMENT_ARRAY_BUFFER, 0, blended * sizeof(uint16_t), indices_.get());
    }
    if (opaque) {
        glBufferSubData(GL_ELEMENT_ARRAY_BUFFER, blended * sizeof(uint16_t),
                        opaque * sizeof(uint16_t), opaqueIndices);
    }

    const auto offset = [](size_t bytes) { return reinterpret_cast<const void*>(bytes); };
    glEnableVertexAttribArray(0);
    glEnableVertexAttribArray(1);
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), offset(offsetof(Vertex, x)));
    glVertexAttribPointer(1, 2, GL_UNSIGNED_SHORT, GL_TRUE, sizeof(Vertex),
                          offset(offsetof(Vertex, uv)));
    glVertexAttribPointer(2, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(Vertex),
                          offset(offsetof(Vertex, rgba)));

    if (opaque) {
        glEnable(GL_DEPTH_TEST);
        glDepthMask(GL_TRUE);
        glDepthFunc(GL_LESS);
        glDisable(GL_BLEND);
        glDrawElements(GL_TRIANGLES, opaque, GL_UNSIGNED_SHORT,
                       offset(blended * sizeof(uint16_t)));
        glDepthMask(GL_FALSE);
        glDepthFunc(GL_LEQUAL);
    } else {
        glDisable(GL_DEPTH_TEST);
    }
    if (blended) {
        glEnable(GL_BLEND);
        glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
        glDrawElements(GL_TRIANGLES, blended, GL_UNSIGNED_SHORT, nullptr);
    }
}

void Renderer::reserve(int count) {
    if (vertexCount_ + count > kMaxVertices) flush();
}

bool Renderer::openShape(int alpha) {
    if (!useDepth_ || alpha != 255) return false;
    if (layerUsed_) {
        layerUsed_ = false;
        if (++layer_ >= kMaxLayers) {  // out of depth: start it over
            flush();
            glDepthMask(GL_TRUE);
            glClear(GL_DEPTH_BUFFER_BIT);
            layer_ = 0;
            layerUsed_ = false;
        }
        z_ = layerDepth(layer_);
    }
    return true;
}

void Renderer::triangle(bool opaque, int a, int b, int c) {
    uint16_t* out;
    if (opaque) {
        opaqueBegin_ -= 3;
        out = indices_.get() + opaqueBegin_;
    } else {
        out = indices_.get() + blendEnd_;
        blendEnd_ += 3;
        layerUsed_ = true;
    }
    out[0] = static_cast<uint16_t>(a);
    out[1] = static_cast<uint16_t>(b);
    out[2] = static_cast<uint16_t>(c);
}

void Renderer::quadIndices(bool opaque, int a, int b, int c, int d) {
    triangle(opaque, a, b, c);
    triangle(opaque, a, c, d);
}

void Renderer::rect(const Rect& r, Color color) { verticalGradient(r, color, color); }

void Renderer::verticalGradient(const Rect& r, Color top, Color bottom) {
    top = top.alpha(state_.opacity);
    bottom = bottom.alpha(state_.opacity);
    if ((top.a == 0 && bottom.a == 0) || r.w <= 0 || r.h <= 0) return;
    reserve(4);
    const bool opaque = openShape(std::min(top.a, bottom.a));
    const Vec2 a = toDevice({r.x, r.y});
    const Vec2 b = toDevice({r.right(), r.bottom()});
    const uint32_t upper = premultiply(top), lower = premultiply(bottom);
    const int base = vertexCount_;
    Vertex* v = vertices_.get() + base;
    v[0] = {a.x, a.y, z_, whiteUv_, upper};
    v[1] = {b.x, a.y, z_, whiteUv_, upper};
    v[2] = {b.x, b.y, z_, whiteUv_, lower};
    v[3] = {a.x, b.y, z_, whiteUv_, lower};
    vertexCount_ += 4;
    quadIndices(opaque, base, base + 1, base + 2, base + 3);
}

void Renderer::fillScreen(Color color) {
    color = color.alpha(state_.opacity);
    if (vertexCount_ == 0 && color.a == 255) {
        glClearColor(color.r / 255.0f, color.g / 255.0f, color.b / 255.0f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        return;
    }
    rect({-400.0f, -400.0f, kWidth + 800.0f, kHeight + 800.0f}, color);
}

void Renderer::shadedQuad(const Vec2 (&corners)[4], const Color (&colors)[4]) {
    Color faded[4];
    int alpha = 255;
    for (int i = 0; i < 4; ++i) {
        faded[i] = colors[i].alpha(state_.opacity);
        alpha = std::min<int>(alpha, faded[i].a);
    }
    reserve(4);
    const bool opaque = openShape(alpha);
    const int base = vertexCount_;
    Vertex* v = vertices_.get() + base;
    for (int i = 0; i < 4; ++i) {
        const Vec2 p = toDevice(corners[i]);
        v[i] = {p.x, p.y, z_, whiteUv_, premultiply(faded[i])};
    }
    vertexCount_ += 4;
    quadIndices(opaque, base, base + 1, base + 2, base + 3);
}

void Renderer::art(const AtlasArt& a, const Vec2 (&corners)[4], Color top, Color bottom, bool glow) {
    top = top.alpha(state_.opacity);
    bottom = bottom.alpha(state_.opacity);
    if ((top.a == 0 && bottom.a == 0) || a.w == 0) return;
    Vec2 p[4];
    for (int i = 0; i < 4; ++i) p[i] = toDevice(corners[i]);
    // Wholly off screen: nothing to hand the GPU.
    if (std::max({p[0].x, p[1].x, p[2].x, p[3].x}) < 0.0f ||
        std::min({p[0].x, p[1].x, p[2].x, p[3].x}) > framebufferWidth_ ||
        std::max({p[0].y, p[1].y, p[2].y, p[3].y}) < 0.0f ||
        std::min({p[0].y, p[1].y, p[2].y, p[3].y}) > framebufferHeight_) {
        return;
    }
    reserve(4);
    const float du = 65535.0f / font_.atlasWidth;
    const float dv = 65535.0f / font_.atlasHeight;
    const uint16_t u[2] = {static_cast<uint16_t>(a.x * du + 0.5f), static_cast<uint16_t>((a.x + a.w) * du + 0.5f)};
    const uint16_t v[2] = {static_cast<uint16_t>(a.y * dv + 0.5f), static_cast<uint16_t>((a.y + a.h) * dv + 0.5f)};
    const int base = vertexCount_;
    Vertex* out = vertices_.get() + base;
    for (int i = 0; i < 4; ++i) {
        const Color c = i < 2 ? top : bottom;
        out[i] = {p[i].x, p[i].y, z_, packUv(u[i == 1 || i == 2], v[i >= 2]),
                  glow ? premultiplyLight(c) : premultiply(c)};
    }
    vertexCount_ += 4;
    quadIndices(false, base, base + 1, base + 2, base + 3);
}

// The inside of a convex fill, then its fringe. Vertices alternate inner, outer.
void Renderer::fillIndices(bool opaque, int base, int count) {
    for (int i = 2; i < count; ++i) triangle(opaque, base, base + (i - 1) * 2, base + i * 2);
    for (int i = 0, j = 1; i < count; ++i, ++j) {
        if (j == count) j = 0;
        quadIndices(false, base + i * 2, base + i * 2 + 1, base + j * 2 + 1, base + j * 2);
    }
}

void Renderer::fillMitred(const Vec2* p, const Vec2* miters, int n, Color color) {
    reserve(n * 2);
    const bool opaque = openShape(color.a);
    const uint32_t rgba = premultiply(color);
    const int base = vertexCount_;
    Vertex* v = vertices_.get() + base;
    for (int i = 0; i < n; ++i) {
        const Vec2 in = p[i] - miters[i], out = p[i] + miters[i];
        v[i * 2] = {in.x, in.y, z_, whiteUv_, rgba};
        v[i * 2 + 1] = {out.x, out.y, z_, whiteUv_, 0};
    }
    vertexCount_ += n * 2;
    fillIndices(opaque, base, n);
}

// Convex fill with a one pixel fringe centred on the true edge.
void Renderer::fillDevice(const Vec2* p, int n, Color color) {
    if (n < 3 || color.a == 0) return;
    float area = 0.0f;
    for (int i = 0, j = n - 1; i < n; j = i++) area += cross(p[j], p[i]);
    const float winding = area >= 0.0f ? 1.0f : -1.0f;

    // Outward normal of the edge starting at i.
    Vec2 normals[kMaxPoints];
    for (int i = 0, j = 1; i < n; ++i, ++j) {
        if (j == n) j = 0;
        const Vec2 e = p[j] - p[i];
        const float len = length(e);
        if (len > 1e-4f) {
            const float inverse = winding / len;
            normals[i] = {e.y * inverse, -e.x * inverse};
        } else {
            normals[i] = Vec2{};
        }
    }

    Vec2 miters[kMaxPoints];
    for (int i = 0, h = n - 1; i < n; h = i++) {
        const Vec2 n0 = normals[h];
        const Vec2 n1 = normals[i];
        miters[i] = (n0 + n1) * (0.5f / std::max(0.35f, 1.0f + dot(n0, n1)));
    }
    fillMitred(p, miters, n, color);
}

// Band of the given width along a path, with a fringe on both sides.
void Renderer::strokeDevice(const Vec2* p, const Vec2* normals, int n, bool closed,
                            float halfWidth, Color color) {
    if (n < 2 || color.a == 0 || halfWidth <= 0.0f) return;
    if (halfWidth < 0.5f) color = color.alpha(halfWidth * 2.0f);
    const float core = std::max(0.0f, halfWidth - 0.5f);
    const float fringe = std::max(1.0f, halfWidth + 0.5f);

    reserve(n * 4);
    const bool opaque = core > 0.0f && openShape(color.a);
    const uint32_t rgba = premultiply(color);
    const int base = vertexCount_;
    Vertex* v = vertices_.get() + base;
    for (int i = 0; i < n; ++i, v += 4) {
        const Vec2 a = p[i] + normals[i] * fringe, b = p[i] + normals[i] * core;
        const Vec2 c = p[i] - normals[i] * core, d = p[i] - normals[i] * fringe;
        v[0] = {a.x, a.y, z_, whiteUv_, 0};
        v[1] = {b.x, b.y, z_, whiteUv_, rgba};
        v[2] = {c.x, c.y, z_, whiteUv_, rgba};
        v[3] = {d.x, d.y, z_, whiteUv_, 0};
    }
    vertexCount_ += n * 4;
    const int segments = closed ? n : n - 1;
    for (int i = 0; i < segments; ++i) {
        const int a = base + i * 4;
        const int b = i + 1 == n ? base : a + 4;
        quadIndices(false, a, b, b + 1, a + 1);
        if (core > 0.0f) quadIndices(opaque, a + 1, b + 1, b + 2, a + 2);
        quadIndices(false, a + 2, b + 2, b + 3, a + 3);
    }
}

int Renderer::cornerSegments(float deviceRadius) const {
    return std::min(kMaxCorner, static_cast<int>(std::sqrt(std::max(0.0f, deviceRadius))) + 1);
}

// Outline of a rounded rectangle in device space.
int Renderer::contour(const Rect& r, float radius, Vec2* points, Vec2* normals) const {
    const Vec2 a = toDevice({r.x, r.y});
    const Vec2 b = toDevice({r.right(), r.bottom()});
    const float rad = clampf(radius * state_.scale, 0.0f, std::min(b.x - a.x, b.y - a.y) * 0.5f);
    const int segments = cornerSegments(rad);
    const Vec2 centers[4] = {
        {b.x - rad, b.y - rad}, {a.x + rad, b.y - rad}, {a.x + rad, a.y + rad}, {b.x - rad, a.y + rad}};

    const Vec2* directions = kShapes.corner + cornerStart(segments);
    int count = 0;
    for (int corner = 0; corner < 4; ++corner) {
        for (int s = 0; s <= segments; ++s, ++count) {
            normals[count] = directions[count];
            points[count] = centers[corner] + directions[count] * rad;
        }
    }
    return count;
}

void Renderer::roundRect(const Rect& r, float radius, Color color) {
    if (r.w <= 0 || r.h <= 0) return;
    color = color.alpha(state_.opacity);
    if (color.a == 0) return;
    const Vec2 a = toDevice({r.x, r.y});
    const Vec2 b = toDevice({r.right(), r.bottom()});
    const float rad = clampf(radius * state_.scale, 0.0f, std::min(b.x - a.x, b.y - a.y) * 0.5f);
    Vec2 points[kMaxPoints];
    Vec2 other[kMaxPoints];
    const int n = contour(r, radius, points, other);
    if (rad < 0.01f) {  // square corners
        fillDevice(points, n, color);
        return;
    }
    // The miters of this shape are known: overwrite the normals with them.
    const int segments = n / 4 - 1;
    const bool flatX = std::fabs((b.x - rad) - (a.x + rad)) <= 1e-4f;
    const bool flatY = std::fabs((b.y - rad) - (a.y + rad)) <= 1e-4f;
    const int start = cornerStart(segments);
    std::copy_n(kShapes.cornerMiter + start, n, other);
    for (int corner = 0; corner < 4; ++corner) {
        const int first = corner * (segments + 1), last = first + segments;
        if (corner & 1 ? flatX : flatY) other[first] = kShapes.cornerFlat[start + first];
        if (corner & 1 ? flatY : flatX) other[last] = kShapes.cornerFlat[start + last];
    }
    fillMitred(points, other, n, color);
}

void Renderer::roundRectOutline(const Rect& r, float radius, float thickness, Color color) {
    if (r.w <= 0 || r.h <= 0) return;
    Vec2 points[kMaxPoints];
    Vec2 normals[kMaxPoints];
    const int n = contour(r, radius, points, normals);
    strokeDevice(points, normals, n, true, thickness * state_.scale * 0.5f,
                 color.alpha(state_.opacity));
}

void Renderer::circle(Vec2 center, float radius, Color color) {
    const float rad = radius * state_.scale;
    if (rad <= 0.0f) return;
    color = color.alpha(state_.opacity);
    if (color.a == 0) return;
    const int n = std::max(kMinCircle, std::min(kMaxCircle, static_cast<int>(std::sqrt(rad) * 5.0f)));
    const Vec2 c = toDevice(center);
    const float reach = kShapes.circleMiter[n];
    if (c.x + rad + 1.0f < 0.0f || c.x - rad - 1.0f > framebufferWidth_ ||
        c.y + rad + 1.0f < 0.0f || c.y - rad - 1.0f > framebufferHeight_) {
        return;
    }
    const Vec2* directions = kShapes.circle + circleStart(n);
    Vec2 points[kMaxCircle];
    Vec2 miters[kMaxCircle];
    for (int i = 0; i < n; ++i) {
        points[i] = c + directions[i] * rad;
        miters[i] = directions[i] * reach;
    }
    fillMitred(points, miters, n, color);
}

void Renderer::ring(Vec2 center, float radius, float thickness, Color color) {
    arc(center, radius, thickness, 0.0f, kTau, color);
}

void Renderer::arc(Vec2 center, float radius, float thickness, float start, float sweep,
                   Color color, bool roundCaps) {
    const float rad = radius * state_.scale;
    if (rad <= 0.0f || std::fabs(sweep) < 1e-3f) return;
    const bool closed = std::fabs(sweep) >= kTau - 1e-3f;
    const int full = std::max(16, std::min(96, static_cast<int>(std::sqrt(rad) * 5.0f)));
    const int n = std::max(2, static_cast<int>(std::ceil(full * std::fabs(sweep) / kTau)) + (closed ? 0 : 1));
    const Vec2 c = toDevice(center);

    Vec2 points[kMaxPoints];
    Vec2 normals[kMaxPoints];
    // Turn one direction step by step rather than ask for a sine at every point.
    const float step = sweep / (closed ? n : n - 1);
    const Vec2 turn = fromAngle(step);
    Vec2 direction = fromAngle(start);
    for (int i = 0; i < n; ++i, direction = turned(turn, direction)) {
        normals[i] = direction;
        points[i] = c + direction * rad;
    }
    strokeDevice(points, normals, n, closed, thickness * state_.scale * 0.5f,
                 color.alpha(state_.opacity));
    if (roundCaps && !closed) {
        circle(center + fromAngle(start) * radius, thickness * 0.5f, color);
        circle(center + fromAngle(start + sweep) * radius, thickness * 0.5f, color);
    }
}

void Renderer::line(Vec2 a, Vec2 b, float width, Color color) {
    const Vec2 da = toDevice(a);
    const Vec2 db = toDevice(b);
    const float rad = width * state_.scale * 0.5f;
    if (rad <= 0.0f) return;
    color = color.alpha(state_.opacity);
    if (color.a == 0) return;
    const Vec2 delta = db - da;
    const float squared = dot(delta, delta);
    const float len = squared > 1e-6f ? std::sqrt(squared) : 0.0f;
    const Vec2 along = len > 0.0f ? delta * (1.0f / len) : Vec2{1.0f, 0.0f};
    const int half = std::min(kMaxCap, static_cast<int>(std::sqrt(rad) * 2.0f) + 2);
    const Vec2* cap = kShapes.cap + capStart(half);
    const Vec2* capMiter = kShapes.capMiter + capStart(half);

    constexpr int kPoints = 2 * (kMaxCap + 1);
    Vec2 points[kPoints];
    Vec2 miters[kPoints];
    const int n = 2 * (half + 1);
    const Vec2 back = along * -1.0f;
    for (int i = 0; i <= half; ++i) {
        points[i] = db + turned(along, cap[i]) * rad;
        points[half + 1 + i] = da + turned(back, cap[i]) * rad;
        miters[i] = turned(along, capMiter[i]);
        miters[half + 1 + i] = turned(back, capMiter[i]);
    }
    if (len <= 1e-3f || rad < 0.01f) {  // a dot: the sides have no length
        fillDevice(points, n, color);
    } else {
        fillMitred(points, miters, n, color);
    }
}

void Renderer::sprite(const AtlasSprite& s, Vec2 center, float halfX, float halfY, float angle,
                      uint32_t rgba, bool soft) {
    if (rgba == 0 || halfX <= 0.0f || halfY <= 0.0f || s.extent == 0) return;
    const Vec2 c = toDevice(center);
    Vec2 right{halfX * state_.scale, 0.0f};
    Vec2 down{0.0f, halfY * state_.scale};
    if (angle != 0.0f) {
        const Vec2 dir = fromAngle(angle);
        right = dir * (halfX * state_.scale);
        down = Vec2{-dir.y, dir.x} * (halfY * state_.scale);
    }
    // The cell is a little wider than the shape, so its soft edge is not cut.
    const float grow = static_cast<float>(s.cell) / s.extent;
    const float reachX = (std::fabs(right.x) + std::fabs(down.x)) * grow;
    const float reachY = (std::fabs(right.y) + std::fabs(down.y)) * grow;
    if (c.x + reachX < 0.0f || c.x - reachX > framebufferWidth_ || c.y + reachY < 0.0f ||
        c.y - reachY > framebufferHeight_) {
        return;
    }

    // Large sprites are drawn as octagons that hug the shape: the corners of a
    // square cell are empty, and blending them is a fifth of its cost or more.
    const float span = std::max(halfX, halfY) * state_.scale;
    const bool octagon = span > (soft ? 12.0f : 20.0f);
    reserve(octagon ? 8 : 4);
    const float du = 65535.0f / font_.atlasWidth;
    const float dv = 65535.0f / font_.atlasHeight;
    const int base = vertexCount_;
    Vertex* v = vertices_.get() + base;

    if (!octagon) {
        const auto u0 = static_cast<uint16_t>(s.x * du + 0.5f);
        const auto v0 = static_cast<uint16_t>(s.y * dv + 0.5f);
        const auto u1 = static_cast<uint16_t>((s.x + s.cell) * du + 0.5f);
        const auto v1 = static_cast<uint16_t>((s.y + s.cell) * dv + 0.5f);
        const Vec2 x = right * grow, y = down * grow;
        const Vec2 p0 = c - x - y, p1 = c + x - y, p2 = c + x + y, p3 = c - x + y;
        v[0] = {p0.x, p0.y, z_, packUv(u0, v0), rgba};
        v[1] = {p1.x, p1.y, z_, packUv(u1, v0), rgba};
        v[2] = {p2.x, p2.y, z_, packUv(u1, v1), rgba};
        v[3] = {p3.x, p3.y, z_, packUv(u0, v1), rgba};
        vertexCount_ += 4;
        quadIndices(false, base, base + 1, base + 2, base + 3);
        return;
    }

    // How far out, in radii, the shape can still change a pixel.
    float edge;
    if (soft) {
        // The glow falls off as (1 - d)^2: beyond this it adds under half a step
        // of the frame buffer. The last term allows for the texture filtering.
        const uint32_t strongest = std::max({rgba & 255u, rgba >> 8 & 255u, rgba >> 16 & 255u, rgba >> 24});
        edge = std::min(0.98f, 1.022f - std::sqrt(0.5f / static_cast<float>(strongest)));
    } else {
        edge = 1.0f + 3.84f / s.extent;  // the disc's one texel of smoothing
    }
    constexpr float t = 0.41421356f;  // tan(22.5 degrees)
    static constexpr Vec2 kOctagon[8] = {{1, t},   {t, 1},   {-t, 1}, {-1, t},
                                         {-1, -t}, {-t, -1}, {t, -1}, {1, -t}};
    const float middleU = (s.x + s.cell * 0.5f) * du, middleV = (s.y + s.cell * 0.5f) * dv;
    const float texelsU = s.extent * 0.5f * du, texelsV = s.extent * 0.5f * dv;
    for (int i = 0; i < 8; ++i) {
        const Vec2 q = kOctagon[i] * edge;
        const Vec2 p = c + right * q.x + down * q.y;
        v[i] = {p.x, p.y, z_,
                packUv(static_cast<uint16_t>(middleU + q.x * texelsU + 0.5f),
                       static_cast<uint16_t>(middleV + q.y * texelsV + 0.5f)),
                rgba};
    }
    vertexCount_ += 8;
    for (int i = 2; i < 8; ++i) triangle(false, base, base + i - 1, base + i);
}

void Renderer::ellipse(Vec2 center, float radiusX, float radiusY, Color color, float angle) {
    // The smallest disc that is not stretched much, to keep the edge one pixel wide.
    const float diameter = 2.0f * std::max(radiusX, radiusY) * state_.scale;
    int size = Font::kDiscs - 1;
    while (size > 0 && diameter > font_.discs[size].extent * 1.3f) --size;
    sprite(font_.discs[size], center, radiusX, radiusY, angle,
           premultiply(color.alpha(state_.opacity)), false);
}

void Renderer::glow(Vec2 center, float radius, Color color) {
    sprite(font_.glow, center, radius, radius, 0.0f, premultiply(color.alpha(state_.opacity)), true);
}

void Renderer::light(Vec2 center, float radiusX, float radiusY, Color color) {
    sprite(font_.glow, center, radiusX, radiusY, 0.0f, premultiplyLight(color.alpha(state_.opacity)),
           true);
}

void Renderer::polygon(const Vec2* points, int count, Color color) {
    Vec2 device[kMaxPoints];
    count = std::min(count, kMaxPoints);
    for (int i = 0; i < count; ++i) device[i] = toDevice(points[i]);
    fillDevice(device, count, color.alpha(state_.opacity));
}

void Renderer::quad(Vec2 a, Vec2 b, Vec2 c, Vec2 d, Color color) {
    const Vec2 points[4] = {a, b, c, d};
    polygon(points, 4, color);
}

float Renderer::textWidth(TextStyle style, std::string_view str, float sizeFactor) const {
    const FontFace& face = font_.faces[static_cast<int>(style)];
    float width = 0.0f;
    const char* cursor = str.data();
    const char* end = cursor + str.size();
    while (cursor < end) {
        if (const Glyph* g = face.find(nextCodepoint(cursor, end))) width += g->advance;
    }
    // Faces are baked for a 1280x720 framebuffer: 1.5 design units per texel.
    return width * 1.5f * sizeFactor;
}

void Renderer::text(TextStyle style, std::string_view str, float x, float y, Color color,
                    Align align, float sizeFactor) {
    color = color.alpha(state_.opacity);
    if (color.a == 0 || str.empty()) return;
    const FontFace& face = font_.faces[static_cast<int>(style)];

    if (align != Align::Left) {
        const float width = textWidth(style, str, sizeFactor);
        x -= align == Align::Center ? width * 0.5f : width;
    }

    const float k = 1.5f * sizeFactor * state_.scale;  // device pixels per texel
    Vec2 pen = toDevice({x, y});
    pen.y += face.capHeight * k * 0.5f;
    if (std::fabs(k - 1.0f) < 0.02f) pen = {std::round(pen.x), std::round(pen.y)};

    const float du = 65535.0f / font_.atlasWidth;
    const float dv = 65535.0f / font_.atlasHeight;
    const uint32_t rgba = premultiply(color);

    const char* cursor = str.data();
    const char* end = cursor + str.size();
    while (cursor < end) {
        const Glyph* g = face.find(nextCodepoint(cursor, end));
        if (!g) continue;
        if (g->w && g->h) {
            reserve(4);
            const float x0 = pen.x + g->bearingX * k;
            const float y0 = pen.y + g->bearingY * k;
            const float x1 = x0 + g->w * k;
            const float y1 = y0 + g->h * k;
            const auto u0 = static_cast<uint16_t>(g->x * du + 0.5f);
            const auto v0 = static_cast<uint16_t>(g->y * dv + 0.5f);
            const auto u1 = static_cast<uint16_t>((g->x + g->w) * du + 0.5f);
            const auto v1 = static_cast<uint16_t>((g->y + g->h) * dv + 0.5f);
            const int base = vertexCount_;
            Vertex* v = vertices_.get() + base;
            v[0] = {x0, y0, z_, packUv(u0, v0), rgba};
            v[1] = {x1, y0, z_, packUv(u1, v0), rgba};
            v[2] = {x1, y1, z_, packUv(u1, v1), rgba};
            v[3] = {x0, y1, z_, packUv(u0, v1), rgba};
            vertexCount_ += 4;
            quadIndices(false, base, base + 1, base + 2, base + 3);
        }
        pen.x += g->advance * k;
    }
}
