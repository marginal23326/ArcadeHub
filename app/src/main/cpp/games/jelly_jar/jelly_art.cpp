#include "games/jelly_jar/jelly_art.h"

#include <algorithm>

#include "games/jelly_jar/jelly_jar_game.h"
#include "ui/theme.h"

namespace jelly {
namespace {

constexpr Color kColors[JellyJarGame::kTiers] = {
    rgb(0xFF5D73), rgb(0xFF9452), rgb(0xFFD23F), rgb(0x9BDB3A), rgb(0x2FD39A), rgb(0x34C3F5),
    rgb(0x5B7CFA), rgb(0x9B72F8), rgb(0xF472B6), rgb(0xEDE6DA), rgb(0xFFC53D)};

constexpr Color kInk = rgb(0x241A2E);

enum class Eyes { Dot, Joy, Big };
enum class Mouth { Smile, Grin };

struct Look {
    Eyes eyes;
    Mouth mouth;
};

// Each size has its own expression, so they read apart by more than colour.
constexpr Look kLooks[JellyJarGame::kTiers] = {
    {Eyes::Dot, Mouth::Smile}, {Eyes::Dot, Mouth::Grin},  {Eyes::Joy, Mouth::Smile},
    {Eyes::Big, Mouth::Smile}, {Eyes::Dot, Mouth::Smile}, {Eyes::Joy, Mouth::Grin},
    {Eyes::Big, Mouth::Grin},  {Eyes::Dot, Mouth::Grin},  {Eyes::Joy, Mouth::Smile},
    {Eyes::Big, Mouth::Smile}, {Eyes::Big, Mouth::Grin}};

}  // namespace

Color color(int tier) { return kColors[std::max(0, std::min(tier, JellyJarGame::kTiers - 1))]; }

void draw(Renderer& r, Vec2 center, float radius, int tier, const Face& face) {
    const float sx = radius * (1.0f + face.squash);
    const float sy = radius * (1.0f - face.squash);
    const Color body = color(tier);

    // A darker disc with a slightly raised body on top leaves a shaded rim.
    r.ellipse(center, sx, sy, shade(body, 0.70f));
    r.ellipse(center + Vec2{0.0f, -radius * 0.055f}, sx * 0.925f, sy * 0.905f, body);
    r.ellipse(center + Vec2{-sx * 0.40f, -sy * 0.53f}, radius * 0.23f, radius * 0.13f,
              theme::kText.alpha(0.55f), -0.6f);

    const Vec2 axis = fromAngle(face.tilt);
    const Vec2 down{-axis.y, axis.x};
    auto at = [&](float x, float y) {
        return center + axis * (x * sx) + down * (y * sy);
    };

    const Look& look = kLooks[std::max(0, std::min(tier, JellyJarGame::kTiers - 1))];
    const Vec2 gaze{face.look.x * 0.045f, face.look.y * 0.045f};
    const float eyeX = 0.31f;
    const float eyeY = -0.06f;
    const float stroke = std::max(3.5f, radius * 0.075f);
    const bool detail = radius >= 24.0f;

    for (int side = -1; side <= 1; side += 2) {
        const float x = side * eyeX + gaze.x;
        const float y = eyeY + gaze.y;
        if (face.mood == Mood::Dizzy) {
            const float d = 0.09f;
            r.line(at(x - d, y - d), at(x + d, y + d), stroke, kInk);
            r.line(at(x - d, y + d), at(x + d, y - d), stroke, kInk);
            continue;
        }
        const bool worried = face.mood == Mood::Worried;
        if (face.blink && !worried) {
            r.line(at(x - 0.10f, y), at(x + 0.10f, y), stroke, kInk);
        } else if (look.eyes == Eyes::Joy && !worried && detail) {
            r.arc(at(x, y + 0.05f), radius * 0.12f, stroke, kPi * 1.08f + face.tilt, kPi * 0.84f,
                  kInk, true);
        } else if (look.eyes == Eyes::Big || worried) {
            const float eye = radius * (worried ? 0.16f : 0.145f);
            r.ellipse(at(x, y), eye, eye * 1.12f, kInk);
            r.ellipse(at(x + 0.04f, y - 0.06f), eye * 0.38f, eye * 0.38f, theme::kText);
        } else {
            r.ellipse(at(x, y), radius * 0.11f, radius * 0.13f, kInk);
            const float glint = radius * 0.035f;
            if (detail) r.ellipse(at(x + 0.03f, y - 0.05f), glint, glint, theme::kText);
        }
    }

    if (!detail) return;

    for (int side = -1; side <= 1; side += 2) {
        r.ellipse(at(side * 0.55f, 0.17f), radius * 0.13f, radius * 0.085f,
                  rgb(0xFF3D6E).alpha(0.32f), face.tilt);
    }

    if (face.mood == Mood::Worried) {
        r.ellipse(at(0.0f, 0.27f), radius * 0.09f, radius * 0.11f, kInk);
    } else if (face.mood == Mood::Dizzy) {
        r.line(at(-0.13f, 0.27f), at(0.13f, 0.27f), stroke, kInk);
    } else if (look.mouth == Mouth::Grin) {
        // An open mouth: a half disc with a tongue.
        Vec2 points[14];
        for (int i = 0; i < 12; ++i) {
            const Vec2 p = fromAngle(kPi * i / 11.0f);
            points[i] = at(p.x * 0.18f, 0.15f + p.y * 0.20f);
        }
        r.polygon(points, 12, kInk);
        r.ellipse(at(0.0f, 0.28f), radius * 0.08f, radius * 0.045f, rgb(0xFF7A93), face.tilt);
    } else {
        r.arc(at(0.0f, 0.11f), radius * 0.15f, stroke, kPi * 0.14f + face.tilt, kPi * 0.72f, kInk,
              true);
    }

    if (tier == JellyJarGame::kTiers - 1) {
        const Color gold = rgb(0xFFF1A8);
        const Vec2 band[4] = {at(-0.34f, -0.62f), at(0.34f, -0.62f), at(0.32f, -0.50f),
                              at(-0.32f, -0.50f)};
        r.polygon(band, 4, gold);
        for (int i = -1; i <= 1; ++i) {
            const float x = i * 0.23f;
            const float peak = i == 0 ? -0.93f : -0.86f;
            const Vec2 spike[3] = {at(x, peak), at(x + 0.12f, -0.61f), at(x - 0.12f, -0.61f)};
            r.polygon(spike, 3, gold);
        }
    }
}

void drawLocked(Renderer& r, Vec2 center, float radius) {
    r.ellipse(center, radius, radius, theme::kSurfaceHigh);
    r.text(TextStyle::Label, "?", center.x, center.y, theme::kTextFaint, Align::Center);
}

}  // namespace jelly
