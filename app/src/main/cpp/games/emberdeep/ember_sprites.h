#pragma once

#include "gfx/font.h"

// The shapes Emberdeep's scenery is made of. Each is rasterised once at load into
// the shared atlas, so any leaf, rock or crystal afterwards costs a single quad.
// Sizes are roughly what they cover on a 720p framebuffer.
namespace ember {

enum class Sprite {
    Leaf, Tuft, Reed, Fern, Bloom, Bell, Vine, Moss, Clump, Cap, Bramble, Thorns,
    Crystal, Rock, Roots, Chain, Cracks, Tendril, Canopy, Column, Shaft, Drop,
    Flame, Gear, Lava,
    Count
};

void bakeSprites(Font& font);
const AtlasArt& sprite(Sprite id);

}  // namespace ember
