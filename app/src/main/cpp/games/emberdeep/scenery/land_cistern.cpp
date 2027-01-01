// Everything that only the Cistern land looks like.
#include "games/emberdeep/scenery/common.h"

namespace ember::cave {
void cisternBackWall(Renderer& r, const Cell& c, bool ceil, const Biome& b, uint32_t pick, float cx, float sway,
    bool flip, Color far, Color near) {
    // Old masonry, fallen away in places.
    if (pick > 9) return;
    const float shift = (c.y & 1) ? T * 0.5f : 0.0f;
    const Color joint = mix(b.sky, b.rock, 0.75f);
    r.rect({c.left + shift * 0.2f, c.top + 2.0f, T - 6.0f, T * 0.5f - 4.0f}, joint.alpha(0.75f));
    r.rect({c.left + 14.0f - shift * 0.3f, c.top + T * 0.5f + 2.0f, T - 10.0f, T * 0.5f - 4.0f}, joint.alpha(0.55f));
    if (ceil && pick < 2) hang(r, Sprite::Vine, {cx, c.top}, 24.0f, 70.0f, 0.0f, sway, flip, far, near);
}

void cisternFloor(Renderer& r, const Cell& c, const Breeze& wind) {
    const Biome& b = biome(c.region);
    const float ground = c.top + T + 2.0f;
    const uint32_t h = c.h;
    const float x = c.left + 14.0f + unit(h, 4) * 32.0f;
    if (h % 7 == 0) {  // fallen blocks
        r.rect({x - 17.0f, ground - 15.0f, 26.0f, 15.0f}, b.lit);
        r.rect({x - 17.0f, ground - 15.0f, 26.0f, 3.0f}, b.edge.alpha(0.6f));
        r.rect({x + 10.0f, ground - 9.0f, 15.0f, 9.0f}, mix(b.lit, b.rock, 0.4f));
    } else if (h % 3 == 0) {
        stand(r, Sprite::Reed, {x, ground}, 24.0f, 28.0f + unit(h, 12) * 22.0f, wind.at(x, ground, 9.0f), h & 512,
              b.leafTip, b.leafDark);
    } else if (h % 11 == 4) {  // a drowned lamp, still glowing
        r.light({x, ground - 12.0f}, 38.0f, 30.0f, b.glow.alpha(0.35f));
        r.ellipse({x, ground - 7.0f}, 8.0f, 7.0f, b.glow);
    } else if (h % 5 == 2) {
        r.ellipse({x, ground - 3.0f}, 24.0f, 3.0f, b.leafTip.alpha(0.35f));
    }
}

void cisternCeiling(Renderer& r, const World& world, const Cell& c, const Breeze& wind, const Biome& b, uint32_t h,
    float x, float top) {
    if (h % 4 == 0) {
        const float tall = 16.0f + unit(h, 8) * 26.0f;
        const Vec2 tip[3] = {{x - 9.0f, top}, {x + 9.0f, top}, {x, top + tall}};
        r.polygon(tip, 3, b.lit);
    } else if (h % 4 == 1) {
        int fall = 1;
        while (fall < 8 && world.at(c.x, c.y + fall) == Tile::Air) ++fall;
        const float t = wrap(wind.time * (0.5f + unit(h, 12) * 0.3f) + unit(h, 20), 1.0f);
        stand(r, Sprite::Drop, {x, c.top + 12.0f + (fall * T - 12.0f) * t * t}, 6.0f, 9.0f + t * 10.0f, 0.0f, false,
              b.bloomA.alpha(0.8f), b.bloomA.alpha(0.8f));
    } else if (h % 7 == 2) {
        hang(r, Sprite::Chain, {x, top}, 13.0f, 40.0f + unit(h, 16) * 30.0f, 0.0f, wind.at(x, top, 4.0f), false, b.leaf,
             b.lit);
    }
}

void cisternWallGrowth(Renderer& r, const Cell& c, float way, const Biome& b, uint32_t h, float face) {
    if (h % 3 == 0) {
        const float bx = way < 0.0f ? face : face - 16.0f;
        r.rect({bx, c.top + 6.0f, 16.0f, 22.0f}, b.lit);
        r.rect({bx, c.top + 32.0f, 11.0f, 22.0f}, mix(b.lit, b.rock, 0.4f));
    }
}

void cisternLandmark(Renderer& r, float time, const Biome& b, Color far, Color body, Color lit, const Slab& slab,
    const Above& at) {
    // the drowned queen
    for (int side = -1; side <= 1; side += 2) {
        slab(side * 150.0f, 0.0f, 280.0f, 26.0f, 22.0f, far);
        slab(side * 150.0f, 270.0f, 300.0f, 36.0f, 36.0f, body);
    }
    slab(0.0f, 0.0f, 150.0f, 80.0f, 30.0f, body);
    slab(0.0f, 140.0f, 205.0f, 46.0f, 20.0f, lit);
    r.ellipse(at(0.0f, 232.0f), 32.0f, 36.0f, lit);
    for (int i = -2; i <= 2; ++i) slab(i * 15.0f, 256.0f, 300.0f - std::abs(i) * 10.0f, 6.0f, 1.0f, lit);
    r.light(at(0.0f, 165.0f), 70.0f, 60.0f, b.glow.alpha(0.3f + 0.08f * std::sin(time * 1.4f)));
    r.ellipse(at(0.0f, 165.0f), 12.0f, 12.0f, b.glow.alpha(0.85f));
}

void cisternScenery(Renderer& r, Vec2 camera, float time, const Biome& b, const Toward& toward) {
    grid({camera.x * T * 0.3f, camera.y * T * 0.24f}, 360.0f, 440.0f, 75, [&](Vec2 p, uint32_t h) {
        const Color wall = toward(b.leafDark, 0.85f), rim = toward(b.leaf, 0.4f);
        const float broken = (h % 4 == 0) ? 90.0f : 0.0f;
        r.rect({p.x - 150.0f, p.y - 40.0f, 40.0f, 330.0f - broken}, wall);
        r.rect({p.x - 164.0f, p.y - 56.0f, 68.0f, 18.0f}, rim);
        if (!broken) {  // the span of an arch to the next pier
            for (int i = 0; i < 8; ++i) {
                const float a = kPi * (i + 0.5f) / 8.0f;
                turn(r, Sprite::Rock, {p.x + 50.0f - std::cos(a) * 160.0f, p.y - 40.0f - std::sin(a) * 110.0f}, 84.0f,
                     34.0f, a - kPi * 0.5f, rim, wall);
            }
        }
        if (h % 3 == 1) hang(r, Sprite::Chain, {p.x, p.y - 140.0f}, 24.0f, 150.0f, 0.0f, std::sin(time * 0.6f) * 8.0f,
                             false, rim, wall);
    });
}

void cisternWeather(Renderer& r, float k, float time, const Biome& b, const Drift& place) {
    for (int i = 0; i < 30; ++i) {  // motes, as if under water
        const uint32_t h = hash(i, 101);
        Vec2 p = place(h, 0.5f, -6.0f, -20.0f - (i % 4) * 7.0f);
        p.x += std::sin(time * 1.1f + i) * 16.0f;
        r.ring(p, 3.0f + unit(h, 24) * 4.0f, 1.5f, b.bloomA.alpha(0.3f * k));
    }
}

}  // namespace ember::cave
