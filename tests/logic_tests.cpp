// Host tests for the game rules and the save file. No Android SDK needed:
//
//   c++ -std=c++17 -Iapp/src/main/cpp tests/logic_tests.cpp
//       app/src/main/cpp/games/*/*_game.cpp app/src/main/cpp/games/snake/snake_maps.cpp
//       app/src/main/cpp/games/emberdeep/ember_{world,reach,combat,boss}.cpp
//       app/src/main/cpp/games/emberdeep/{game,worldgen}/*.cpp
//       app/src/main/cpp/games/snake/ai/*.cpp app/src/main/cpp/storage/save_data.cpp
//       -o logic_tests && ./logic_tests

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <unordered_set>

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

// Runs the game until the moving floor is `aim` from the one below.
static void alignBlockStack(BlockStackGame& game, Rng& rng, float aim) {
    for (int i = 0; i < 200000; ++i) {
        const StackBlock m = game.movingBlock();
        const StackBlock& below = game.blocks().back();
        const bool x = game.movingAlongX();
        const float offset = (x ? m.x - below.x : m.z - below.z) - game.quake();
        const float full = x ? below.width : below.depth;
        if (std::fabs(offset - aim) < 3.0f && (x ? m.width : m.depth) >= full * 0.9f) return;
        game.update(0.001f, rng);
    }
}

// Releases the crane's floor when it would land `aim` from the one below, and
// waits for it to arrive.
static DropOutcome dropCraneFloor(BlockStackGame& game, Rng& rng, float aim) {
    for (int i = 0; i < 200000; ++i) {
        const float top = game.floors().empty() ? 0.0f : game.topX() + game.sway(game.height() - 1);
        if (std::fabs(game.landingX() - top - aim) < 3.0f) break;
        game.update(0.001f, rng);
    }
    game.drop(rng);
    DropOutcome out;
    for (int i = 0; i < 1000 && out.grade == Grade::None; ++i) out = game.update(1.0f / 120.0f, rng);
    return out;
}

static void testBlockStack() {
    Rng rng(1);
    BlockStackGame game;
    game.reset(StackMode::Tower, rng);
    // The block starts fully to one side of the tower, so an instant drop misses.
    CHECK(game.drop(rng).grade == Grade::Miss);
    CHECK(game.over());

    game.reset(StackMode::Tower, rng);
    alignBlockStack(game, rng, 0.0f);
    CHECK(game.drop(rng).grade == Grade::Perfect);
    CHECK(game.blocks().back().width == BlockStackGame::kSize);

    alignBlockStack(game, rng, -60.0f);
    const DropOutcome trimmed = game.drop(rng);
    CHECK(trimmed.grade == Grade::Good);
    CHECK(trimmed.hasOffcut);
    CHECK(game.blocks().back().depth < BlockStackGame::kSize);

    // Every tenth floor opens a zone, and the run waits for a blueprint.
    for (int i = 0; i < 40 && !game.choosing(); ++i) {
        alignBlockStack(game, rng, 0.0f);
        game.drop(rng);
    }
    CHECK(game.zone() == 1);
    CHECK(game.height() == BlockStackGame::kZoneFloors);
    CHECK(game.choosing());
    CHECK(game.drop(rng).grade == Grade::None);
    game.choosePerk(0, rng);
    CHECK(!game.choosing());

    // A safety net takes one miss.
    game.reset(StackMode::Tower, rng);
    while (game.perk(Blueprint::SafetyNet) == 0) {
        for (int i = 0; i < 40 && !game.choosing(); ++i) {
            alignBlockStack(game, rng, 0.0f);
            game.drop(rng);
        }
        CHECK(game.choosing() && game.zone() < 40);
        if (!game.choosing() || game.zone() >= 40) return;
        int pick = 0;
        for (int i = 0; i < 3; ++i) {
            if (game.offers()[i] == Blueprint::SafetyNet) pick = i;
        }
        game.choosePerk(pick, rng);
    }
    alignBlockStack(game, rng, 0.0f);
    game.drop(rng);
    while (std::fabs(game.movingAlongX() ? game.movingBlock().x - game.blocks().back().x
                                         : game.movingBlock().z - game.blocks().back().z) < 370.0f) {
        game.update(0.001f, rng);
    }
    const int standing = game.height();
    CHECK(game.drop(rng).saved);
    CHECK(!game.over());
    CHECK(game.height() == standing);

    // The crane: a centred floor is perfect, a wild one costs a life.
    game.reset(StackMode::Crane, rng);
    CHECK(dropCraneFloor(game, rng, 0.0f).grade == Grade::Perfect);
    const DropOutcome wild = dropCraneFloor(game, rng, 145.0f);
    CHECK(wild.grade == Grade::Miss);
    CHECK(game.lives() == BlockStackGame::kStartLives - 1);
    CHECK(game.height() == 1);

    // Leaning one way for long enough sheds floors.
    game.reset(StackMode::Crane, rng);
    dropCraneFloor(game, rng, 0.0f);
    bool collapsed = false;
    for (int i = 0; i < 9 && !collapsed; ++i) collapsed = dropCraneFloor(game, rng, 90.0f).collapsed > 0;
    CHECK(collapsed);
    CHECK(std::fabs(game.lean()) < 1.0f);
}

// A player who trusts the flight preview must be able to climb a long way.
static void testOrbitHopIsWinnable() {
    for (uint32_t seed = 1; seed <= 100; ++seed) {
        Rng rng(seed);
        OrbitHopGame game;
        game.reset(rng);
        float waited = 0.0f;
        for (int frame = 0; frame < 60 * 400 && !game.dead() && game.height() < 60; ++frame) {
            if (!game.flying() && !game.riding()) {
                waited += 1.0f / 60.0f;
                const auto shot = game.aim();
                if (shot.hit && shot.level > game.current() && (shot.perfect || waited > 1.0f)) {
                    OrbitEvents events;
                    game.launch(events);
                    waited = 0.0f;
                } else if (waited > 3.0f) {
                    game.reverse();
                    waited = 1.0f;
                }
            }
            for (int i = 0; i < 2; ++i) game.update(1.0f / 120.0f, rng);
        }
        if (game.height() < 60) {
            std::printf("orbit seed %u stopped at planet %d\n", seed, game.height());
            ++failures;
        }
    }
}

// Depth-first search over Echo Runner's inputs: is there a way through the next
// `frames` decisions of 1/30 s each without being touched?
struct EchoSearch {
    std::unordered_set<uint64_t> seen;

    bool run(const EchoRunnerGame& game, const Rng& rng, int frame, int frames, bool held, int* first) {
        if (frame >= frames) return true;
        const uint64_t key = static_cast<uint64_t>(frame) << 32 |
                             static_cast<uint64_t>(static_cast<int>(game.lift() + 300.0f) / 6) << 20 |
                             static_cast<uint64_t>(static_cast<int>(game.velocity() + 4000.0f) / 120) << 8 |
                             game.echo() << 2 | game.sliding() << 1 | held;
        if (!seen.insert(key).second) return false;
        for (int choice = 0; choice < 6; ++choice) {
            EchoRunnerGame next = game;
            Rng future = rng;
            const bool hold = choice / 2 == 2;
            next.setEcho((choice & 1) ^ game.echo());
            if (choice / 2 == 1) next.jump();
            next.setSlide(hold);
            bool hit = false;
            for (int i = 0; i < 4 && !hit; ++i) {
                const EchoEvents events = next.update(1.0f / 120.0f, future);
                hit = events.has(EchoEvent::Type::Crashed) || events.has(EchoEvent::Type::ShieldBroke);
            }
            if (!hit && run(next, future, frame + 1, frames, hold, nullptr)) {
                if (first) *first = choice;
                return true;
            }
        }
        return false;
    }
};

// Every pattern can be passed at any speed, colouring and starting world.
static void testEchoPatternsArePassable() {
    for (int id = 0; id < EchoRunnerGame::chunkCount(); ++id) {
        for (const float seconds : {0.0f, 50.0f, 110.0f}) {
            for (int variant = 0; variant < 4; ++variant) {
                EchoRunnerGame game;
                game.debugStart(seconds);
                game.setEcho(variant & 2);
                const float span = game.spawnChunk(id, variant & 1,
                                                   EchoRunnerGame::kRunnerX + game.speed() * 0.6f);
                EchoSearch search;
                if (!search.run(game, Rng(1), 0, static_cast<int>((span + 1.8f) * 30.0f), false, nullptr)) {
                    std::printf("echo pattern %d impassable at %.0f s, variant %d\n", id, seconds, variant);
                    ++failures;
                }
            }
        }
    }
}

// Patterns stay passable one after another, looking only a second ahead.
static void testEchoRunnerIsWinnable() {
    for (uint32_t seed = 1; seed <= 4; ++seed) {
        Rng rng(seed);
        EchoRunnerGame game;
        game.reset();
        bool held = false;
        for (int frame = 0; frame < 30 * 200; ++frame) {
            EchoSearch search;
            int choice = 0;
            if (!search.run(game, rng, 0, 34, held, &choice)) {
                std::printf("echo seed %u stuck at %d m\n", seed, game.metres());
                ++failures;
                break;
            }
            held = choice / 2 == 2;
            game.setEcho((choice & 1) ^ game.echo());
            if (choice / 2 == 1) game.jump();
            game.setSlide(held);
            for (int i = 0; i < 4; ++i) game.update(1.0f / 120.0f, rng);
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
        CHECK(game.world().waystones().size() <= 32);
        CHECK(game.world().mapmakers().size() <= 32);
        CHECK(game.world().trials().size() <= 32);
        CHECK(game.world().unproven() == 0);  // everything placed can be walked to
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
    // Only the seed is saved, so it has to grow the very same mountain again.
    int differing = 0;
    for (int y = 0; y < World::kHeight; ++y) {
        for (int x = 0; x < World::kWidth; ++x) differing += loaded.world().at(x, y) != game.world().at(x, y);
    }
    CHECK(differing == 0);
    EmberGame::clearSave(save);
    CHECK(!EmberGame::hasSave(save));
}

int main() {
    testSnakeRules();
    testSnakeMaps();
    testBotPlaysWalledMaps();
    testBlockStack();
    testOrbitHopIsWinnable();
    testEchoPatternsArePassable();
    testEchoRunnerIsWinnable();
    testJellyJarSpam();
    testJellyJarRules();
    testJellyJarFills();
    testSaveData();
    testEmberdeep();
    std::printf(failures ? "%d checks failed\n" : "all tests passed\n", failures);
    return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
