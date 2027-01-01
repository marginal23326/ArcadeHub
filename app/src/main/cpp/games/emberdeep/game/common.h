// Shared by the files that make up EmberGame (ember_game.h).
#pragma once

#include "games/emberdeep/ember_game.h"
#include "games/emberdeep/ember_physics.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <utility>

namespace gameparts {

using phys::kAirJumpSpeed;
using phys::kBounceSpeed;
using phys::kGravity;
using phys::kJumpSpeed;
using phys::kMaxFall;
using phys::kRunSpeed;

constexpr float kSlamSpeed = 30.0f;
constexpr float kEps = 0.001f;
constexpr float kRemoteSlack = 0.2f;  // a key dropped this close to a jump is not a stop

const PerkInfo kPerks[static_cast<int>(Perk::Count)] = {
    {"Sword", "Hits enemies close to you", 3},
    {"Fireball", "Shoots the nearest enemy", 3},
    {"Fireflies", "Glowing bugs circle you", 3},
    {"Ice Ring", "Hurts and slows enemies", 3},
    {"Lightning", "Jumps from enemy to enemy", 3},
    {"Bombs", "Throws bombs that explode", 3},
    {"Extra Heart", "One more heart", 5},
    {"Stronger", "Hit 20% harder", 5},
    {"Rapid Fire", "Attack 15% more often", 4},
    {"Magnet", "Grab gems from far away", 2},
    {"Fast Feet", "Run faster", 3},
    {"Quick Energy", "Energy fills faster", 3},
    {"Full Health", "Fill all your hearts", 999},
};

inline int floorInt(float v) { return static_cast<int>(std::floor(v)); }

inline bool solid(Tile t) {
    return t == Tile::Rock || t == Tile::Cracked || t == Tile::Door || t == Tile::Seal ||
           t == Tile::Veil || t == Tile::Bounce || t == Tile::Gate;
}

}  // namespace gameparts
