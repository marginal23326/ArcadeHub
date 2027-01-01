// Building one mountain from one seed: the order of the steps, and the retries.
#include "games/emberdeep/worldgen/common.h"

WorldBuilder::WorldBuilder(World& world, uint32_t seed, const std::atomic<bool>* stop)
    : w(world), rng(seed), salt(seed * 2654435761u), stop_(stop) {}

// `finish` completes the world even if it cannot be proven.
bool WorldBuilder::build(bool finish) {
    reset();
    if (!layout()) return false;
    makeRooms();
    if (!planJoins()) return false;
    for (size_t i = 0; i < w.rooms_.size(); ++i) carveRoom(static_cast<int>(i));
    for (int i = 0; i < World::kBosses; ++i) carveArena(i);
    for (size_t i = 0; i < w.rooms_.size(); ++i) furnish(static_cast<int>(i));
    for (const Join& j : joins) cut(j);
    relayDoorways();
    cutHeart();
    for (const Join& j : joins) {
        if (row(j.a) != row(j.b)) climb(j);  // last, so no later cut takes a rung away
    }
    placeDrafts();
    measure();
    placeFeatures();
    hideSecrets();
    flood();
    roughen();
    const bool proven = prove();
    if (stopped()) return false;
    complete = true;
    if (!proven && !finish) return false;  // it would only be thrown away
    sealTrials();
    paintRegions();
    populate();
    placeVents();
    w.depth_.assign(w.tiles_.size(), 0);
    w.shade(0, 0, kWidth - 1, kHeight - 1);
    return proven;
}

void WorldBuilder::reset() {
    w.tiles_.assign(static_cast<size_t>(kWidth) * kHeight, Tile::Rock);
    w.region_.assign(w.tiles_.size(), 0);
    for (auto& s : w.spawns_) s.clear();
    w.rooms_.clear();
    for (int16_t& r : w.roomOf_) r = -1;
    w.chests_.clear();
    w.lanterns_.clear();
    w.vents_.clear();
    w.drafts_.clear();
    w.cracks_.clear();
    w.levers_.clear();
    w.secrets_.clear();
    w.pockets_.clear();
    w.waystones_.clear();
    w.mapmakers_.clear();
    w.landmarks_.clear();
    w.trials_.clear();
    w.seal_.clear();
    for (BossRoom& b : w.bosses_) b = BossRoom{};
    w.wicks_ = w.repairs_ = w.unproven_ = 0;
    for (int8_t& l : land) l = -1;
    joins.clear();
    inside.assign(w.tiles_.size(), 0);
    locked.assign(w.tiles_.size(), 0);
    gated.assign(w.tiles_.size(), 0);
    loose.assign(w.tiles_.size(), 0);
    mustReach.clear();
    abilityLinks.clear();
    used.clear();
}

void WorldBuilder::prepare() {
    pendingLevers.clear();
    doorways.clear();
}

void World::generate(uint32_t seed, const std::atomic<bool>* stop) {
    // A few seeds grow a mountain whose parts miss each other; grow another.
    // Should none be proven, the best whole one stands (Go Back frees the hero).
    uint32_t best = 0;
    int fewest = 1 << 30;
    for (int attempt = 0; attempt < 200; ++attempt) {
        const uint32_t grown = seed + attempt * 0x9E3779B9u;
        WorldBuilder builder(*this, grown, stop);
        builder.prepare();
        attempts_ = attempt + 1;
        if (builder.build(false)) return;
        if (stop && stop->load(std::memory_order_relaxed)) return;
        if (builder.complete && unproven_ < fewest) {
            fewest = unproven_;
            best = grown;
        }
        if (attempt >= 23 && fewest < (1 << 30)) break;
    }
    WorldBuilder builder(*this, best, stop);
    builder.prepare();
    builder.build(true);
}
