#pragma once

#include "games/emberdeep/ember_game.h"
#include "gfx/renderer.h"
#include "ui/theme.h"

// How Emberdeep looks. World drawing happens in "world pixels": tiles times
// kTile, with the renderer already translated by the camera.
namespace ember {

constexpr float kTile = 60.0f;

struct Biome {
    const char* name;
    Color sky, haze, rock, shadow, edge, detail;
    Color lit, deep;                  // rock at its face and far inside
    Color leafDark, leaf, leafTip;    // whatever grows here
    Color bloomA, bloomB, glow;       // flowers, crystals, fire
    Color mist, beam;                 // the air
};
const Biome& biome(int region);

inline Vec2 px(Vec2 tiles) { return tiles * kTile; }

// Cave depths, mist and weather, drifting slower than the foreground, in screen
// space. `from` and `to` must come from biome().
void drawBackdrop(Renderer& r, Vec2 camera, const Biome& from, const Biome& to, float blend,
                  float time);
// Only the tiles inside the view and what grows on them. `camera` is the top left
// corner and `hero` the hero's feet, both in tiles.
void drawTiles(Renderer& r, const World& world, Vec2 camera, Vec2 hero, float time, int embers);
// 2 draws everything; 1 and 0 shed the costliest layers on a struggling GPU.
void setSceneryDetail(int level);
// Low grass drawn over whoever walks through it.
void drawUndergrowth(Renderer& r, const World& world, Vec2 camera, Vec2 hero, float time);
// Dark shapes near the lens and a vignette, in screen space.
void drawForeground(Renderer& r, Vec2 camera, const Biome& from, const Biome& to, float blend,
                    float time);
// Lanterns, chests and the shade.
void drawFeatures(Renderer& r, const EmberGame& game, Vec2 camera, float time);

struct HeroPose {
    int facing = 1;
    float squash = 0.0f;  // >0 flattened, <0 stretched
    float run = 0.0f;     // phase of the walk cycle
    bool grounded = true;
    bool flare = false;   // the flame burns taller with focus to spend
    float lean = 0.0f;
    float opacity = 1.0f;
    float rise = 0.0f;     // vertical speed; negative going up
    bool content = false;  // eyes shut happily while healing
    bool hurt = false;
    bool dashing = false;
    bool ghost = false;    // only the shape a dash leaves behind
};
void drawHero(Renderer& r, Vec2 feet, const HeroPose& pose, float time);
void drawFoe(Renderer& r, const Enemy& enemy, int region, float time);
// `hero` and `floor` are in tiles: where the eyes turn and where debris lands.
void drawBoss(Renderer& r, const Boss& boss, Vec2 hero, float floor, float time);
void drawHazard(Renderer& r, const Hazard& hazard, float time);
void drawProjectile(Renderer& r, const Projectile& shot, float time);
void drawPickup(Renderer& r, const Pickup& pickup, float time);

void drawFlame(Renderer& r, Vec2 base, float size, float time, Color outer, Color inner);
void drawHeart(Renderer& r, Vec2 center, float size, Color color);

}  // namespace ember
