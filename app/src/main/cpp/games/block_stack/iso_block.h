#pragma once

#include "gfx/renderer.h"

// Isometric projection: x runs down-right, z down-left, y up.
inline Vec2 isoPoint(Vec2 origin, float x, float y, float z) {
    return {origin.x + (x - z) * 0.866f, origin.y + (x + z) * 0.5f - y};
}
