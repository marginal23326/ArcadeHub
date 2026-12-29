#pragma once

#include <algorithm>
#include <cstdint>
#include <vector>

#include "core/rng.h"

// The cave of one Emberdeep run, generated from a seed.
//
// It is a grid of chunks. Three regions of 8 x 4 chunks are stacked on top of
// each other, with the Heart below them. Every chunk can be walked through with
// the starting moves: connected chunks share a doorway at floor height, or a
// shaft with a ladder of one-way platforms. Only the gates described below need
// an ability, so a generated map can never be impossible:
//   region 0 -> 1: a cracked floor      (Stone Slam, found in region 0)
//   region 1 -> 2: a spectral veil      (Dash, found in region 1)
//   region 2 -> Heart: a seal           (the three boss embers)

enum class Tile : uint8_t {
    Air,
    Rock,
    Platform,  // one way: solid only from above
    Cracked,   // broken by a slam
    Veil,      // only a dash passes
    Spikes,
    Door,      // a boss room shutting behind you
    Seal,      // opens with three embers
};

enum class Foe : uint8_t { Crawler, Hopper, Flyer, Spitter, Charger, Wisp, Count };

// What a chest holds. The last three are powers for the number keys.
enum class Loot : uint8_t { Perk, Slam, Dash, Vigor, Ward, Hush, Lance };

struct Spawn {
    Foe foe;
    int16_t x, y;  // tile the creature starts in
    bool elite;
};

struct Chest {
    int16_t x, y;
    Loot loot;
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
    static constexpr int kCols = 8;
    static constexpr int kRegionRows = 4;
    static constexpr int kRegions = 3;
    static constexpr int kRows = kRegions * kRegionRows + 2;  // plus the Heart
    static constexpr int kWidth = kCols * kChunkW;
    static constexpr int kHeight = kRows * kChunkH;
    static constexpr int kChunks = kCols * kRows;
    static constexpr int kArenaW = 2 * kChunkW;
    static constexpr int kArenaH = 2 * kChunkH;
    static constexpr int kBosses = kRegions + 1;

    // Chunk link bits.
    static constexpr uint8_t kLeft = 1, kRight = 2, kUp = 4, kDown = 8;

    void generate(uint32_t seed);

    Tile at(int x, int y) const {
        if (x < 0 || y < 0 || x >= kWidth || y >= kHeight) return Tile::Rock;
        return tiles_[y * kWidth + x];
    }
    void set(int x, int y, Tile tile) {
        if (x >= 0 && y >= 0 && x < kWidth && y < kHeight) tiles_[y * kWidth + x] = tile;
    }
    void setIndex(int index, Tile tile) { tiles_[index] = tile; }

    static int regionOfRow(int chunkRow) { return std::min(chunkRow / kRegionRows, kRegions); }
    static int regionOfTile(int y) { return regionOfRow(y / kChunkH); }
    static int chunkAt(float x, float y);

    const std::vector<Spawn>& spawns(int chunk) const { return spawns_[chunk]; }
    const std::vector<Chest>& chests() const { return chests_; }
    const std::vector<Lantern>& lanterns() const { return lanterns_; }
    const std::vector<Vent>& vents() const { return vents_; }
    const BossRoom& boss(int i) const { return bosses_[i]; }
    const std::vector<Crack>& cracks() const { return cracks_; }
    const std::vector<int>& seal() const { return seal_; }
    uint8_t links(int chunk) const { return links_[chunk]; }

    float startX() const { return startX_; }
    float startY() const { return startY_; }

private:
    struct Gate { int chunk, side; };  // side of the door into the gate room
    Gate buildRegion(int region, int entryColumn, Rng& rng);
    void buildGate(int region, Gate gate);
    void buildHeart(int column);
    void carveChunk(int chunk);
    void connect(int a, int b, bool open);
    void buildArena(int index, int column, int row);
    void decorate(int chunk, Rng& rng);
    void addSpawns(int chunk, int region, Rng& rng);
    // After everything else, and drawing nothing from the generator, so a saved
    // seed still builds the same cave.
    void placeVents(uint32_t seed);
    // Gives every ladder its own shape, again without touching the generator.
    void shapeLadders(uint32_t seed);
    void fill(int x, int y, int w, int h, Tile tile);

    std::vector<Tile> tiles_;
    std::vector<Spawn> spawns_[kChunks];
    std::vector<Chest> chests_;
    std::vector<Lantern> lanterns_;
    std::vector<Vent> vents_;
    std::vector<int> ladders_;  // the upper chunk of every shaft
    std::vector<Crack> cracks_;
    std::vector<int> seal_;
    BossRoom bosses_[kBosses];
    uint8_t links_[kChunks] = {};
    float startX_ = 0.0f, startY_ = 0.0f;
};
