#include "games/snake/snake_ai.h"

namespace snake {

// Placeholder: intentionally empty until the real AI is ported. It keeps going
// straight ahead.
Dir chooseMove(const Board& board, int self, int /*level*/) { return board.snakes[self].dir; }

}  // namespace snake
