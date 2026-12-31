#pragma once

#include "games/block_stack/block_stack_game.h"
#include "gfx/renderer.h"

namespace stack {

// One floor as it should be painted.
struct Look {
    int style = 0;  // zone look
    int index = 0;  // floor number, for colour and which windows are lit
    Special special = Special::None;
    Grade grade = Grade::None;
    float time = 0.0f;
    bool detail = true;  // windows and trim; off when zoomed far out
};

Color floorColor(const Look& look);

// An isometric floor centred on (x, z) with its base at height y.
void drawIsoFloor(Renderer& r, Vec2 origin, float x, float z, float y, float width, float depth,
                  float height, const Look& look);

// A loose box turned by `angle` about the x axis (`aboutX`) or the z axis.
void drawTumbling(Renderer& r, Vec2 origin, float x, float y, float z, float width, float height,
                  float depth, bool aboutX, float angle, Color color);

// A crane floor seen from the front: `center` on screen, turned by `angle`.
void drawFrontFloor(Renderer& r, Vec2 center, float width, float height, float angle,
                    const Look& look);

}  // namespace stack
