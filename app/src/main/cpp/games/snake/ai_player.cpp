#include "games/snake/ai_player.h"

#include <chrono>
#include <memory>

namespace {
constexpr uint32_t kMaxTableEntries = 1u << 18;  // 4 MB, for a 1 GB television
}

AiPlayer::AiPlayer() : thread_(&AiPlayer::run, this) {}

AiPlayer::~AiPlayer() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        quit_ = true;
        stop_ = true;
    }
    wake_.notify_one();
    thread_.join();
}

void AiPlayer::request(const Board& board, bool first, bool second, const snake::ai::Limits& limits) {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        job_ = {board, {first, second}, limits};
        ++requested_;
        stop_ = true;  // ends a search still running for an older request
    }
    wake_.notify_one();
}

bool AiPlayer::poll(BotMove (&moves)[2]) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (answered_ != requested_) return false;
    for (int side = 0; side < 2; ++side) {
        if (job_.sides[side]) moves[side] = moves_[side];
    }
    return true;
}

void AiPlayer::cancel() {
    std::lock_guard<std::mutex> lock(mutex_);
    answered_ = ++requested_;
    job_.sides[0] = job_.sides[1] = false;
    stop_ = true;
}

void AiPlayer::run() {
    // Heap: the engine holds the history tables, too big to sit on a thread stack.
    const auto engine = std::make_unique<snake::ai::Engine>();
    unsigned taken = 0;
    std::unique_lock<std::mutex> lock(mutex_);
    for (;;) {
        wake_.wait(lock, [&] { return quit_ || (requested_ != taken && answered_ != requested_); });
        if (quit_) return;
        taken = requested_;
        const Job job = job_;
        stop_ = false;
        lock.unlock();

        BotMove moves[2];
        snake::ai::Limits limits = job.limits;
        limits.cancel = &stop_;
        limits.maxTableEntries = kMaxTableEntries;
        for (int side = 0; side < 2; ++side) {
            if (!job.sides[side]) continue;
            const auto start = std::chrono::steady_clock::now();
            const snake::ai::Decision d = engine->decide(job.board, side, limits);
            const auto spent = std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::steady_clock::now() - start);
            moves[side] = {d.move, d.depth, static_cast<int>(spent.count()), d.timedOut};
        }

        lock.lock();
        if (taken == requested_) {
            moves_[0] = moves[0];
            moves_[1] = moves[1];
            answered_ = taken;
        }
    }
}
