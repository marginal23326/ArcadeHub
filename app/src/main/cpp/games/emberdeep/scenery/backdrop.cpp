// Sky, far scenery, weather and the shadows at the edge of the screen.
#include "games/emberdeep/scenery/common.h"

namespace ember::cave {
namespace {

int regionOf(const Biome& b) { return static_cast<int>(&b - &biome(0)); }

void scenery(Renderer& r, int region, Vec2 camera, Color sky, float k, float time) {
    const Biome& b = biome(region);
    const Toward toward{sky, k};

    // Pillars far off.
    const float shift = camera.x * T * 0.16f;
    constexpr float kSpan = 470.0f;
    const int first = static_cast<int>(std::floor(shift / kSpan)) - 1;
    for (int i = first; i * kSpan - shift < W + 200.0f; ++i) {
        const uint32_t h = hash(i, 5);
        const float x = i * kSpan - shift + unit(h, 3) * 220.0f;
        const float w = 80.0f + unit(h, 11) * 120.0f;
        const float y = -80.0f - unit(h, 19) * 240.0f - wrap(camera.y * T * 0.05f, 80.0f);
        stand(r, Sprite::Column, {x, H + 40.0f}, w, H + 40.0f - y, (unit(h, 7) - 0.5f) * 90.0f, h & 1,
              toward(b.haze, 0.9f), toward(mix(b.haze, b.mist, 0.8f), 1.0f));
    }

    const Vec2 mid{camera.x * T * 0.34f, camera.y * T * 0.28f};
    switch (region) {
        case kFens: fensScenery(r, b, toward, mid); break;
        case kSky: skyScenery(r, camera, time, b, toward, mid); break;
        case kCistern: cisternScenery(r, camera, time, b, toward); break;
        case kMoss: mossScenery(r, camera, time, b, toward, mid); break;
        case kCrystal: crystalScenery(r, time, b, toward, mid); break;
        case kForge: forgeScenery(r, k, time, b, toward, mid); break;
        default: heartScenery(r, k, time, b, toward, mid); break;
    }
}

void weather(Renderer& r, int region, Vec2 camera, float k, float time) {
    const Biome& b = biome(region);
    const Drift place{camera, time};
    switch (region) {
        case kMoss: mossWeather(r, k, time, b, place); break;
        case kCrystal: crystalWeather(r, k, time, b, place); break;
        case kForge: forgeWeather(r, k, time, b, place); break;
        case kFens: fensWeather(r, k, time, b, place); break;
        case kSky: skyWeather(r, k, time, place); break;
        case kCistern: cisternWeather(r, k, time, b, place); break;
        default: heartWeather(r, k, time, b, place); break;
    }
}

}  // namespace

}  // namespace ember::cave

namespace ember {

using namespace cave;

void drawBackdrop(Renderer& r, Vec2 camera, const Biome& from, const Biome& to, float blend, float time) {
    Color sky = mix(from.sky, to.sky, blend);
    const bool arriving = blend >= 0.5f;
    const int region = regionOf(arriving ? to : from);
    // Scenery fades out and back in across a change of depth.
    const float k = saturate(std::fabs(blend - 0.5f) * 2.0f);
    if (region == kHeart) sky = mix(sky, rgb(0x34103A), std::max(0.0f, std::sin(time * 3.6f)) * 0.3f);
    r.fillScreen(sky);

    // Mist pooling low down.
    const Color mist = mix(from.mist, to.mist, blend);
    fadeDown(r, -40.0f, 780.0f, W + 80.0f, 310.0f, mist.alpha(0.0f), mist);

    scenery(r, region, camera, sky, k, time);

    if (region != kForge && region != kHeart) {  // light leaking from above
        const float shift = camera.x * T * 0.25f;
        const Color beam = biome(region).beam;
        for (int i = 0; i < 2; ++i) {
            const float x = wrap(i * 1140.0f - shift + unit(hash(i, 3), 3) * 300.0f, 2280.0f) - 200.0f;
            const float sway = std::sin(time * 0.35f + i * 2.0f) * 30.0f;
            const float alpha = (0.14f + 0.05f * std::sin(time * 0.8f + i)) * k;
            const Vec2 c[4] = {{x, -30.0f}, {x + 150.0f, -30.0f}, {x - 130.0f + sway, 840.0f}, {x - 380.0f + sway, 840.0f}};
            r.art(sprite(Sprite::Shaft), c, beam.alpha(alpha), beam.alpha(alpha), true);
        }
    }
    weather(r, region, camera, k, time);
}

// Out of focus shapes close to the eye, and darkness gathering at the edges.
void drawForeground(Renderer& r, Vec2 camera, const Biome& from, const Biome& to, float blend, float time) {
    const bool arriving = blend >= 0.5f;
    const int region = regionOf(arriving ? to : from);
    const float k = saturate(std::fabs(blend - 0.5f) * 2.0f);
    const Biome& b = biome(region);
    const Color black = mix(b.deep, b.leafDark, 0.18f).alpha(k);
    const Color rim = mix(b.deep, b.leafDark, 0.6f).alpha(k);
    const float shift = camera.x * T * 1.3f;

    constexpr float kSpan = 560.0f;
    const int first = static_cast<int>(std::floor(shift / kSpan)) - 1;
    for (int i = first; i * kSpan - shift < W + 300.0f; ++i) {
        const uint32_t h = hash(i, 17);
        const float x = i * kSpan - shift + unit(h, 3) * 240.0f;
        const float sway = std::sin(time * 0.9f + i) * 10.0f;
        const float deep = 80.0f + unit(h, 11) * 60.0f;
        // Below, kept short of the action, and never over another depth's rock.
        const float bx = x + 260.0f;
        if (h % 3 != 0) {
            switch (region) {
                case kFens:
                    stand(r, Sprite::Cap, {bx, H + 30.0f}, 190.0f, deep + 10.0f, sway, h & 1, rim, black);
                    break;
                case kSky: stand(r, Sprite::Tuft, {bx, H + 8.0f}, 220.0f, deep * 0.8f, sway * 2.0f, false, rim, black); break;
                case kCistern:
                case kForge: stand(r, Sprite::Rock, {bx, H + 36.0f}, 300.0f, deep + 20.0f, 0.0f, h & 1, rim, black); break;
                case kHeart: stand(r, Sprite::Tendril, {bx, H + 20.0f}, 100.0f, deep + 60.0f, sway * 2.0f, h & 1, rim, black); break;
                default: break;
            }
        }
    }

    const Color dark = b.deep.alpha(0.72f), none = b.deep.alpha(0.0f);
    fadeAcross(r, 0.0f, 0.0f, 150.0f, H, dark, none);
    fadeAcross(r, W - 150.0f, 0.0f, 150.0f, H, none, dark);
    fadeDown(r, 0.0f, 0.0f, W, 96.0f, dark, none);
}

}  // namespace ember
