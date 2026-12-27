#pragma once

#include <algorithm>
#include <cstdint>
#include <vector>

namespace snake::ai {

enum class Bound : uint8_t { Exact, Lower, Upper };

constexpr uint8_t kNoDir = 4;

struct Entry {
    int32_t score = 0;
    uint8_t depth = 0;
    Bound bound = Bound::Exact;
    uint8_t move = kNoDir;
    uint8_t reply = kNoDir;  // the enemy's best reply to `move`
    uint8_t iteration = 0;   // root depth that stored it
    uint8_t qUsed = 0;       // leaf extensions spent on the way to it
};

// Direct mapped, 16 bytes a slot so one never spans two cache lines. A slot's index
// already holds the low key bits, which leaves their room for the generation.
class Table {
public:
    static constexpr uint32_t kMinEntries = 1u << 14;

    // Empties the table (by generation) and sizes it; `entries` is a power of two,
    // raised to kMinEntries if smaller.
    void prepare(uint32_t entries) {
        entries = std::max(entries, kMinEntries);
        if (entries > slots_.size()) slots_.resize(entries);
        mask_ = entries - 1;
        if (++generation_ == kMinEntries) {
            generation_ = 1;
            std::fill(slots_.begin(), slots_.end(), Slot{});
        }
    }

    bool probe(uint64_t key, Entry& out) const {
        const Slot& s = slots_[static_cast<uint32_t>(key) & mask_];
        if (s.tag != tagOf(key)) return false;
        out = {s.score,
               s.depth,
               static_cast<Bound>(s.packed & 3),
               static_cast<uint8_t>((s.packed >> 2) & 7),
               static_cast<uint8_t>(s.packed >> 5),
               s.iteration,
               s.qUsed};
        return true;
    }

    void store(uint64_t key, int depth, int score, Bound bound, uint8_t move, uint8_t reply, int iteration,
               int qUsed) {
        Slot& s = slots_[static_cast<uint32_t>(key) & mask_];
        const uint64_t tag = tagOf(key);
        const auto d = static_cast<uint8_t>(std::min(depth, 255));
        if (s.tag == tag && d < s.depth) return;
        s = {tag,
             score,
             d,
             static_cast<uint8_t>(std::min(iteration, 255)),
             static_cast<uint8_t>(std::min(qUsed, 255)),
             static_cast<uint8_t>(static_cast<unsigned>(bound) | move << 2 | reply << 5)};
    }

private:
    struct alignas(16) Slot {
        uint64_t tag = 0;  // key without its low bits, plus the generation; 0 = never used
        int32_t score = 0;
        uint8_t depth = 0, iteration = 0, qUsed = 0;
        uint8_t packed = 0;  // bound, move, reply
    };
    static_assert(sizeof(Slot) == 16);

    uint64_t tagOf(uint64_t key) const { return (key & ~uint64_t{kMinEntries - 1}) | generation_; }

    std::vector<Slot> slots_;
    uint32_t mask_ = 0;
    uint32_t generation_ = 0;
};

}  // namespace snake::ai
