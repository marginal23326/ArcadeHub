#include "games/snake/snake_game.h"

#include <algorithm>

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

void addFood(Board& board, Rng& rng) {
    int open[kCells];
    int count = 0;
    for (int i = 0; i < kCells; ++i) {
        const Cell c{static_cast<int8_t>(i % kBoardSize), static_cast<int8_t>(i / kBoardSize)};
        if (!board.walls[i] && !board.food[i] && !occupied(board, c)) open[count++] = i;
    }
    if (count == 0) return;
    board.food[open[rng.below(count)]] = true;
    ++board.foodCount;
}

void spawnFood(Board& board, Rng& rng) {
    if (board.foodCount < kMinFood) {
        for (int i = board.foodCount; i < kMinFood; ++i) addFood(board, rng);
    } else if (100 - rng.below(100) < kFoodSpawnChance) {
        addFood(board, rng);
    }
}

template <typename T>
void shuffle(T* items, int count, Rng& rng) {
    for (int i = count - 1; i > 0; --i) std::swap(items[i], items[rng.below(i + 1)]);
}

// Both snakes start on corners, or both on edge midpoints.
void placeSnakes(Board& board, Rng& rng) {
    constexpr int8_t lo = 1, mid = (kBoardSize - 1) / 2, hi = kBoardSize - 2;
    Cell corners[4] = {{lo, lo}, {lo, hi}, {hi, lo}, {hi, hi}};
    Cell edges[4] = {{lo, mid}, {mid, lo}, {mid, hi}, {hi, mid}};
    shuffle(corners, 4, rng);
    shuffle(edges, 4, rng);
    const Cell* starts = rng.below(2) == 0 ? corners : edges;

    for (int i = 0; i < 2; ++i) {
        Snake& s = board.snakes[i];
        s = Snake{};
        s.length = Snake::kStartLength;
        for (int k = 0; k < s.length; ++k) s.body[k] = starts[i];
        s.previousTail = starts[i];
        // Head for the middle until told otherwise.
        const Cell c = starts[i];
        s.dir = c.y != mid ? (c.y < mid ? Dir::Up : Dir::Down) : (c.x < mid ? Dir::Right : Dir::Left);
    }
}

void move(const Board& board, Snake& s, Dir dir) {
    s.dir = dir;
    const Cell next = s.head().step(dir);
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
    placeSnakes(board, rng);
    for (int i = 0; i < kInitialFood; ++i) addFood(board, rng);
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
        dead[i] = !head.inside() || board.walls[head.index()] || me.health <= 0 || bodyContains(me, head) ||
                  bodyContains(other, head) || (head == other.head() && me.length <= other.length);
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

    spawnFood(board, rng);
    return Outcome::Running;
}

}  // namespace snake
