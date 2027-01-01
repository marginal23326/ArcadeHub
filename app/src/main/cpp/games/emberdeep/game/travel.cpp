// Waystones and embers.
#include "games/emberdeep/game/common.h"

using namespace gameparts;

int EmberGame::waystonesLit() const {
    int n = 0;
    for (int i = 0; i < static_cast<int>(world_.waystones().size()); ++i) n += waystoneLit(i) ? 1 : 0;
    return n;
}

void EmberGame::travel(int waystone) {
    if (dead() || boss_.active() || trial_ >= 0 || waystone < 0 ||
        waystone >= static_cast<int>(world_.waystones().size()) || !waystoneLit(waystone)) {
        return;
    }
    const Site& to = world_.waystones()[waystone];
    const int hp = hero_.hp;
    place({to.x + 0.5f, to.y + 1.0f}, abilities_);
    hero_.hp = hp;
    hero_.invulnerable = 1.0f;
    nearWaystone_ = waystone;
    resetFoes();
    events_.add(Cue::Travel, hero_.center());
}

int EmberGame::embers() const {
    int count = 0;
    for (int i = 0; i < World::kBosses; ++i) count += i != World::kFinalBoss && bossDown(i) ? 1 : 0;
    return count;
}
