#pragma once

// How the hero moves, in tiles and seconds. Shared by the game and by the world
// generator, which proves every route by jumping it with these same numbers.
namespace phys {

constexpr float kGravity = 52.0f;
constexpr float kJumpSpeed = 19.4f;    // about 3.6 tiles
constexpr float kAirJumpSpeed = 17.5f;
constexpr float kBounceSpeed = 31.0f;  // off a puffball, about 9 tiles
constexpr float kMaxFall = 22.0f;
constexpr float kRunSpeed = 8.0f;
constexpr float kGlideFall = 4.0f;
constexpr float kDraftSpeed = 11.0f;   // how fast a warm draught lifts
constexpr float kSwimStroke = 10.0f, kSinkSpeed = 4.0f;
constexpr float kHeroWidth = 0.7f, kHeroHeight = 1.3f;

}  // namespace phys
