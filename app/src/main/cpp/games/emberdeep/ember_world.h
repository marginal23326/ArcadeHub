#pragma once

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <vector>

#include "core/rng.h"

// The mountain of one Emberdeep run, grown from a seed.
//
// Seven lands sprawl in every direction from the middle one: fens to one side,
// crystal veins to the other, open heights above, drowned halls and the forge
// below, and the Cold Heart sealed underneath the place where the hero wakes.
// Where they sit, how their rooms are shaped, how they join and what hides in
// them changes every run. Difficulty follows distance, but the order does not:
// there is more than one way to most places, and any three of the four
// guardians open the Heart.

enum class Tile : uint8_t {
    Air,
    Rock,
    Platform,  // one way: solid only from above
    Cracked,   // broken by a slam
    Veil,      // only a dash passes
    Spikes,
    Door,      // a room shutting behind you
    Seal,      // opens with three embers
    Water,     // swim in it
    Updraft,   // warm air that carries the hero up
    Bounce,    // a puffball; solid, and throws the hero high
    Fake,      // looks like rock, is not
    Gate,      // shut until its lever is pulled
};

enum Region : uint8_t { kMoss, kFens, kSky, kCistern, kCrystal, kForge, kHeart, kRegionCount };

enum class Foe : uint8_t { Crawler, Hopper, Flyer, Spitter, Charger, Wisp, Puffcap, Leaper, Diver, Sentry, Count };

// What a chest holds. Ward, Hush and Lance are powers for the number keys.
enum class Loot : uint8_t { Perk, Slam, Dash, Vigor, Ward, Hush, Lance, Relic, Wick };

// Keepsakes: each run hides a few of these, never all.
enum class Relic : uint8_t { Thorns, Greed, Ember, Quick, Clover, Shell, Flame, Spring, Quake, Count };

struct Spawn {
    Foe foe;
    int16_t x, y;  // tile the creature starts in
    bool elite;
};

struct Chest {
    int16_t x, y;
    Loot loot;
    uint8_t extra;  // which relic
};

struct Lantern {
    int16_t x, y;
};

// Something in the scenery that bites. Purely local: none of them bars a way.
enum class VentKind : uint8_t {
    Spore,   // a pod on the floor that bursts when walked up to
    Shard,   // a loose crystal overhead that drops
    Geyser,  // a fissure that spouts fire on a steady beat
};

struct Vent {
    int16_t x, y;  // the air tile it sits in: on the floor, or under the ceiling
    VentKind kind;
};

// A cracked wall or floor, broken as a whole.
struct Crack {
    std::vector<int> tiles;
    Tile after;  // a broken floor leaves a platform to climb back up
};

struct Lever {
    int16_t x, y;
    std::vector<int> gate;  // tiles that open
};

// A column of wind: two tiles wide from `x`, rising from a fan that sits in the
// air row `floor` up to the row `top`.
struct Draft {
    int16_t x, top, floor;
};

// The room hidden behind false rock, bounds inclusive.
struct Pocket {
    int16_t x0, y0, x1, y1;
};

// Spots in the world with something standing on them.
struct Site {
    int16_t x, y;
    uint8_t region;
};

// Ring the brazier and the room shuts; outlast what comes.
struct Trial {
    int16_t x, y;
    uint8_t region, reward;  // a Relic
    int room;
    std::vector<int> doors;
};

struct Room {
    uint8_t region = 0;
    int x0 = 0, y0 = 0, x1 = 0, y1 = 0;  // tile bounds, exclusive
    std::vector<int> cells;
};

struct BossRoom {
    int x = 0, y = 0;  // top left tile of the arena, walls included
    std::vector<int> door;  // tile indices shut during the fight
    int sealedX = 0;        // the fight starts once the player passes this column
    int side = 0;           // -1 door on the left, 1 on the right, 0 from above
};

class World {
public:
    static constexpr int kChunkW = 16;
    static constexpr int kChunkH = 10;
    static constexpr int kCols = 16;
    static constexpr int kRows = 14;
    static constexpr int kWidth = kCols * kChunkW;
    static constexpr int kHeight = kRows * kChunkH;
    static constexpr int kChunks = kCols * kRows;
    static constexpr int kArenaW = 2 * kChunkW;
    static constexpr int kArenaH = 2 * kChunkH;
    // Bosses 0, 1, 2 and 4 are guardians of a land each; 3 waits in the Heart.
    static constexpr int kBosses = 5;
    static constexpr int kFinalBoss = 3;
    static constexpr int kGuardians = 4;
    static constexpr int kEmbersNeeded = 3;
    static int bossRegion(int i) {
        constexpr int kHome[kBosses] = {kMoss, kCrystal, kForge, kHeart, kSky};
        return kHome[i];
    }

    // The same seed always grows the same world. Another thread may set `stop`
    // to give up early, which leaves a world good for nothing but discarding.
    void generate(uint32_t seed, const std::atomic<bool>* stop = nullptr);

    Tile at(int x, int y) const {
        if (x < 0 || y < 0 || x >= kWidth || y >= kHeight) return Tile::Rock;
        return tiles_[y * kWidth + x];
    }
    void set(int x, int y, Tile tile) {
        if (x < 0 || y < 0 || x >= kWidth || y >= kHeight) return;
        tiles_[y * kWidth + x] = tile;
        shade(x - 2, y - 2, x + 2, y + 2);
    }
    void setIndex(int index, Tile tile) { set(index % kWidth, index / kWidth, tile); }

    // Which land a tile belongs to.
    int region(int x, int y) const {
        x = std::max(0, std::min(x, kWidth - 1));
        y = std::max(0, std::min(y, kHeight - 1));
        return region_[y * kWidth + x];
    }
    // How far into the rock a tile lies: 0 open or at its face, up to 2.
    int depth(int x, int y) const {
        if (x < 0 || y < 0 || x >= kWidth || y >= kHeight) return 2;
        return depth_[y * kWidth + x];
    }
    static int chunkAt(float x, float y);
    int roomOf(int chunk) const { return roomOf_[chunk]; }  // -1 for solid rock
    const std::vector<Room>& rooms() const { return rooms_; }

    const std::vector<Spawn>& spawns(int chunk) const { return spawns_[chunk]; }
    const std::vector<Chest>& chests() const { return chests_; }
    const std::vector<Lantern>& lanterns() const { return lanterns_; }
    const std::vector<Vent>& vents() const { return vents_; }
    const std::vector<Draft>& drafts() const { return drafts_; }
    const BossRoom& boss(int i) const { return bosses_[i]; }
    const std::vector<Crack>& cracks() const { return cracks_; }
    const std::vector<Lever>& levers() const { return levers_; }
    const std::vector<std::vector<int>>& secrets() const { return secrets_; }
    const std::vector<Pocket>& pockets() const { return pockets_; }  // one per secret
    const std::vector<Site>& waystones() const { return waystones_; }
    const std::vector<Site>& mapmakers() const { return mapmakers_; }
    const std::vector<Site>& landmarks() const { return landmarks_; }
    const std::vector<Trial>& trials() const { return trials_; }
    const std::vector<int>& seal() const { return seal_; }
    int wickCount() const { return wicks_; }

    float startX() const { return startX_; }
    float startY() const { return startY_; }
    int repairs() const { return repairs_; }  // platforms the prover had to add
    int attempts() const { return attempts_; }
    int unproven() const { return unproven_; }

private:
    friend class WorldBuilder;
    void shade(int x0, int y0, int x1, int y1);

    std::vector<Tile> tiles_;
    std::vector<uint8_t> region_, depth_;
    std::vector<Spawn> spawns_[kChunks];
    std::vector<Room> rooms_;
    int16_t roomOf_[kChunks] = {};
    std::vector<Chest> chests_;
    std::vector<Lantern> lanterns_;
    std::vector<Vent> vents_;
    std::vector<Draft> drafts_;
    std::vector<Crack> cracks_;
    std::vector<Lever> levers_;
    std::vector<std::vector<int>> secrets_;
    std::vector<Pocket> pockets_;
    std::vector<Site> waystones_, mapmakers_, landmarks_;
    std::vector<Trial> trials_;
    std::vector<int> seal_;
    BossRoom bosses_[kBosses];
    int wicks_ = 0, repairs_ = 0, attempts_ = 0, unproven_ = 0;
    float startX_ = 0.0f, startY_ = 0.0f;
};
