#include "gfx/renderer.h"

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace {

constexpr const char* kVertexShader = R"(
attribute vec2 aPosition;
attribute vec2 aUv;
attribute vec4 aColor;
uniform vec2 uScale;
varying vec2 vUv;
varying lowp vec4 vColor;
void main() {
    vUv = aUv;
    vColor = aColor;
    gl_Position = vec4(aPosition * uScale + vec2(-1.0, 1.0), 0.0, 1.0);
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

}  // namespace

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

    whiteU_ = static_cast<uint16_t>(2.0f / font_.atlasWidth * 65535.0f);
    whiteV_ = static_cast<uint16_t>(2.0f / font_.atlasHeight * 65535.0f);
    vertices_.reserve(16384);
    indices_.reserve(32768);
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
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_SCISSOR_TEST);
    glClearColor(clear.r / 255.0f, clear.g / 255.0f, clear.b / 255.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    const float fit = std::min(framebufferWidth_ / kWidth, framebufferHeight_ / kHeight);
    state_ = {fit, (framebufferWidth_ - kWidth * fit) * 0.5f,
              (framebufferHeight_ - kHeight * fit) * 0.5f, 1.0f};
    depth_ = 0;
    vertices_.clear();
    indices_.clear();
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
    if (indices_.empty() || program_ == 0) {
        vertices_.clear();
        indices_.clear();
        return;
    }
    glUseProgram(program_);
    glUniform2f(scaleUniform_, 2.0f / framebufferWidth_, -2.0f / framebufferHeight_);
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, texture_);

    glBindBuffer(GL_ARRAY_BUFFER, vertexBuffer_);
    glBufferData(GL_ARRAY_BUFFER, vertices_.size() * sizeof(Vertex), vertices_.data(),
                 GL_STREAM_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, indexBuffer_);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices_.size() * sizeof(uint16_t), indices_.data(),
                 GL_STREAM_DRAW);

    const auto offset = [](size_t bytes) { return reinterpret_cast<const void*>(bytes); };
    glEnableVertexAttribArray(0);
    glEnableVertexAttribArray(1);
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), offset(offsetof(Vertex, x)));
    glVertexAttribPointer(1, 2, GL_UNSIGNED_SHORT, GL_TRUE, sizeof(Vertex),
                          offset(offsetof(Vertex, u)));
    glVertexAttribPointer(2, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(Vertex),
                          offset(offsetof(Vertex, r)));
    glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(indices_.size()), GL_UNSIGNED_SHORT, nullptr);

    vertices_.clear();
    indices_.clear();
}

void Renderer::reserve(int count) {
    if (static_cast<int>(vertices_.size()) + count > kMaxVertices) flush();
}

int Renderer::emit(Vec2 p, Color c) {
    // Premultiply.
    const int a = c.a;
    vertices_.push_back({p.x, p.y, whiteU_, whiteV_, static_cast<uint8_t>(c.r * a / 255),
                         static_cast<uint8_t>(c.g * a / 255), static_cast<uint8_t>(c.b * a / 255),
                         c.a});
    return static_cast<int>(vertices_.size()) - 1;
}

void Renderer::triangle(int a, int b, int c) {
    indices_.push_back(static_cast<uint16_t>(a));
    indices_.push_back(static_cast<uint16_t>(b));
    indices_.push_back(static_cast<uint16_t>(c));
}

void Renderer::quadIndices(int a, int b, int c, int d) {
    triangle(a, b, c);
    triangle(a, c, d);
}

void Renderer::rect(const Rect& r, Color color) { verticalGradient(r, color, color); }

void Renderer::verticalGradient(const Rect& r, Color top, Color bottom) {
    top = top.alpha(state_.opacity);
    bottom = bottom.alpha(state_.opacity);
    if ((top.a == 0 && bottom.a == 0) || r.w <= 0 || r.h <= 0) return;
    reserve(4);
    const Vec2 a = toDevice({r.x, r.y});
    const Vec2 b = toDevice({r.right(), r.bottom()});
    const int i0 = emit(a, top);
    const int i1 = emit({b.x, a.y}, top);
    const int i2 = emit(b, bottom);
    const int i3 = emit({a.x, b.y}, bottom);
    quadIndices(i0, i1, i2, i3);
}

void Renderer::fillScreen(Color color) {
    color = color.alpha(state_.opacity);
    if (vertices_.empty() && indices_.empty() && color.a == 255) {
        glClearColor(color.r / 255.0f, color.g / 255.0f, color.b / 255.0f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        return;
    }
    rect({-400.0f, -400.0f, kWidth + 800.0f, kHeight + 800.0f}, color);
}

void Renderer::shadedQuad(const Vec2 (&corners)[4], const Color (&colors)[4]) {
    reserve(4);
    const int base = static_cast<int>(vertices_.size());
    for (int i = 0; i < 4; ++i) emit(toDevice(corners[i]), colors[i].alpha(state_.opacity));
    quadIndices(base, base + 1, base + 2, base + 3);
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
    const int base = static_cast<int>(vertices_.size());
    for (int i = 0; i < 4; ++i) {
        const Color c = i < 2 ? top : bottom;
        // Premultiplied blending: colour with no alpha is added light.
        vertices_.push_back({p[i].x, p[i].y, u[i == 1 || i == 2], v[i >= 2],
                             static_cast<uint8_t>(c.r * c.a / 255), static_cast<uint8_t>(c.g * c.a / 255),
                             static_cast<uint8_t>(c.b * c.a / 255), glow ? uint8_t{0} : c.a});
    }
    quadIndices(base, base + 1, base + 2, base + 3);
}

// Convex fill with a one pixel fringe centred on the true edge.
void Renderer::fillDevice(const Vec2* p, int n, Color color) {
    if (n < 3 || color.a == 0) return;
    float area = 0.0f;
    for (int i = 0; i < n; ++i) area += cross(p[i], p[(i + 1) % n]);
    const float winding = area >= 0.0f ? 1.0f : -1.0f;

    // Outward normal of the edge starting at i.
    Vec2 normals[kMaxPoints];
    for (int i = 0; i < n; ++i) {
        const Vec2 e = p[(i + 1) % n] - p[i];
        const float len = length(e);
        normals[i] = len > 1e-4f ? Vec2{e.y * winding / len, -e.x * winding / len} : Vec2{};
    }

    reserve(n * 2);
    const Color clear{0, 0, 0, 0};
    const int base = static_cast<int>(vertices_.size());
    for (int i = 0; i < n; ++i) {
        const Vec2 n0 = normals[(i + n - 1) % n];
        const Vec2 n1 = normals[i];
        const Vec2 miter = (n0 + n1) * (0.5f / std::max(0.35f, 1.0f + dot(n0, n1)));
        emit(p[i] - miter, color);
        emit(p[i] + miter, clear);
    }
    for (int i = 2; i < n; ++i) triangle(base, base + (i - 1) * 2, base + i * 2);
    for (int i = 0; i < n; ++i) {
        const int j = (i + 1) % n;
        quadIndices(base + i * 2, base + i * 2 + 1, base + j * 2 + 1, base + j * 2);
    }
}

// Band of the given width along a path, with a fringe on both sides.
void Renderer::strokeDevice(const Vec2* p, const Vec2* normals, int n, bool closed,
                            float halfWidth, Color color) {
    if (n < 2 || color.a == 0 || halfWidth <= 0.0f) return;
    if (halfWidth < 0.5f) color = color.alpha(halfWidth * 2.0f);
    const float core = std::max(0.0f, halfWidth - 0.5f);
    const float fringe = std::max(1.0f, halfWidth + 0.5f);

    reserve(n * 4);
    const Color clear{0, 0, 0, 0};
    const int base = static_cast<int>(vertices_.size());
    for (int i = 0; i < n; ++i) {
        emit(p[i] + normals[i] * fringe, clear);
        emit(p[i] + normals[i] * core, color);
        emit(p[i] - normals[i] * core, color);
        emit(p[i] - normals[i] * fringe, clear);
    }
    const int segments = closed ? n : n - 1;
    for (int i = 0; i < segments; ++i) {
        const int a = base + i * 4;
        const int b = base + ((i + 1) % n) * 4;
        for (int k = 0; k < 3; ++k) quadIndices(a + k, b + k, b + k + 1, a + k + 1);
    }
}

int Renderer::cornerSegments(float deviceRadius) const {
    return std::min(12, static_cast<int>(std::sqrt(std::max(0.0f, deviceRadius))) + 1);
}

// Outline of a rounded rectangle in device space.
int Renderer::contour(const Rect& r, float radius, Vec2* points, Vec2* normals) const {
    const Vec2 a = toDevice({r.x, r.y});
    const Vec2 b = toDevice({r.right(), r.bottom()});
    const float rad = clampf(radius * state_.scale, 0.0f, std::min(b.x - a.x, b.y - a.y) * 0.5f);
    const int segments = cornerSegments(rad);
    const Vec2 centers[4] = {
        {b.x - rad, b.y - rad}, {a.x + rad, b.y - rad}, {a.x + rad, a.y + rad}, {b.x - rad, a.y + rad}};

    int count = 0;
    for (int corner = 0; corner < 4; ++corner) {
        for (int s = 0; s <= segments; ++s) {
            const float angle = (corner + static_cast<float>(s) / segments) * (kPi * 0.5f);
            const Vec2 normal = fromAngle(angle);
            normals[count] = normal;
            points[count] = centers[corner] + normal * rad;
            ++count;
        }
    }
    return count;
}

void Renderer::roundRect(const Rect& r, float radius, Color color) {
    if (r.w <= 0 || r.h <= 0) return;
    Vec2 points[kMaxPoints];
    Vec2 normals[kMaxPoints];
    const int n = contour(r, radius, points, normals);
    fillDevice(points, n, color.alpha(state_.opacity));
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
    const int n = std::max(8, std::min(64, static_cast<int>(std::sqrt(rad) * 5.0f)));
    const Vec2 c = toDevice(center);
    Vec2 points[kMaxPoints];
    for (int i = 0; i < n; ++i) points[i] = c + fromAngle(kTau * i / n) * rad;
    fillDevice(points, n, color.alpha(state_.opacity));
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
    for (int i = 0; i < n; ++i) {
        const float t = static_cast<float>(i) / (closed ? n : n - 1);
        normals[i] = fromAngle(start + sweep * t);
        points[i] = c + normals[i] * rad;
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
    const Vec2 delta = db - da;
    const float angle = dot(delta, delta) > 1e-6f ? std::atan2(delta.y, delta.x) : 0.0f;
    const int half = std::min(16, static_cast<int>(std::sqrt(rad) * 2.0f) + 2);

    Vec2 points[kMaxPoints];
    int n = 0;
    for (int i = 0; i <= half; ++i) points[n++] = db + fromAngle(angle - kPi * 0.5f + kPi * i / half) * rad;
    for (int i = 0; i <= half; ++i) points[n++] = da + fromAngle(angle + kPi * 0.5f + kPi * i / half) * rad;
    fillDevice(points, n, color.alpha(state_.opacity));
}

void Renderer::sprite(const AtlasSprite& s, Vec2 center, float halfX, float halfY, float angle,
                      Color color) {
    color = color.alpha(state_.opacity);
    if (color.a == 0 || halfX <= 0.0f || halfY <= 0.0f || s.extent == 0) return;
    reserve(4);
    // The cell is a little wider than the shape, so its soft edge is not cut.
    const float grow = static_cast<float>(s.cell) / s.extent * state_.scale;
    const Vec2 c = toDevice(center);
    Vec2 right{halfX * grow, 0.0f};
    Vec2 down{0.0f, halfY * grow};
    if (angle != 0.0f) {
        const Vec2 dir = fromAngle(angle);
        right = dir * (halfX * grow);
        down = Vec2{-dir.y, dir.x} * (halfY * grow);
    }

    const float du = 65535.0f / font_.atlasWidth;
    const float dv = 65535.0f / font_.atlasHeight;
    const auto u0 = static_cast<uint16_t>(s.x * du + 0.5f);
    const auto v0 = static_cast<uint16_t>(s.y * dv + 0.5f);
    const auto u1 = static_cast<uint16_t>((s.x + s.cell) * du + 0.5f);
    const auto v1 = static_cast<uint16_t>((s.y + s.cell) * dv + 0.5f);
    const uint8_t r = color.r * color.a / 255, g = color.g * color.a / 255,
                  b = color.b * color.a / 255;

    const int base = static_cast<int>(vertices_.size());
    const Vec2 p0 = c - right - down, p1 = c + right - down, p2 = c + right + down,
               p3 = c - right + down;
    vertices_.push_back({p0.x, p0.y, u0, v0, r, g, b, color.a});
    vertices_.push_back({p1.x, p1.y, u1, v0, r, g, b, color.a});
    vertices_.push_back({p2.x, p2.y, u1, v1, r, g, b, color.a});
    vertices_.push_back({p3.x, p3.y, u0, v1, r, g, b, color.a});
    quadIndices(base, base + 1, base + 2, base + 3);
}

void Renderer::ellipse(Vec2 center, float radiusX, float radiusY, Color color, float angle) {
    // The smallest disc that is not stretched much, to keep the edge one pixel wide.
    const float diameter = 2.0f * std::max(radiusX, radiusY) * state_.scale;
    int size = Font::kDiscs - 1;
    while (size > 0 && diameter > font_.discs[size].extent * 1.3f) --size;
    sprite(font_.discs[size], center, radiusX, radiusY, angle, color);
}

void Renderer::glow(Vec2 center, float radius, Color color) {
    sprite(font_.glow, center, radius, radius, 0.0f, color);
}

void Renderer::light(Vec2 center, float radiusX, float radiusY, Color color) {
    color = color.alpha(state_.opacity);
    if (color.a == 0) return;
    const AtlasSprite& s = font_.glow;
    const float grow = static_cast<float>(s.cell) / s.extent;
    const float x = radiusX * grow, y = radiusY * grow;
    const AtlasArt cell{s.x, s.y, s.cell, s.cell};
    const Vec2 corners[4] = {{center.x - x, center.y - y}, {center.x + x, center.y - y},
                             {center.x + x, center.y + y}, {center.x - x, center.y + y}};
    // art() applies the opacity again, so hand it the colour without.
    const float opacity = state_.opacity;
    state_.opacity = 1.0f;
    art(cell, corners, color, color, true);
    state_.opacity = opacity;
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
    const uint8_t r = color.r * color.a / 255, g8 = color.g * color.a / 255,
                  b = color.b * color.a / 255;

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
            const int base = static_cast<int>(vertices_.size());
            vertices_.push_back({x0, y0, u0, v0, r, g8, b, color.a});
            vertices_.push_back({x1, y0, u1, v0, r, g8, b, color.a});
            vertices_.push_back({x1, y1, u1, v1, r, g8, b, color.a});
            vertices_.push_back({x0, y1, u0, v1, r, g8, b, color.a});
            quadIndices(base, base + 1, base + 2, base + 3);
        }
        pen.x += g->advance * k;
    }
}
