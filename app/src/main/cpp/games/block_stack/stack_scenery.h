#pragma once

#include "gfx/renderer.h"

namespace stack {

// The look of one zone of the climb.
struct Zone {
    const char* name;  // one simple word; the badge says the rest
    Color skyTop, skyMiddle, skyBottom;
    Color accent;  // banners and HUD highlights
    Color window;  // lit windows
    float hue, hueStep, saturation, value;  // of its floors
};

const Zone& zone(int style);

// Paints the whole screen: the sky of `from` fading into `to` by `blend`, with
// each zone's scenery. `altitude` is how far the camera has climbed; `ground`
// adds the scenery that belongs to the bottom of the climb.
void drawBackdrop(Renderer& r, int from, int to, float blend, float altitude, float time,
                  bool ground);

// Cheap deterministic noise in [0, 1) for scattering scenery and windows.
float hash01(int seed);

}  // namespace stack
