#pragma once

#include "games/orbit_hop/orbit_hop_game.h"
#include "gfx/renderer.h"

// Everything Orbit Hop draws in space. Stateless: the screen owns the clocks.
namespace orbitart {

constexpr Color kAim = rgb(0x5BE3FF);
constexpr Color kPerfect = rgb(0xFFD45C);

const char* zoneName(int zone);

// The sky, for a climb that has reached `zone` (blending from `from`).
void backdrop(Renderer& r, int zone, int from, float fade, float cameraY, float time);
// The energy rails at the sides; `left`/`right` flash after a bounce.
void rails(Renderer& r, float cameraY, float time, float left, float right);

enum class Focus { Passed, Current, Ahead };
void planet(Renderer& r, const OrbitPlanet& p, Vec2 at, Focus focus, float time, float spin, float crack);
void hazard(Renderer& r, const OrbitHazard& h, Vec2 at, float time);
void moon(Renderer& r, const OrbitPlanet& p, Vec2 centre, Vec2 moon);
void mote(Renderer& r, Vec2 at, float time);
// The rising supernova, in screen space; `top` is the screen y of its front.
void supernova(Renderer& r, float top, float time);

constexpr int kShips = 5;
const char* shipName(int ship);
Color trailColor(int ship, float time);
void ship(Renderer& r, int ship, Vec2 at, Vec2 heading, float time, float scale);

}  // namespace orbitart
