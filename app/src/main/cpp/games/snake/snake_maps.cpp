#include "games/snake/snake_maps.h"

namespace snake {
namespace {

struct Map {
    const char* name;
    const char* rows[kBoardSize];
};

// '#' is a wall. Every map looks the same after a quarter turn, and leaves the
// eight start cells and their neighbours free.
constexpr Map kMaps[kMapCount] = {
    {"Open",
     {"...........", "...........", "...........", "...........", "...........", "...........",
      "...........", "...........", "...........", "...........", "..........."}},
    {"Pillars",
     {"...........", "...........", "...........", "...#...#...", "...........", ".....#.....",
      "...........", "...#...#...", "...........", "...........", "..........."}},
    {"Cross",
     {"...........", "...........", "...........", ".....#.....", ".....#.....", "...#####...",
      ".....#.....", ".....#.....", "...........", "...........", "..........."}},
    {"Gates",
     {"...........", "...........", "...........", "....##.....", ".......#...", "...#...#...",
      "...#.......", ".....##....", "...........", "...........", "..........."}},
    {"Rooms",
     {"...........", "...........", "...........", "...##.##...", "...#...#...", "...........",
      "...#...#...", "...##.##...", "...........", "...........", "..........."}},
};

}  // namespace

const char* mapName(int map) { return kMaps[map].name; }

void loadMap(int map, std::array<bool, kCells>& walls) {
    for (int y = 0; y < kBoardSize; ++y) {
        for (int x = 0; x < kBoardSize; ++x) walls[y * kBoardSize + x] = kMaps[map].rows[y][x] == '#';
    }
}

}  // namespace snake
