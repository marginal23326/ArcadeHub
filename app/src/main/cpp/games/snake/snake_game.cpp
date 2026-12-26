#include "games/snake/snake_game.h"

#include "games/snake/snake_maps.h"

namespace snake {
namespace {

bool occupied(const Board& board, Cell cell) {
    for (const Snake& s : board.snakes) {
        for (int i = 0; i < s.length; ++i) {
            if (s.body[i] == cell) return true;
        }
    }
    return false;
}

bool addFood(Board& board, Rng& rng) {
    Cell free[kCells];
    int count = 0;
    for (int y = 0; y < kBoardSize; ++y) {
        for (int x = 0; x < kBoardSize; ++x) {
            const Cell c{static_cast<int8_t>(x), static_cast<int8_t>(y)};
            if (!board.walls[c.index()] && !board.food[c.index()] && !occupied(board, c)) {
                free[count++] = c;
            }
        }
    }
    if (count == 0) return false;
    board.food[free[rng.below(count)].index()] = true;
    ++board.foodCount;
    return true;
}

void spawnSnake(Snake& s, Cell head, Dir dir) {
    s = Snake{};
    s.dir = dir;
    s.length = Snake::kStartLength;
    const Dir back = static_cast<Dir>((static_cast<int>(dir) + 2) & 3);
    Cell cell = head;
    for (int i = 0; i < s.length; ++i, cell = cell.step(back)) s.body[i] = cell;
    s.previousTail = cell;
}

void move(const Board& board, Snake& s, Dir requested) {
    if (!isReverse(s.dir, requested)) s.dir = requested;
    const Cell next = s.head().step(s.dir);
    s.grew = next.inside() && board.food[next.index()];
    s.previousTail = s.body[s.length - 1];
    if (s.grew && s.length < kCells) ++s.length;
    for (int i = s.length - 1; i > 0; --i) s.body[i] = s.body[i - 1];
    s.body[0] = next;
    s.health = s.grew ? Snake::kMaxHealth : s.health - 1;
}

bool bodyContains(const Snake& s, Cell cell) {
    for (int i = 1; i < s.length; ++i) {
        if (s.body[i] == cell) return true;
    }
    return false;
}

}  // namespace

void reset(Board& board, int map, Rng& rng) {
    board = Board{};
    loadMap(map, board.walls);
    spawnSnake(board.snakes[0], {1, 7}, Dir::Up);
    spawnSnake(board.snakes[1], {9, 3}, Dir::Down);
    while (board.foodCount < kMinFood && addFood(board, rng)) {}
}

Outcome step(Board& board, Dir first, Dir second, Rng& rng) {
    ++board.turn;
    move(board, board.snakes[0], first);
    move(board, board.snakes[1], second);

    // Every death is judged on the same position, so neither snake has priority.
    bool dead[2] = {false, false};
    for (int i = 0; i < 2; ++i) {
        const Snake& me = board.snakes[i];
        const Snake& other = board.snakes[1 - i];
        const Cell head = me.head();
        dead[i] = !head.inside() || board.walls[head.index()] || me.health <= 0 ||
                  bodyContains(me, head) || bodyContains(other, head) ||
                  (head == other.head() && me.length <= other.length);
    }

    for (const Snake& s : board.snakes) {
        if (s.grew && board.food[s.head().index()]) {
            board.food[s.head().index()] = false;
            --board.foodCount;
        }
    }
    board.snakes[0].alive = !dead[0];
    board.snakes[1].alive = !dead[1];

    if (dead[0] && dead[1]) return Outcome::Draw;
    if (dead[0]) return Outcome::SecondWins;
    if (dead[1]) return Outcome::FirstWins;

    if (board.foodCount < kMinFood) {
        while (board.foodCount < kMinFood && addFood(board, rng)) {}
    } else if (rng.chance(kExtraFoodChance)) {
        addFood(board, rng);
    }
    return Outcome::Running;
}

}  // namespace snake
