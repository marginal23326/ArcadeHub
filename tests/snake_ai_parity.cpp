// Checks the C++ bot against reference output of the Rust engine (strongsnake).
// Vectors come from tools/snake_vectors; see its main.rs for the line format.
//
//   c++ -std=c++17 -O2 -Iapp/src/main/cpp tests/snake_ai_parity.cpp
//       app/src/main/cpp/games/snake/ai/*.cpp -o parity && ./parity tests/snake_ai_vectors.txt

#include <chrono>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>

#include "games/snake/ai/engine.h"

int main(int argc, char** argv) {
    snake::ai::Engine engine;
    const snake::ai::Evaluator evaluator{snake::ai::Weights{}};
    long cases = 0, failed = 0;
    unsigned long long nodes = 0;
    double seconds = 0.0;

    for (int file = 1; file < argc; ++file) {
        std::ifstream in(argv[file]);
        if (!in) {
            std::printf("cannot open %s\n", argv[file]);
            return 1;
        }
        std::string line;
        while (std::getline(in, line)) {
            std::istringstream s(line);
            Board board;
            int health[2];
            s >> health[0] >> health[1];
            for (int i = 0; i < 2; ++i) {
                Snake& snake = board.snakes[i];
                s >> snake.length;
                snake.health = health[i];
                for (int k = 0; k < snake.length; ++k) {
                    int x, y;
                    s >> x >> y;
                    snake.body[k] = {static_cast<int8_t>(x), static_cast<int8_t>(y)};
                }
            }
            int food;
            s >> food;
            for (int k = 0; k < food; ++k) {
                int x, y;
                s >> x >> y;
                board.food[y * kBoardSize + x] = true;
            }
            int depth, move, score, reached, value;
            unsigned long long expectedNodes;
            snake::ai::Territory t;
            int children;
            s >> depth >> move >> score >> expectedNodes >> reached >> value;
            s >> t.mine >> t.theirs >> t.myFoodTurn >> t.theirFoodTurn >> t.myFood >> t.theirFood >> children;
            if (!s) {
                std::printf("bad line %ld\n", cases + 1);
                return 1;
            }

            ++cases;
            snake::ai::Position pos;
            snake::ai::Agent me, enemy;
            snake::ai::load(board, 0, pos, me, enemy);
            const int gotValue = evaluator.evaluate(pos, me, enemy);
            const snake::ai::Territory got = snake::ai::Evaluator::territory(pos, me, enemy);

            snake::ai::Limits limits;
            limits.maxDepth = depth;
            const auto start = std::chrono::steady_clock::now();
            const snake::ai::Decision d = engine.decide(board, 0, limits);
            seconds += std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
            nodes += d.nodes;

            bool ok = gotValue == value && got.mine == t.mine && got.theirs == t.theirs &&
                      got.myFoodTurn == t.myFoodTurn && got.theirFoodTurn == t.theirFoodTurn &&
                      got.myFood == t.myFood && got.theirFood == t.theirFood &&
                      static_cast<int>(d.move) == move && d.score == score && d.nodes == expectedNodes &&
                      d.depth == reached && d.childCount == children;
            for (int i = 0; ok && i < children; ++i) {
                int dir, childScore, ate;
                s >> dir >> childScore >> ate;
                ok = static_cast<int>(d.children[i].dir) == dir && d.children[i].score == childScore &&
                     d.children[i].ate == (ate != 0);
            }
            if (!ok && ++failed <= 8) {
                std::printf("mismatch %s case %ld depth %d: move %d/%d score %d/%d nodes %llu/%llu eval %d/%d\n",
                            argv[file], cases, depth, static_cast<int>(d.move), move, d.score, score,
                            static_cast<unsigned long long>(d.nodes), expectedNodes, gotValue, value);
            }
        }
    }
    std::printf("%ld positions, %ld mismatches; %llu nodes in %.1f s (%.0f knps)\n", cases, failed, nodes,
                seconds, seconds > 0 ? nodes / seconds / 1000.0 : 0.0);
    return failed == 0 && cases > 0 ? 0 : 1;
}
