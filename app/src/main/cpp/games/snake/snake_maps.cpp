#include "games/snake/snake_maps.h"

namespace snake {
namespace {

struct Map {
    const char* name;
    const char* rows[kBoardSize];
};

// '#' is a wall. Every map is symmetric under a half turn so neither side has an
// advantage, and columns 1 and 9 stay clear enough for the two starts.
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
     {"...........", "...........", "...........", "...........", "...........", "..###.###..",
      "...........", "...........", "...........", "...........", "..........."}},
    {"Rooms",
     {".....#.....", ".....#.....", ".....#.....", "...........", "...........", "...##.##...",
      "...........", "...........", ".....#.....", ".....#.....", ".....#....."}},
};

}  // namespace

const char* mapName(int map) { return kMaps[map].name; }

void loadMap(int map, std::array<bool, kCells>& walls) {
    for (int y = 0; y < kBoardSize; ++y) {
        for (int x = 0; x < kBoardSize; ++x) walls[y * kBoardSize + x] = kMaps[map].rows[y][x] == '#';
    }
}

}  // namespace snake
