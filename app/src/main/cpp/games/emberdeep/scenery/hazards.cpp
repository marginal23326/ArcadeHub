// Lava, crystal spikes and thorns.
#include "games/emberdeep/scenery/common.h"

namespace ember::cave {
void hazardBed(Renderer& r, const Cell& c, float time) {
    const Biome& b = biome(c.region);
    const float foot = c.top + T;
    const bool flip = c.h & 1;
    switch (c.region) {
        case kForge: forgeHazard(r, c, time, foot); break;
        case kCrystal: crystalHazard(r, c, foot); break;
        default: {
            const bool moss = c.region == kMoss || c.region == kSky;
            const Color stem = moss ? rgb(0x6B7A2C) : b.leaf, root = moss ? rgb(0x2A3216) : b.leafDark;
            const Color tip = moss ? rgb(0xFF5C74) : rgb(0xFF5CC8);
            r.light({c.left + T * 0.5f, foot - 14.0f}, 44.0f, 34.0f, tip.alpha(0.18f));
            stand(r, Sprite::Bramble, {c.left + T * 0.5f, foot + 2.0f}, T + 14.0f, 48.0f, 0.0f, flip, stem, root);
            stand(r, Sprite::Thorns, {c.left + T * 0.5f, foot + 2.0f}, T + 14.0f, 48.0f, 0.0f, flip, tip, tip);
            break;
        }
    }
}

}  // namespace ember::cave
