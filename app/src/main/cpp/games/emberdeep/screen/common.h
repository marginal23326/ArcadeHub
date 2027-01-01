// Shared by the files that make up EmberScreen (ember_screen.h).
#pragma once

#include "games/emberdeep/ember_screen.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include "games/emberdeep/ember_art.h"
#include "games/emberdeep/ember_icons.h"

namespace screenparts {

using ember::artColor;
using ember::kTile;

constexpr float kViewW = Renderer::kWidth / kTile;
constexpr float kViewH = Renderer::kHeight / kTile;
constexpr Color kGlim = rgb(0x8FF3E0);
constexpr Color kFire = rgb(0xFF7A45);
constexpr Color kFireHot = rgb(0xFFD36B);
constexpr Color kThreat = rgb(0xFF5C74);

struct Move {
    Ability ability;
    const char* name;
    const char* how;
    const char* keys;  // see drawKeys
};

constexpr Move kMoves[] = {
    {kSlam, "Smash Down", "Jump, then press DOWN to break floors", "O v"},
    {kDash, "Dash", "Press LEFT or RIGHT twice", "> >"},
    {kWings, "Double Jump", "Press OK again in the air", "O O"},
    {kClaws, "Wall Climb", "Push into a wall and press OK", "> O"},
    {kGlide, "Glide", "Hold OK while falling", "O"},
};

inline void drawBell(Renderer& r, Vec2 at, float size, Color color) {
    const float s = size * 0.5f;
    const Vec2 body[4] = {{at.x - s * 0.42f, at.y - s * 0.75f}, {at.x + s * 0.42f, at.y - s * 0.75f},
                          {at.x + s * 0.8f, at.y + s * 0.55f}, {at.x - s * 0.8f, at.y + s * 0.55f}};
    r.polygon(body, 4, color);
    r.ellipse({at.x, at.y - s * 0.7f}, s * 0.42f, s * 0.32f, color);
    r.ellipse({at.x, at.y + s * 0.78f}, s * 0.22f, s * 0.22f, color);
}

}  // namespace screenparts
