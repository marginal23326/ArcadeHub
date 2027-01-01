// The trial braziers and their waves.
#include "games/emberdeep/game/common.h"

using namespace gameparts;

void EmberGame::startTrial(int index) {
    const Trial& t = world_.trials()[index];
    // Not while standing in a doorway: it would shut on the hero.
    for (int tile : t.doors) {
        if (std::fabs(tile % World::kWidth + 0.5f - hero_.position.x) < 0.9f &&
            std::fabs(tile / World::kWidth + 0.5f - hero_.center().y) < 1.2f) {
            return;
        }
    }
    trial_ = index;
    wave_ = 0;
    waveWait_ = 1.2f;
    shut_.clear();
    for (int tile : t.doors) {
        shut_.push_back(world_.at(tile % World::kWidth, tile / World::kWidth));
        world_.setIndex(tile, Tile::Door);
    }
    for (Enemy& e : enemies_) e.alive = false;
    for (bool& a : active_) a = false;
    events_.add(Cue::Trial, hero_.center(), 0.0f);
}

// Creatures pour into the room, well away from the hero.
void EmberGame::spawnWave() {
    static constexpr Foe kKinds[6][4] = {
        {Foe::Crawler, Foe::Hopper, Foe::Flyer, Foe::Spitter}, {Foe::Puffcap, Foe::Hopper, Foe::Flyer, Foe::Puffcap},
        {Foe::Diver, Foe::Diver, Foe::Flyer, Foe::Wisp},       {Foe::Hopper, Foe::Spitter, Foe::Wisp, Foe::Crawler},
        {Foe::Sentry, Foe::Charger, Foe::Flyer, Foe::Hopper},  {Foe::Charger, Foe::Spitter, Foe::Wisp, Foe::Hopper}};
    const Trial& t = world_.trials()[trial_];
    std::vector<int> floors;
    // Well clear of the hero; in a cramped room, as clear as there is.
    for (float apart : {4.0f, 1.5f}) {
        for (int cell : world_.rooms()[t.room].cells) {
            const int ox = (cell % World::kCols) * World::kChunkW, oy = (cell / World::kCols) * World::kChunkH;
            for (int y = oy + 2; y < oy + World::kChunkH; ++y) {
                for (int x = ox + 1; x < ox + World::kChunkW - 1; ++x) {
                    const Tile under = world_.at(x, y + 1);
                    if (world_.at(x, y) == Tile::Air && world_.at(x, y - 1) == Tile::Air &&
                        (under == Tile::Rock || under == Tile::Platform) &&
                        std::fabs(x - hero_.position.x) > apart &&
                        (apart < 2.0f || std::fabs(y - hero_.position.y) < 8.0f)) {
                        floors.push_back(y * World::kWidth + x);
                    }
                }
            }
        }
        if (!floors.empty()) break;
    }
    for (int i = 0; i < 3 + wave_ && !floors.empty(); ++i) {
        const int spot = floors[rng_.below(static_cast<int>(floors.size()))];
        const Foe foe = kKinds[std::min<int>(t.region, 5)][rng_.below(4)];
        int x = spot % World::kWidth, y = spot / World::kWidth;
        if (foe == Foe::Flyer || foe == Foe::Wisp || foe == Foe::Diver) {
            for (int up = 0; up < 3 && world_.at(x, y - 1) == Tile::Air; ++up) --y;
        }
        const Spawn spawn{foe, static_cast<int16_t>(x), static_cast<int16_t>(y), wave_ == 2 && i == 0};
        // Slot 9 is never remembered as slain.
        spawnFoe(spawn, World::chunkAt(x, y), 9);
    }
}

void EmberGame::updateTrial(float dt) {
    if (trial_ < 0) return;
    waveAge_ += dt;
    for (Enemy& e : enemies_) {
        // Whatever hides out of reach fades in time, so a trial always ends.
        if (waveAge_ > 30.0f) e.alive = false;
        if (e.alive) return;
    }
    waveWait_ -= dt;
    if (waveWait_ > 0.0f) return;
    if (wave_ >= 3) {
        endTrial(true);
        return;
    }
    spawnWave();
    events_.add(Cue::Trial, hero_.center(), 1.0f);
    ++wave_;
    waveWait_ = 0.8f;
    waveAge_ = 0.0f;
}

void EmberGame::endTrial(bool won) {
    const Trial& t = world_.trials()[trial_];
    for (size_t i = 0; i < t.doors.size() && i < shut_.size(); ++i) {
        // Something broken open meanwhile stays open.
        const int tile = t.doors[i];
        if (world_.at(tile % World::kWidth, tile / World::kWidth) == Tile::Door) world_.setIndex(tile, shut_[i]);
    }
    if (won) {
        trials_ |= 1u << trial_;
        relics_ |= 1u << t.reward;
        hero_.hp = maxHp();
        events_.add(Cue::Trial, hero_.center(), 2.0f);
        events_.add(Cue::Relic, hero_.center(), t.reward);
    }
    trial_ = -1;
}
