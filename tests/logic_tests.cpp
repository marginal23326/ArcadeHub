// Host tests for the game rules and the save file. No Android SDK needed:
//
//   c++ -std=c++17 -Iapp/src/main/cpp tests/logic_tests.cpp
//       app/src/main/cpp/games/*/*_game.cpp app/src/main/cpp/games/snake/snake_maps.cpp
//       app/src/main/cpp/games/emberdeep/ember_{world,combat,boss}.cpp
//       app/src/main/cpp/games/snake/ai/*.cpp app/src/main/cpp/storage/save_data.cpp
//       -o logic_tests && ./logic_tests

#include <cstdio>
#include <cstdlib>

#include "games/block_stack/block_stack_game.h"
#include "games/echo_runner/echo_runner_game.h"
#include "games/emberdeep/ember_game.h"
#include "games/jelly_jar/jelly_jar_game.h"
#include "games/orbit_hop/orbit_hop_game.h"
#include "games/snake/ai/engine.h"
#include "games/snake/snake_game.h"
#include "games/snake/snake_maps.h"
#include "storage/save_data.h"

static int failures = 0;

#define CHECK(condition)                                               \
    do {                                                               \
        if (!(condition)) {                                            \
            std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #condition); \
            ++failures;                                                \
        }                                                              \
    } while (0)

static void place(Snake& s, Cell head, Dir dir, int length) {
    s = Snake{};
    s.dir = dir;
    s.length = length;
    const Dir back = static_cast<Dir>(static_cast<int>(dir) ^ 1);
    for (int i = 0; i < length; ++i, head = head.step(back)) s.body[i] = head;
}

// Two snakes about to meet head on in the cell (5, 5).
static Outcome headOn(int firstLength, int secondLength) {
    Board board;
    Rng rng(1);
    place(board.snakes[0], {4, 5}, Dir::Right, firstLength);
    place(board.snakes[1], {6, 5}, Dir::Left, secondLength);
    return snake::step(board, Dir::Right, Dir::Left, rng);
}

static void testSnakeRules() {
    CHECK(headOn(4, 3) == Outcome::FirstWins);
    CHECK(headOn(3, 4) == Outcome::SecondWins);
    CHECK(headOn(3, 3) == Outcome::Draw);

    Board board;
    Rng rng(1);
    place(board.snakes[0], {0, 5}, Dir::Left, 3);
    place(board.snakes[1], {8, 8}, Dir::Up, 3);
    CHECK(snake::step(board, Dir::Left, Dir::Up, rng) == Outcome::SecondWins);

    place(board.snakes[0], {2, 5}, Dir::Up, 3);
    place(board.snakes[1], {8, 5}, Dir::Up, 3);
    CHECK(snake::step(board, Dir::Down, Dir::Up, rng) == Outcome::SecondWins);  // into the neck

    place(board.snakes[0], {2, 2}, Dir::Up, 3);
    place(board.snakes[1], {8, 8}, Dir::Down, 3);
    board.food = {};
    board.food[Cell{2, 3}.index()] = true;
    board.foodCount = 1;
    snake::step(board, Dir::Up, Dir::Down, rng);
    CHECK(board.snakes[0].length == 4 && board.snakes[0].health == Snake::kMaxHealth);
    CHECK(board.snakes[1].length == 3 && board.snakes[1].health == Snake::kMaxHealth - 1);
    CHECK(board.foodCount >= snake::kMinFood);
}

static void testSnakeMaps() {
    constexpr int lo = 1, mid = 5, hi = 9;
    const Cell starts[8] = {{lo, lo}, {lo, hi}, {hi, lo}, {hi, hi}, {lo, mid}, {mid, lo}, {mid, hi}, {hi, mid}};
    for (int map = 0; map < snake::kMapCount; ++map) {
        Board board;
        Rng rng(map + 1);
        snake::reset(board, map, rng);
        CHECK(board.foodCount == snake::kInitialFood);
        for (int y = 0; y < kBoardSize; ++y) {
            for (int x = 0; x < kBoardSize; ++x) {
                CHECK(board.walls[y * kBoardSize + x] == board.walls[x * kBoardSize + (kBoardSize - 1 - y)]);
            }
        }
        for (const Cell start : starts) {
            CHECK(!board.walls[start.index()]);
            for (int d = 0; d < 4; ++d) CHECK(!board.walls[start.step(static_cast<Dir>(d)).index()]);
        }
        // Every open cell can be reached from every other.
        bool seen[kCells] = {};
        Cell queue[kCells];
        int read = 0, count = 0, open = 0;
        queue[count++] = starts[0];
        seen[queue[0].index()] = true;
        while (read < count) {
            const Cell at = queue[read++];
            for (int d = 0; d < 4; ++d) {
                const Cell next = at.step(static_cast<Dir>(d));
                if (!next.inside() || seen[next.index()] || board.walls[next.index()]) continue;
                seen[next.index()] = true;
                queue[count++] = next;
            }
        }
        for (bool wall : board.walls) open += wall ? 0 : 1;
        CHECK(count == open);
    }
}

// The bot on every map: legal play, and it must survive a good while.
static void testBotPlaysWalledMaps() {
    snake::ai::Engine engine;
    snake::ai::Limits limits;
    limits.maxDepth = 4;
    for (int map = 0; map < snake::kMapCount; ++map) {
        int longest = 0;
        for (uint32_t seed = 1; seed <= 4; ++seed) {
            Board board;
            Rng rng(seed);
            snake::reset(board, map, rng);
            Outcome outcome = Outcome::Running;
            while (outcome == Outcome::Running && board.turn < 150) {
                const Dir first = engine.decide(board, 0, limits).move;
                const Dir second = engine.decide(board, 1, limits).move;
                outcome = snake::step(board, first, second, rng);
            }
            longest = board.turn > longest ? board.turn : longest;
        }
        CHECK(longest >= 40);
    }
}

static void testBlockStack() {
    Rng rng(1);
    BlockStackGame game;
    game.reset(StackMode::Classic, rng);
    // The block starts fully to one side of the tower, so an instant drop misses.
    CHECK(game.drop(rng).result == DropResult::Missed);

    game.reset(StackMode::Classic, rng);
    while (game.movingBlock().x < 0.0f) game.update(0.001f);
    CHECK(game.drop(rng).result == DropResult::Perfect);
    CHECK(game.blocks().back().width == BlockStackGame::kSize);

    while (game.movingBlock().z < -60.0f) game.update(0.001f);
    CHECK(game.drop(rng).result == DropResult::Trimmed);
    CHECK(game.blocks().back().depth < BlockStackGame::kSize);
}

// A player who always launches at the best moment must never be stranded.
static void testOrbitHopIsWinnable() {
    for (uint32_t seed = 1; seed <= 200; ++seed) {
        Rng rng(seed);
        OrbitHopGame game;
        game.reset(rng);
        bool died = false;
        for (int frame = 0; frame < 60 * 600 && !died && game.current() < 80; ++frame) {
            if (!game.flying() && game.aimError() < 0.05f) game.launch();
            died = game.update(1.0f / 60.0f, rng).died;
        }
        if (died || game.current() < 80) {
            std::printf("orbit seed %u stopped at planet %d\n", seed, game.current());
            ++failures;
        }
    }
}

// A player who shifts and jumps in time must be able to run indefinitely.
static void testEchoRunnerIsWinnable() {
    for (uint32_t seed = 1; seed <= 100; ++seed) {
        Rng rng(seed);
        EchoRunnerGame game;
        game.reset();
        bool crashed = false;
        for (int frame = 0; frame < 120 * 180 && !crashed; ++frame) {
            const EchoObstacle* ahead = nullptr;
            for (int i = 0; i < EchoRunnerGame::kMaxObstacles; ++i) {
                const EchoObstacle& o = game.obstacles()[i];
                if (!o.active || o.kind == EchoObstacle::Kind::Shard) continue;
                if (o.x + o.width < EchoRunnerGame::kRunnerX) continue;
                if (!ahead || o.x < ahead->x) ahead = &o;
            }
            if (ahead) {
                const float distance = ahead->x - EchoRunnerGame::kRunnerX;
                if (ahead->kind == EchoObstacle::Kind::Wall) {
                    if (distance < 200.0f) game.setEcho(!ahead->echo);
                } else if (distance < game.speed() * 0.22f && !game.airborne()) {
                    game.jump();
                }
            }
            crashed = game.update(1.0f / 120.0f, rng).crashed;
        }
        if (crashed) {
            std::printf("echo seed %u crashed at score %d\n", seed, game.score());
            ++failures;
        }
    }
}

static void settle(JellyJarGame& game, int frames) {
    for (int i = 0; i < frames; ++i) game.update(1.0f / 60.0f);
}

static void testJellyJarRules() {
    // A deal that starts with two of the smallest jellies.
    Rng rng(1);
    JellyJarGame game;
    do { game.reset(rng); } while (game.next() != 0);

    float x = 200.0f;
    int partner = 0;
    const float radius = JellyJarGame::tierRadius(0);
    CHECK(game.landingY(x, radius, &partner) == JellyJarGame::kHeight - radius && partner == -1);
    CHECK(game.drop(x, rng));
    CHECK(!game.drop(x, rng));  // still reloading
    settle(game, 90);
    CHECK(game.count() == 1 && game.score() == 0);
    game.landingY(x, radius, &partner);
    CHECK(partner == 0);

    CHECK(game.drop(x, rng));
    settle(game, 120);
    CHECK(game.count() == 1 && game.biggest() == 1);
    CHECK(game.score() == JellyJarGame::tierPoints(1));
    CHECK(!game.shake(rng));  // one merge does not fill the meter
    CHECK(!game.over());
}

// Tapping without waiting must not pay, and only one drop is allowed per second.
static void testJellyJarSpam() {
    Rng rng(3);
    JellyJarGame game;
    game.reset(rng);
    CHECK(game.drop(300.0f, rng));
    settle(game, 55);  // < 1.0s
    CHECK(!game.ready() && !game.drop(300.0f, rng));
    settle(game, 10);  // > 1.0s total
    CHECK(game.ready() && game.drop(300.0f, rng));

    game.reset(rng);
    CHECK(game.drop(100.0f, rng));
    for (int press = 1; press < JellyJarGame::kRushLimit; ++press) CHECK(!game.rush());
    CHECK(game.rush() && game.jammed() && !game.ready());
    settle(game, 60);
    CHECK(game.rush());  // tapping again restarts the wait
    settle(game, 80);
    CHECK(game.jammed());
    settle(game, 20);
    CHECK(!game.jammed() && game.ready());
}

// Careless play must end a run, and the jar must hold its jellies until then.
static void testJellyJarFills() {
    for (uint32_t seed = 1; seed <= 25; ++seed) {
        Rng rng(seed);
        JellyJarGame game;
        game.reset(rng);
        bool contained = true;
        int frame = 0;
        for (; frame < 60 * 900 && !game.over(); ++frame) {
            if (game.ready()) game.drop(rng.range(0.0f, JellyJarGame::kWidth), rng);
            game.shake(rng);
            // Uneven frame times, as on a real device.
            game.update(frame % 7 == 0 ? 0.05f : 1.0f / 60.0f);
            for (int i = 0; i < JellyJarGame::kCapacity; ++i) {
                const Jelly& j = game.jellies()[i];
                if (!j.alive) continue;
                contained = contained && j.position.x >= 0.0f && j.position.x <= JellyJarGame::kWidth &&
                            j.position.y <= JellyJarGame::kHeight && j.position.y > -400.0f;
            }
        }
        CHECK(contained);
        CHECK(game.over());
        CHECK(game.biggest() >= 5 && game.score() > 0);
    }
}

static void testSaveData() {
    const char* path = "logic_tests.sav";
    const char* legacy = "logic_tests.xml";
    std::remove(path);
    FILE* file = std::fopen(legacy, "w");
    std::fputs("<map>\n    <int name=\"ECHO_HIGHSCORE\" value=\"380\" />\n</map>\n", file);
    std::fclose(file);
    {
        SaveData save;
        save.open(path, legacy);
        CHECK(save.get("ECHO_HIGHSCORE") == 380);
        CHECK(save.get("MISSING", 7) == 7);
        save.set("SOUND", 0);
        save.flush();
    }
    SaveData save;
    save.open(path, "");
    CHECK(save.get("ECHO_HIGHSCORE") == 380);
    CHECK(save.get("SOUND", 1) == 0);
    std::remove(path);
    std::remove(legacy);
}

// Every cave has to hold what a run needs, and survive being saved and resumed.
static void testEmberdeep() {
    static EmberGame game;
    for (uint32_t seed = 1; seed <= 200; ++seed) {
        game.newRun(seed);
        int found[7] = {};
        for (const Chest& c : game.world().chests()) ++found[static_cast<int>(c.loot)];
        CHECK(found[static_cast<int>(Loot::Slam)] == 1);
        CHECK(found[static_cast<int>(Loot::Dash)] == 1);
        CHECK(found[static_cast<int>(Loot::Ward)] == 1);
        CHECK(found[static_cast<int>(Loot::Hush)] == 1);
        CHECK(found[static_cast<int>(Loot::Lance)] == 1);
        CHECK(game.world().chests().size() <= 64);
        CHECK(game.world().cracks().size() <= 64);
        CHECK(game.world().lanterns().size() <= 32);
    }

    // Stand about for a while, then check a save brings the same run back.
    game.newRun(11);
    for (int i = 0; i < 600; ++i) game.update(1.0f / 60.0f, i / 90 % 2 ? 1 : -1, false);
    SaveData save;
    CHECK(!EmberGame::hasSave(save));
    game.store(save);
    CHECK(EmberGame::hasSave(save));
    static EmberGame loaded;
    CHECK(loaded.load(save));
    CHECK(loaded.glim() == game.glim());
    CHECK(loaded.maxHp() == game.maxHp());
    CHECK(loaded.world().chests().size() == game.world().chests().size());
    EmberGame::clearSave(save);
    CHECK(!EmberGame::hasSave(save));
}

int main() {
    testSnakeRules();
    testSnakeMaps();
    testBotPlaysWalledMaps();
    testBlockStack();
    testOrbitHopIsWinnable();
    testEchoRunnerIsWinnable();
    testJellyJarSpam();
    testJellyJarRules();
    testJellyJarFills();
    testSaveData();
    testEmberdeep();
    std::printf(failures ? "%d checks failed\n" : "all tests passed\n", failures);
    return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
