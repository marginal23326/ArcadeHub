#pragma once

#include <array>

#include "games/snake/snake_game.h"

namespace snake {

constexpr int kMapCount = 5;

const char* mapName(int map);
void loadMap(int map, std::array<bool, kCells>& walls);

}  // namespace snake
