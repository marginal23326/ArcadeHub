#pragma once

#include <atomic>
#include <condition_variable>
#include <mutex>
#include <thread>

#include "games/snake/ai/engine.h"

struct BotMove {
    Dir move = Dir::Up;
    int depth = 0;  // last depth searched in full
    int millis = 0;
    bool timedOut = false;
};

// Runs the bot on its own thread, so thinking uses the turn's animation time and
// never stalls a frame.
class AiPlayer {
public:
    AiPlayer();
    ~AiPlayer();
    AiPlayer(const AiPlayer&) = delete;
    AiPlayer& operator=(const AiPlayer&) = delete;

    // Starts thinking about `board` for each side flagged, dropping any earlier
    // request. `limits.moveTimeMs` applies per side.
    void request(const Board& board, bool first, bool second, const snake::ai::Limits& limits);
    // True once the latest request is answered; fills the moves it asked for.
    bool poll(BotMove (&moves)[2]);
    void cancel();

private:
    struct Job {
        Board board;
        bool sides[2] = {false, false};
        snake::ai::Limits limits;
    };

    void run();

    std::mutex mutex_;
    std::condition_variable wake_;
    // Guarded by mutex_.
    Job job_;
    unsigned requested_ = 0, answered_ = 0;
    BotMove moves_[2];
    bool quit_ = false;

    std::atomic<bool> stop_{false};
    std::thread thread_;
};
