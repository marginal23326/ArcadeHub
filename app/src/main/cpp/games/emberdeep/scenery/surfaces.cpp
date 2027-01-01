// Hands each back wall, ceiling, wall and landmark to its land.
#include "games/emberdeep/scenery/common.h"

namespace ember::cave {
void backWall(Renderer& r, const World& world, const Cell& c, const Breeze& wind) {
    const bool floor = world.at(c.x, c.y + 1) == Tile::Rock;
    const bool ceil = world.at(c.x, c.y - 1) == Tile::Rock;
    const bool side = world.at(c.x - 1, c.y) == Tile::Rock || world.at(c.x + 1, c.y) == Tile::Rock;
    if (!floor && !ceil && !side) return;
    const Biome& b = biome(c.region);
    const uint32_t h = hash(c.x, c.y, 11);
    const uint32_t pick = h % 16;
    const float cx = c.left + unit(h, 8) * T, sway = wind.at(cx, c.top, 6.0f);
    const bool flip = h & 0x100000;
    const Color far = mix(b.sky, b.leafDark, 0.85f), near = mix(b.sky, b.leaf, 0.42f);
    switch (c.region) {
        case kMoss: mossBackWall(r, world, c, floor, ceil, side, b, h, pick, cx, sway, flip, far, near); break;
        case kCrystal: crystalBackWall(r, c, floor, ceil, b, h, pick, cx, far); break;
        case kFens: fensBackWall(r, c, floor, ceil, b, h, pick, cx, sway, flip, far, near); break;
        case kSky: skyBackWall(r, c, floor, ceil, pick, cx, sway, flip, far, near); break;
        case kCistern: cisternBackWall(r, c, ceil, b, pick, cx, sway, flip, far, near); break;
        case kForge: forgeBackWall(r, c, wind, ceil, b, h, pick, cx, sway, far, near); break;
        default: heartBackWall(r, c, floor, ceil, pick, cx, sway, flip, far, near); break;
    }
}

void ceiling(Renderer& r, const World& world, const Cell& c, const Breeze& wind) {
    const Biome& b = biome(c.region);
    const uint32_t h = hash(c.x, c.y, 23);
    const float x = c.left + 12.0f + unit(h, 4) * 36.0f;
    const float top = c.top - 4.0f;
    int room = 1;
    while (room < 5 && world.at(c.x, c.y + room) == Tile::Air) ++room;
    switch (c.region) {
        case kMoss: mossCeiling(r, c, wind, b, h, x, top, room); break;
        case kCrystal: crystalCeiling(r, world, c, wind, b, h, x, top); break;
        case kFens: fensCeiling(r, wind, b, h, x, top, room); break;
        case kSky: skyCeiling(r, wind, b, h, x, top, room); break;
        case kCistern: cisternCeiling(r, world, c, wind, b, h, x, top); break;
        case kForge: forgeCeiling(r, wind, b, h, x, top, room); break;
        default: heartCeiling(r, wind, b, h, x, top); break;
    }
}

void wall(Renderer& r, const Cell& c, const Breeze& wind, float way) {
    const Biome& b = biome(c.region);
    const uint32_t h = hash(c.x, c.y, 37 + static_cast<int>(way));
    const float face = way < 0.0f ? c.left : c.left + T;
    const float y = c.top + unit(h, 4) * T;
    switch (c.region) {
        case kMoss: mossWallGrowth(r, c, wind, way, b, h, face, y); break;
        case kFens: fensWallGrowth(r, way, b, h, face, y); break;
        case kSky: skyWallGrowth(r, c, wind, way, b, h, face); break;
        case kCistern: cisternWallGrowth(r, c, way, b, h, face); break;
        case kCrystal: crystalWallGrowth(r, way, b, h, face, y); break;
        case kForge: forgeWallGrowth(r, wind, way, b, h, face, y); break;
        default: heartWallGrowth(r, way, b, h, face, y); break;
    }
}

void landmark(Renderer& r, const Site& s, float time) {
    const Biome& b = biome(s.region);
    const Vec2 foot{(s.x + 0.5f) * T, (s.y + 1.0f) * T + 6.0f};
    const Color far = mix(b.sky, b.haze, 0.75f), body = mix(b.sky, b.leafDark, 0.9f), lit = mix(b.sky, b.leaf, 0.6f);
    const float sway = std::sin(time * 0.6f + s.x) * 5.0f;
    const Slab slab{r, foot};
    const Above at{foot};
    switch (s.region) {
        case kMoss: mossLandmark(r, b, far, body, lit, sway, slab, at); break;
        case kFens: fensLandmark(r, time, b, far, body, slab, at); break;
        case kSky: skyLandmark(r, time, b, foot, far, body, slab, at); break;
        case kCistern: cisternLandmark(r, time, b, far, body, lit, slab, at); break;
        case kCrystal: crystalLandmark(r, time, b, body, lit, at); break;
        case kForge: forgeLandmark(r, time, b, foot, far, body, lit, slab, at); break;
        default: break;
    }
}

}  // namespace ember::cave
