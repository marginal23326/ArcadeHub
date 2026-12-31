#pragma once

#include "core/color.h"

// The one palette every screen uses.
namespace theme {

inline constexpr Color kWhite = rgb(0xFFFFFF);
inline constexpr Color kBackground = rgb(0x0F1218);
inline constexpr Color kSurface = rgb(0x181D27);
inline constexpr Color kSurfaceHigh = rgb(0x232A38);
inline constexpr Color kStroke = rgb(0x2E3747);
inline constexpr Color kText = rgb(0xF1F4F9);
inline constexpr Color kTextDim = rgb(0x9CA7BA);
inline constexpr Color kTextFaint = rgb(0x647085);
inline constexpr Color kDanger = rgb(0xFB7185);
inline constexpr Color kGold = rgb(0xFCD34D);

// One accent per game.
inline constexpr Color kEmberdeep = rgb(0xFF7A45);
inline constexpr Color kJellyJar = rgb(0xF472B6);
inline constexpr Color kBlockStack = rgb(0xFFB547);
inline constexpr Color kEchoRunner = rgb(0xB98CFF);
inline constexpr Color kOrbitHop = rgb(0x38D6F5);
inline constexpr Color kSnake = rgb(0x4ADE80);

inline constexpr float kRadius = 28.0f;

}  // namespace theme
