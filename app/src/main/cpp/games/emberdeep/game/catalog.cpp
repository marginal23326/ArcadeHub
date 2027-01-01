// Names and blurbs of relics, upgrades, powers and bosses.
#include "games/emberdeep/game/common.h"

using namespace gameparts;

namespace {

const ArtInfo kArts[static_cast<int>(Art::Count)] = {
    {"Heal", "Stand still to get a heart back", 1},
    {"Big Boom", "Blasts everything near you", 3},
    {"Shield", "Blocks the next hit", 1},
    {"Stop Time", "Enemies freeze. You can move", 2},
    {"Big Beam", "A huge beam straight ahead", 2},
    {"Go Back", "Jump back to your lantern", 0},
};

}  // namespace

const RelicInfo& relicInfo(Relic relic) {
    static const RelicInfo kRelics[static_cast<int>(Relic::Count)] = {
        {"Thorn Crown", "Whatever touches you gets hurt"},
        {"Greedy Grub", "Half as many gems again"},
        {"Bright Coal", "Energy fills much faster"},
        {"Comet Tail", "Dash more often, and through enemies"},
        {"Lucky Clover", "Enemies drop more hearts"},
        {"Snail Shell", "A free shield every half minute"},
        {"Long Wick", "Your sword reaches farther"},
        {"Spring Heel", "Jump a little higher"},
        {"Quake Stone", "Your slam hits harder, more often"},
    };
    return kRelics[static_cast<int>(relic)];
}

const PerkInfo& perkInfo(Perk perk) { return kPerks[static_cast<int>(perk)]; }

const ArtInfo& artInfo(Art art) { return kArts[static_cast<int>(art)]; }

const char* EmberGame::bossName(int index) {
    static const char* const kNames[World::kBosses] = {"Bramble Matron", "Prism Warden", "Forge Colossus",
                                                       "The Snuffer", "Gale Moth"};
    return kNames[std::max(0, std::min(index, World::kBosses - 1))];
}
