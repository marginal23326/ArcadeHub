#pragma once

#include "gfx/renderer.h"

// The look of the jellies, shared by the game and the hub card.
namespace jelly {

enum class Mood { Happy, Worried, Dizzy };

struct Face {
    float squash = 0.0f;  // positive is wide and flat, negative is tall
    float tilt = 0.0f;    // radians
    Vec2 look{};          // eye direction, each axis -1 .. 1
    bool blink = false;
    Mood mood = Mood::Happy;
};

// Size index kTiers - 1 is the king and wears a crown.
Color color(int tier);
void draw(Renderer& r, Vec2 center, float radius, int tier, const Face& face = {});
// A flat dark shape for a size not reached yet.
void drawLocked(Renderer& r, Vec2 center, float radius);

}  // namespace jelly
