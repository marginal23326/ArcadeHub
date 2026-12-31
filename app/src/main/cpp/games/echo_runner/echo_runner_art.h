#pragma once

#include "games/echo_runner/echo_runner_game.h"
#include "gfx/renderer.h"

// Everything Echo Runner draws in the world. Stateless: the screen owns the
// animation clocks and hands them in.
namespace echoart {

constexpr Color kReal = rgb(0x45EBDD);
constexpr Color kEcho = rgb(0xFF55C6);
constexpr Color kSolid = rgb(0xFFC447);    // gold: solid in both worlds
constexpr Color kNeutral = rgb(0xD9DEFF);  // platforms in both worlds

inline Color worldColor(int world) { return world == 0 ? kReal : world == 1 ? kEcho : kNeutral; }

const char* zoneName(int zone);

// Sky, scenery and floor. `echo` is 0 in the real world and 1 in the echo one;
// `zoneFade` rises from 0 to 1 as the `from` zone gives way to `zone`.
struct Scene {
    int zone, from;
    float zoneFade;
    float echo;
    float distance;
    float time;
    float overdrive;  // 0..1
};
void backdrop(Renderer& r, const Scene& s);
void floor(Renderer& r, const Scene& s, const EchoRunnerGame& game, float shift);

void obstacle(Renderer& r, const EchoRunnerGame& game, const EchoObstacle& o, int zone, float time);

struct Pose {
    float x;     // left edge of the runner's square
    float feet;  // screen y of the soles
    float phase;
    float velocity;
    bool airborne;
    bool sliding;
};
constexpr int kSkins = 5;
const char* skinName(int skin);
void runner(Renderer& r, const Pose& pose, int skin, Color world, float time, float opacity);
// A flat silhouette of a past pose.
void afterimage(Renderer& r, const Pose& pose, Color color);

void powerIcon(Renderer& r, Vec2 center, EchoObstacle::Power power, float size, Color color);

}  // namespace echoart
