#pragma once

#include <algorithm>
#include <cstdint>
#include <vector>

namespace snake::ai {

enum class Bound : uint8_t { Exact, Lower, Upper };

constexpr uint8_t kNoDir = 4;

struct Entry {
    uint64_t key = 0;
    int32_t score = 0;
    uint16_t generation = 0;
    uint8_t depth = 0;
    Bound bound = Bound::Exact;
    uint8_t move = kNoDir;
    uint8_t reply = kNoDir;  // the enemy's best reply to `move`
    uint8_t iteration = 0;   // root depth that stored it
    uint8_t qUsed = 0;       // leaf extensions spent on the way to it
};

class Table {
public:
    // Empties the table (by generation) and sizes it; `entries` is a power of two.
    void prepare(uint32_t entries) {
        if (entries > entries_.size()) entries_.resize(entries);
        mask_ = entries - 1;
        if (++generation_ == 0) {
            generation_ = 1;
            std::fill(entries_.begin(), entries_.end(), Entry{});
        }
    }

    bool probe(uint64_t key, Entry& out) const {
        const Entry& e = entries_[static_cast<uint32_t>(key) & mask_];
        if (e.key != key || e.generation != generation_) return false;
        out = e;
        return true;
    }

    void store(uint64_t key, int depth, int score, Bound bound, uint8_t move, uint8_t reply, int iteration,
               int qUsed) {
        Entry& e = entries_[static_cast<uint32_t>(key) & mask_];
        const auto d = static_cast<uint8_t>(std::min(depth, 255));
        if (e.generation == generation_ && e.key == key && d < e.depth) return;
        e = {key,  score, generation_,
             d,    bound, move,
             reply, static_cast<uint8_t>(std::min(iteration, 255)), static_cast<uint8_t>(std::min(qUsed, 255))};
    }

private:
    std::vector<Entry> entries_;
    uint32_t mask_ = 0;
    uint16_t generation_ = 0;
};

}  // namespace snake::ai
