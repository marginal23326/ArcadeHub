#pragma once

#include "games/block_stack/block_stack_game.h"
#include "gfx/renderer.h"

// Pictures that stand in for words, so the game reads without any English.
// `size` is roughly half the height of the drawing.
namespace stack {

void drawStar(Renderer& r, Vec2 center, float size, Color color);
void drawHeart(Renderer& r, Vec2 center, float size, Color color);
void drawTrophy(Renderer& r, Vec2 center, float size, Color color);
void drawFloorsIcon(Renderer& r, Vec2 center, float size, Color color);  // floors built
void drawFlame(Renderer& r, Vec2 center, float size);                    // perfect streak
void drawHourglass(Renderer& r, Vec2 center, float size, Color color);   // slow time
void drawArrow(Renderer& r, Vec2 from, Vec2 to, float width, Color color);
void drawTower(Renderer& r, Vec2 center, float size);  // the two ways to build
void drawCraneIcon(Renderer& r, Vec2 center, float size);

// Round badges, each with its own shape and colour.
void drawZoneBadge(Renderer& r, int style, Vec2 center, float radius);
void drawTwistBadge(Renderer& r, Twist twist, Vec2 center, float radius);
void drawSpecialIcon(Renderer& r, Special special, Vec2 center, float size);
Color specialColor(Special special);

// What a blueprint does, as a picture.
void drawPerkIcon(Renderer& r, Blueprint perk, StackMode mode, Vec2 center, float size);
const char* perkWord(Blueprint perk, StackMode mode);  // one very simple word

}  // namespace stack
