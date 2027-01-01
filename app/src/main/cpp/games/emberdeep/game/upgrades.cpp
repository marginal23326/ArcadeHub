// Offering and applying upgrades.
#include "games/emberdeep/game/common.h"

using namespace gameparts;

bool EmberGame::canUpgrade() const {
    for (int i = 0; i < static_cast<int>(Perk::Mend); ++i) {
        if (levels_[i] < kPerks[i].max) return true;
    }
    return false;
}

void EmberGame::offerPerks() {
    if (choiceCount_ > 0 || pending_ <= 0 || boss_.beaten()) return;  // after the show
    Perk pool[static_cast<int>(Perk::Count)];
    int weight[static_cast<int>(Perk::Count)];
    int count = 0;
    for (int i = 0; i < static_cast<int>(Perk::Mend); ++i) {
        if (levels_[i] >= kPerks[i].max) continue;
        pool[count] = static_cast<Perk>(i);
        // New weapons turn up more often than small stat bumps.
        weight[count] = i < kWeapons ? (levels_[i] == 0 ? 16 : 12) : 8;
        ++count;
    }
    int filled = 0;
    while (filled < 3 && count > 0) {
        int total = 0;
        for (int i = 0; i < count; ++i) total += weight[i];
        int pick = rng_.below(total);
        int i = 0;
        while (pick >= weight[i]) pick -= weight[i++];
        choices_[filled++] = pool[i];
        pool[i] = pool[count - 1];
        weight[i] = weight[count - 1];
        --count;
    }
    // A rest or a felled guardian has already healed, so only a chest can get this.
    if (filled < 3 && hero_.hp < maxHp()) choices_[filled++] = Perk::Mend;
    if (filled == 0) {  // nothing left to give
        pending_ = 0;
        return;
    }
    choiceCount_ = filled;
    --pending_;
    events_.add(Cue::Choice, hero_.center());
}

void EmberGame::apply(Perk perk) {
    if (perk != Perk::Mend) ++levels_[static_cast<int>(perk)];
    if (perk == Perk::Mend) hero_.hp = maxHp();
    if (perk == Perk::Heart) hero_.hp = std::min(maxHp(), hero_.hp + 1);
}

void EmberGame::choose(int i) {
    if (i < 0 || i >= choiceCount_) return;
    apply(choices_[i]);
    choiceCount_ = 0;
    hero_.invulnerable = std::max(hero_.invulnerable, 0.8f);
    offerPerks();
}
