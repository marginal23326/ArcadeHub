#pragma once

#include "gfx/renderer.h"

// Isometric projection: x runs down-right, z down-left, y up.
inline Vec2 isoPoint(Vec2 origin, float x, float y, float z) {
    return {origin.x + (x - z) * 0.866f, origin.y + (x + z) * 0.5f - y};
}

// A box centred on (x, z) whose base is at height y. Only the three faces that
// can be seen are drawn: sides first, so the top's anti-aliased edge blends over.
inline void drawIsoBlock(Renderer& r, Vec2 origin, float x, float z, float y, float width,
                         float depth, float height, Color color) {
    const float x0 = x - width * 0.5f, x1 = x + width * 0.5f;
    const float z0 = z - depth * 0.5f, z1 = z + depth * 0.5f;
    const float top = y + height;

    r.quad(isoPoint(origin, x0, top, z1), isoPoint(origin, x1, top, z1),
           isoPoint(origin, x1, y, z1), isoPoint(origin, x0, y, z1), shade(color, 0.76f));
    r.quad(isoPoint(origin, x1, top, z1), isoPoint(origin, x1, top, z0),
           isoPoint(origin, x1, y, z0), isoPoint(origin, x1, y, z1), shade(color, 0.56f));
    r.quad(isoPoint(origin, x0, top, z0), isoPoint(origin, x1, top, z0),
           isoPoint(origin, x1, top, z1), isoPoint(origin, x0, top, z1), color);
}
