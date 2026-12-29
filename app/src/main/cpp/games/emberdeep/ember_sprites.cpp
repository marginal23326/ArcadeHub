#include "games/emberdeep/ember_sprites.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#include "core/math.h"

namespace ember {
namespace {

AtlasArt gSprites[static_cast<int>(Sprite::Count)];

// A tiny supersampled rasteriser: shapes paint over each other in order, each
// with its own shade of grey that the game later tints.
class Canvas {
public:
    static constexpr int kSamples = 3;

    Canvas(int w, int h)
        : w_(w), h_(h), lum_(static_cast<size_t>(w * h) * kSamples * kSamples, 0),
          cov_(static_cast<size_t>(w * h) * kSamples * kSamples, 0) {}

    // Even-odd fill. `shadeAt` gives the grey at a point in sprite pixels.
    template <class Shade>
    void fill(const std::vector<Vec2>& points, Shade shadeAt) {
        float top = 1e9f, bottom = -1e9f;
        for (const Vec2& p : points) {
            top = std::min(top, p.y);
            bottom = std::max(bottom, p.y);
        }
        const int sw = w_ * kSamples, sh = h_ * kSamples;
        const int first = std::max(0, static_cast<int>(top * kSamples));
        const int last = std::min(sh - 1, static_cast<int>(bottom * kSamples));
        std::vector<float> cuts;
        for (int row = first; row <= last; ++row) {
            const float y = (row + 0.5f) / kSamples;
            cuts.clear();
            for (size_t i = 0; i < points.size(); ++i) {
                const Vec2 a = points[i], b = points[(i + 1) % points.size()];
                if ((a.y <= y) != (b.y <= y)) cuts.push_back(a.x + (b.x - a.x) * (y - a.y) / (b.y - a.y));
            }
            std::sort(cuts.begin(), cuts.end());
            for (size_t i = 0; i + 1 < cuts.size(); i += 2) {
                const int x0 = std::max(0, static_cast<int>(std::ceil(cuts[i] * kSamples - 0.5f)));
                const int x1 = std::min(sw - 1, static_cast<int>(std::floor(cuts[i + 1] * kSamples - 0.5f)));
                for (int x = x0; x <= x1; ++x) {
                    const size_t at = static_cast<size_t>(row) * sw + x;
                    lum_[at] = static_cast<uint8_t>(saturate(shadeAt((x + 0.5f) / kSamples, y)) * 255.0f);
                    cov_[at] = 255;
                }
            }
        }
    }
    void polygon(const std::vector<Vec2>& points, float grey) {
        fill(points, [grey](float, float) { return grey; });
    }
    void ellipse(Vec2 c, float rx, float ry, float grey, float angle = 0.0f) {
        std::vector<Vec2> points;
        const Vec2 dir = fromAngle(angle);
        for (int i = 0; i < 24; ++i) {
            const Vec2 p = fromAngle(kTau * i / 24);
            points.push_back({c.x + dir.x * p.x * rx - dir.y * p.y * ry, c.y + dir.y * p.x * rx + dir.x * p.y * ry});
        }
        polygon(points, grey);
    }
    // A tapering stroke along a quadratic curve.
    void curve(Vec2 a, Vec2 m, Vec2 b, float w0, float w1, float grey0, float grey1) {
        constexpr int kSteps = 12;
        Vec2 previous = a;
        for (int i = 1; i <= kSteps; ++i) {
            const float t = static_cast<float>(i) / kSteps, u = 1.0f - t;
            const Vec2 p = a * (u * u) + m * (2.0f * u * t) + b * (t * t);
            const Vec2 n = normalize({-(p.y - previous.y), p.x - previous.x});
            const float h0 = (w0 + (w1 - w0) * (t - 1.0f / kSteps)) * 0.5f, h1 = (w0 + (w1 - w0) * t) * 0.5f;
            const float grey = grey0 + (grey1 - grey0) * t;
            polygon({previous + n * h0, p + n * h1, p - n * h1, previous - n * h0}, grey);
            ellipse(p, h1, h1, grey);
            previous = p;
        }
    }
    // A pointed leaf with a lit half and a dark midrib.
    void leaf(Vec2 base, float angle, float length, float width, float grey) {
        const Vec2 along = fromAngle(angle), side{-along.y, along.x};
        std::vector<Vec2> left{base}, right{base};
        for (int i = 1; i < 10; ++i) {
            const float t = i / 10.0f;
            const float bulge = std::sin(t * kPi) * (1.15f - 0.45f * t) * width * 0.5f;
            left.push_back(base + along * (length * t) + side * bulge);
            right.push_back(base + along * (length * t) - side * bulge);
        }
        const Vec2 tip = base + along * length;
        std::vector<Vec2> whole = left, half = right;
        whole.push_back(tip);
        half.push_back(tip);
        for (int i = static_cast<int>(right.size()) - 1; i > 0; --i) whole.push_back(right[i]);
        polygon(whole, grey * 0.76f);
        polygon(half, grey);
        curve(base, base + along * (length * 0.5f), base + along * (length * 0.82f), width * 0.09f, 0.4f,
              grey * 0.55f, grey * 0.65f);
    }

    AtlasArt commit(Font& font) const {
        std::vector<uint8_t> lum(static_cast<size_t>(w_ * h_)), cov(lum.size());
        for (int y = 0; y < h_; ++y) {
            for (int x = 0; x < w_; ++x) {
                int sumL = 0, sumA = 0;
                for (int j = 0; j < kSamples; ++j) {
                    for (int i = 0; i < kSamples; ++i) {
                        const size_t at = static_cast<size_t>(y * kSamples + j) * (w_ * kSamples) + x * kSamples + i;
                        sumL += lum_[at] * cov_[at];
                        sumA += cov_[at];
                    }
                }
                lum[y * w_ + x] = static_cast<uint8_t>(sumA ? sumL / sumA : 0);
                cov[y * w_ + x] = static_cast<uint8_t>(sumA / (kSamples * kSamples));
            }
        }
        return font.addArt(w_, h_, lum.data(), cov.data());
    }

private:
    int w_, h_;
    std::vector<uint8_t> lum_, cov_;
};

// Repeatable noise, so the art is the same on every start.
struct Noise {
    uint32_t state;
    float next() {
        state = state * 1664525u + 1013904223u;
        return static_cast<float>(state >> 8) / 16777216.0f;
    }
    float range(float a, float b) { return a + (b - a) * next(); }
};

Canvas paint(Sprite id) {
    Noise n{0x9E3779B9u + static_cast<uint32_t>(id) * 7919u};
    switch (id) {
        case Sprite::Leaf: {
            Canvas c(28, 44);
            c.leaf({14.0f, 43.0f}, -kPi * 0.5f, 42.0f, 25.0f, 1.0f);
            return c;
        }
        case Sprite::Tuft: {
            Canvas c(56, 40);
            for (int i = 0; i < 11; ++i) {
                const float x = 14.0f + i * 2.8f + n.range(-2.0f, 2.0f);
                const float lean = (i - 5) * 4.2f + n.range(-4.0f, 4.0f);
                const float tall = n.range(17.0f, 36.0f) - std::fabs(i - 5.0f) * 1.6f;
                const float grey = n.range(0.68f, 1.0f);
                c.curve({x, 41.0f}, {x + lean * 0.25f, 40.0f - tall * 0.75f}, {x + lean, 40.0f - tall}, 4.6f, 0.6f,
                        grey * 0.55f, grey);
            }
            return c;
        }
        case Sprite::Reed: {
            Canvas c(40, 88);
            for (int i = 0; i < 5; ++i) {
                const float x = 12.0f + i * 4.0f;
                const float lean = (i - 2) * 6.0f + n.range(-3.0f, 3.0f);
                const float tall = n.range(52.0f, 82.0f);
                c.curve({x, 89.0f}, {x, 88.0f - tall * 0.7f}, {x + lean, 88.0f - tall}, 3.6f, 0.8f, 0.45f, 0.95f);
                if (i % 2 == 0) c.ellipse({x + lean * 0.93f, 93.0f - tall}, 2.8f, 8.0f, 1.0f, lean * 0.012f);
            }
            return c;
        }
        case Sprite::Fern: {
            Canvas c(88, 72);
            const Vec2 a{6.0f, 71.0f}, m{20.0f, -8.0f}, b{84.0f, 40.0f};
            for (int i = 1; i < 13; ++i) {
                const float t = i / 13.0f, u = 1.0f - t;
                const Vec2 p = a * (u * u) + m * (2.0f * u * t) + b * (t * t);
                const Vec2 d = normalize((m - a) * u + (b - m) * t);
                const float angle = std::atan2(d.y, d.x);
                const float size = 22.0f * std::sin(0.35f + t * 2.6f) + 3.0f;
                c.leaf(p, angle - 1.15f, size, size * 0.36f, 0.62f + 0.38f * t);
                c.leaf(p, angle + 1.15f, size, size * 0.36f, 0.55f + 0.35f * t);
            }
            c.curve(a, m, b, 3.6f, 1.0f, 0.5f, 0.9f);
            return c;
        }
        case Sprite::Bloom: {
            Canvas c(32, 32);
            for (int i = 0; i < 5; ++i) {
                const float a = -kPi * 0.5f + kTau * i / 5;
                const Vec2 at = Vec2{16.0f, 16.0f} + fromAngle(a) * 7.6f;
                c.ellipse(at, 8.0f, 5.6f, 0.82f, a);
                c.ellipse(at + fromAngle(a) * 1.6f, 5.6f, 3.6f, 1.0f, a);
            }
            c.ellipse({16.0f, 16.0f}, 4.4f, 4.4f, 0.45f);
            return c;
        }
        case Sprite::Bell: {
            Canvas c(28, 32);
            c.fill({{14, 1}, {21, 5}, {24, 16}, {27, 30}, {21, 25}, {17, 31}, {14, 26}, {11, 31}, {7, 25}, {1, 30},
                    {4, 16}, {7, 5}},
                   [](float x, float y) { return 0.62f + 0.38f * (y / 32.0f) - std::fabs(x - 17.0f) * 0.012f; });
            return c;
        }
        case Sprite::Vine: {  // repeats every 96 rows
            Canvas c(36, 96);
            auto stem = [](float y) { return 18.0f + 5.0f * std::sin(y * kTau / 96.0f); };
            for (int y = 0; y < 96; y += 4) {
                c.curve({stem(static_cast<float>(y)), y - 0.5f}, {stem(y + 2.0f), y + 2.0f},
                        {stem(y + 4.0f), y + 4.5f}, 3.0f, 3.0f, 0.55f, 0.55f);
            }
            for (int i = 0; i < 7; ++i) {
                const float y = 7.0f + i * 12.4f;
                const float side = i % 2 ? 1.0f : -1.0f;
                c.leaf({stem(y), y}, kPi * 0.5f - side * n.range(0.8f, 1.25f), n.range(11.0f, 15.0f), 9.0f,
                       n.range(0.72f, 1.0f));
            }
            return c;
        }
        case Sprite::Moss: {  // the tile's top edge sits at row 12
            Canvas c(56, 30);
            for (int i = 0; i < 26; ++i) {
                const float x = n.range(5.0f, 51.0f);
                const float r = n.range(3.5f, 7.0f);
                c.ellipse({x, 14.0f + n.range(-2.0f, 2.0f)}, r, r * 0.8f, n.range(0.55f, 0.75f));
            }
            for (int i = 0; i < 6; ++i) {
                const float x = n.range(5.0f, 50.0f);
                c.curve({x, 15.0f}, {x + 1.0f, 20.0f}, {x + n.range(-2.0f, 2.0f), n.range(21.0f, 29.0f)}, 4.0f, 1.4f,
                        0.62f, 0.45f);
            }
            for (int i = 0; i < 24; ++i) {
                const float x = 4.0f + i * 2.1f + n.range(-1.0f, 1.0f);
                const float y = n.range(9.0f, 13.0f);
                c.ellipse({x, y}, n.range(2.0f, 3.6f), n.range(1.6f, 2.8f), n.range(0.85f, 1.0f));
            }
            return c;
        }
        case Sprite::Clump: {
            Canvas c(128, 128);
            for (int i = 0; i < 120; ++i) {
                const float a = n.range(0.0f, kTau), d = std::sqrt(n.next()) * 44.0f;
                const Vec2 at = Vec2{64.0f, 64.0f} + fromAngle(a) * d;
                const float lit = saturate(0.55f + (64.0f - at.y) / 110.0f + i / 400.0f);
                c.leaf(at - fromAngle(a) * 6.0f, a + n.range(-0.7f, 0.7f), n.range(15.0f, 24.0f), n.range(9.0f, 14.0f),
                       lit);
            }
            return c;
        }
        case Sprite::Cap: {
            Canvas c(40, 28);
            std::vector<Vec2> dome;
            for (int i = 0; i <= 16; ++i) {
                const float a = kPi + kPi * i / 16;
                dome.push_back({20.0f + std::cos(a) * 19.0f, 21.0f + std::sin(a) * 19.0f});
            }
            dome.push_back({30.0f, 25.0f});
            dome.push_back({10.0f, 25.0f});
            c.fill(dome, [](float x, float y) { return 1.05f - y / 46.0f - std::fabs(x - 16.0f) / 90.0f; });
            c.ellipse({20.0f, 22.0f}, 16.0f, 3.0f, 0.42f);
            c.ellipse({13.0f, 10.0f}, 3.6f, 2.6f, 1.0f);
            c.ellipse({24.0f, 7.0f}, 2.4f, 1.8f, 1.0f);
            c.ellipse({29.0f, 14.0f}, 2.8f, 2.2f, 1.0f);
            return c;
        }
        case Sprite::Bramble:
        case Sprite::Thorns: {
            // The same tangle twice: stems alone, then only the tips of its thorns.
            Noise m{424242u};
            Canvas c(48, 34);
            for (int i = 0; i < 6; ++i) {
                const Vec2 a{m.range(2.0f, 16.0f) + i * 4.0f, 35.0f};
                const Vec2 b{m.range(4.0f, 44.0f), m.range(8.0f, 24.0f)};
                const Vec2 mid{(a.x + b.x) * 0.5f + m.range(-14.0f, 14.0f), m.range(0.0f, 24.0f)};
                if (id == Sprite::Bramble) c.curve(a, mid, b, 4.6f, 2.0f, 0.5f, 0.95f);
            }
            for (int i = 0; i < 9; ++i) {
                const float x = 4.0f + i * 5.0f + m.range(-1.0f, 1.0f);
                const float y = (i % 2 ? 5.0f : 13.0f) + m.range(-2.0f, 3.0f);
                const float lean = m.range(-4.0f, 4.0f);
                if (id == Sprite::Bramble) {
                    c.polygon({{x - 3.5f, y + 17.0f}, {x + lean, y}, {x + 3.5f, y + 17.0f}}, 0.82f);
                } else {
                    c.polygon({{x - 1.9f + lean * 0.5f, y + 8.0f}, {x + lean, y - 1.0f}, {x + 1.9f + lean * 0.5f, y + 8.0f}},
                              1.0f);
                }
            }
            return c;
        }
        case Sprite::Crystal: {
            Canvas c(36, 80);
            c.polygon({{18, 1}, {29, 20}, {27, 79}, {9, 79}, {7, 20}}, 0.72f);
            c.polygon({{18, 1}, {7, 20}, {9, 79}, {15, 79}, {14, 25}}, 0.5f);
            c.fill({{18, 1}, {14, 25}, {15, 79}, {22, 79}, {23, 24}},
                   [](float, float y) { return 1.0f - y / 220.0f; });
            c.polygon({{18, 1}, {23, 24}, {29, 20}}, 0.92f);
            c.curve({14.0f, 25.0f}, {14.5f, 50.0f}, {15.0f, 79.0f}, 1.6f, 1.2f, 1.0f, 0.8f);
            return c;
        }
        case Sprite::Rock: {
            Canvas c(52, 36);
            c.polygon({{6, 12}, {17, 3}, {33, 2}, {46, 9}, {50, 23}, {40, 33}, {16, 34}, {3, 25}}, 0.72f);
            c.polygon({{6, 12}, {17, 3}, {33, 2}, {46, 9}, {33, 13}, {18, 12}}, 1.0f);
            c.polygon({{33, 13}, {46, 9}, {50, 23}, {40, 33}, {36, 22}}, 0.55f);
            return c;
        }
        case Sprite::Roots: {
            Canvas c(56, 100);
            for (int i = 0; i < 6; ++i) {
                const float x = 8.0f + i * 8.0f;
                const float end = n.range(34.0f, 98.0f);
                const Vec2 tip{x + n.range(-12.0f, 12.0f), end};
                c.curve({x, -1.0f}, {x + n.range(-16.0f, 16.0f), end * 0.55f}, tip, n.range(3.5f, 6.0f), 0.7f, 0.9f, 0.6f);
                c.curve({x, end * 0.3f}, {x + n.range(-9.0f, 9.0f), end * 0.45f},
                        {x + n.range(-16.0f, 16.0f), end * 0.62f}, 2.2f, 0.5f, 0.75f, 0.55f);
            }
            return c;
        }
        case Sprite::Chain: {  // repeats every 32 rows
            Canvas c(16, 64);
            for (int i = 0; i < 2; ++i) {
                const float y = i * 32.0f;
                for (float side : {-1.0f, 1.0f}) {
                    c.curve({8.0f, y + 1.0f}, {8.0f + side * 11.0f, y + 11.0f}, {8.0f, y + 21.0f}, 3.6f, 3.6f,
                            side < 0 ? 1.0f : 0.62f, side < 0 ? 0.8f : 0.5f);
                }
                c.curve({8.0f, y + 17.0f}, {8.0f, y + 26.0f}, {8.0f, y + 34.0f}, 4.2f, 4.2f, 0.7f, 0.7f);
            }
            return c;
        }
        case Sprite::Cracks: {
            Canvas c(48, 48);
            for (int i = 0; i < 4; ++i) {
                Vec2 p{24.0f, 24.0f};
                const float heading = kTau * i / 4 + n.range(-0.5f, 0.5f);
                for (int k = 0; k < 3; ++k) {
                    const Vec2 q = p + fromAngle(heading + n.range(-0.8f, 0.8f)) * n.range(5.0f, 9.0f);
                    c.curve(p, (p + q) * 0.5f, q, 3.4f - k, 2.4f - k * 0.8f, 1.0f, 0.8f);
                    p = q;
                }
            }
            return c;
        }
        case Sprite::Tendril: {
            Canvas c(48, 112);
            c.curve({22.0f, 113.0f}, {44.0f, 68.0f}, {20.0f, 40.0f}, 10.0f, 5.0f, 0.55f, 0.85f);
            c.curve({20.0f, 40.0f}, {4.0f, 16.0f}, {26.0f, 10.0f}, 5.0f, 2.4f, 0.85f, 0.95f);
            c.curve({26.0f, 10.0f}, {40.0f, 8.0f}, {34.0f, 22.0f}, 2.4f, 0.6f, 0.95f, 1.0f);
            for (int i = 0; i < 6; ++i) {
                const float y = 98.0f - i * 13.0f;
                const float x = 28.0f + 6.0f * std::sin(i * 1.3f);
                const float side = i % 2 ? 1.0f : -1.0f;
                c.polygon({{x, y - 5.0f}, {x + side * 14.0f, y - 11.0f}, {x, y + 3.0f}}, 0.8f);
            }
            return c;
        }
        case Sprite::Canopy: {  // hangs from its flat top
            Canvas c(224, 112);
            c.polygon({{4, 0}, {220, 0}, {200, 26}, {150, 40}, {96, 30}, {44, 46}, {18, 22}}, 0.62f);
            for (int i = 0; i < 230; ++i) {
                const float x = n.range(12.0f, 212.0f);
                const float droop = 40.0f + 30.0f * std::sin(x * 0.043f) * std::sin(x * 0.017f + 1.0f);
                const float y = n.next() * droop;
                c.leaf({x, y}, kPi * 0.5f + n.range(-1.1f, 1.1f), n.range(16.0f, 28.0f), n.range(10.0f, 15.0f),
                       saturate(0.62f + y / 180.0f + n.range(-0.1f, 0.12f)));
            }
            return c;
        }
        case Sprite::Column: {
            Canvas c(72, 200);
            std::vector<Vec2> left, right;
            for (int i = 0; i <= 14; ++i) {
                const float y = i * 200.0f / 14;
                const float t = std::fabs(i - 7) / 7.0f;
                const float half = 14.0f + 18.0f * t * t * t + n.range(-4.0f, 4.0f);
                left.push_back({36.0f - half, y});
                right.push_back({36.0f + half + n.range(-3.0f, 3.0f), y});
            }
            std::vector<Vec2> body = left;
            body.insert(body.end(), right.rbegin(), right.rend());
            c.polygon(body, 1.0f);
            for (int i = 0; i < 12; ++i) {
                const float y = n.range(12.0f, 188.0f), x = n.range(26.0f, 40.0f);
                c.polygon({{x, y}, {x + n.range(8.0f, 16.0f), y + 2.0f}, {x + 3.0f, y + n.range(8.0f, 22.0f)}}, 0.84f);
            }
            return c;
        }
        case Sprite::Shaft: {  // a soft beam, fading down and to the sides
            Canvas c(48, 160);
            for (int y = 0; y < 160; y += 2) {
                for (int x = 0; x < 48; x += 2) {
                    const float side = 1.0f - std::fabs((x + 1.0f) / 24.0f - 1.0f);
                    const float fall = 1.0f - y / 160.0f;
                    const float grey = side * side * fall;
                    const float fx = static_cast<float>(x), fy = static_cast<float>(y);
                    c.polygon({{fx, fy}, {fx + 2, fy}, {fx + 2, fy + 2}, {fx, fy + 2}}, grey);
                }
            }
            return c;
        }
        case Sprite::Drop: {
            Canvas c(12, 24);
            c.polygon({{6, 0}, {10, 15}, {9, 20}, {6, 23}, {3, 20}, {2, 15}}, 0.85f);
            c.ellipse({5.0f, 17.0f}, 2.0f, 3.0f, 1.0f);
            return c;
        }
        case Sprite::Flame: {
            Canvas c(32, 48);
            c.polygon({{17, 1}, {20, 13}, {28, 23}, {30, 34}, {24, 45}, {16, 47}, {8, 45}, {2, 34}, {6, 22}, {10, 27},
                       {11, 13}},
                      0.72f);
            c.polygon({{16, 18}, {22, 31}, {22, 39}, {16, 45}, {10, 39}, {11, 31}}, 1.0f);
            return c;
        }
        case Sprite::Gear: {
            Canvas c(128, 128);
            std::vector<Vec2> outer;
            for (int i = 0; i < 12; ++i) {
                const float a = kTau * i / 12, step = kTau / 48;
                outer.push_back(Vec2{64, 64} + fromAngle(a - step) * 62.0f);
                outer.push_back(Vec2{64, 64} + fromAngle(a + step) * 62.0f);
                outer.push_back(Vec2{64, 64} + fromAngle(a + step * 1.6f) * 52.0f);
                outer.push_back(Vec2{64, 64} + fromAngle(a + step * 2.4f) * 52.0f);
            }
            c.polygon(outer, 0.9f);
            c.ellipse({64, 64}, 43.0f, 43.0f, 0.0f);
            for (int i = 0; i < 6; ++i) {
                const Vec2 d = fromAngle(kTau * i / 6);
                c.curve(Vec2{64, 64}, Vec2{64, 64} + d * 22.0f, Vec2{64, 64} + d * 46.0f, 9.0f, 9.0f, 0.75f, 0.75f);
            }
            c.ellipse({64, 64}, 15.0f, 15.0f, 1.0f);
            c.ellipse({64, 64}, 6.0f, 6.0f, 0.3f);
            return c;
        }
        case Sprite::Lava: {  // a wavy surface that repeats sideways
            Canvas c(48, 32);
            std::vector<Vec2> body{{48, 32}, {0, 32}};
            for (int x = 0; x <= 48; x += 3) body.push_back({static_cast<float>(x), 7.0f + 3.0f * std::sin(x * kTau / 48)});
            c.fill(body, [](float x, float y) {
                const float crest = 7.0f + 3.0f * std::sin(x * kTau / 48);
                return y - crest < 4.0f ? 1.0f : 0.82f - (y - crest) / 70.0f;
            });
            c.ellipse({12.0f, 20.0f}, 6.0f, 2.5f, 0.98f);
            c.ellipse({34.0f, 25.0f}, 8.0f, 2.5f, 0.9f);
            return c;
        }
        case Sprite::Count: break;
    }
    return Canvas(1, 1);
}

}  // namespace

void bakeSprites(Font& font) {
    for (int i = 0; i < static_cast<int>(Sprite::Count); ++i) gSprites[i] = paint(static_cast<Sprite>(i)).commit(font);
}

const AtlasArt& sprite(Sprite id) { return gSprites[static_cast<int>(id)]; }

}  // namespace ember
