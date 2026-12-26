#pragma once

#include "games/snake/snake_game.h"

namespace snake {

// The opponent's brain. This is the only function the game calls, so the real AI
// can be ported in behind it without touching anything else.
//
//   board  full position before the turn (both snakes, food, walls, turn number)
//   self   index into board.snakes of the snake to move
//   level  difficulty chosen in the menu, 1..7
//
// It is called on the game thread once per turn. A search that takes more than a
// few milliseconds should run on its own thread.
Dir chooseMove(const Board& board, int self, int level);

}  // namespace snake
