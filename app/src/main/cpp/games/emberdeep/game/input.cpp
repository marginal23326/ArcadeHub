// What the buttons do: walking taps, jumping and DOWN.
#include "games/emberdeep/game/common.h"

using namespace gameparts;

namespace {

constexpr float kDoubleTap = 0.26f;

}  // namespace

void EmberGame::press(int direction) {
    if (dead() || choosing()) return;
    leaping_ = false;
    if (has(kDash) && direction == tapDirection_ && sinceTap_ < kDoubleTap) {
        hero_.facing = direction;
        dash();
        tapDirection_ = 0;
        return;
    }
    tapDirection_ = direction;
    sinceTap_ = 0.0f;
}

void EmberGame::jump() {
    if (dead() || choosing()) return;
    hero_.healing = hero_.recalling = 0.0f;
    buffer_ = 0.12f;
    sinceJump_ = 0.0f;
    // The direction last held rides along, even if the remote let go of it.
    if (sinceDirection_ < kRemoteSlack) carry_ = lastDirection_;
}

void EmberGame::leap(int direction) {
    if (dead() || choosing()) return;
    jump();
    carry_ = hero_.facing = direction;
    leaping_ = true;
}

void EmberGame::down() {
    if (dead() || choosing()) return;
    // A double tap casts the Flare. Only a tap with nothing else to do starts one,
    // so dropping through a ledge and then diving never spends the focus.
    const bool twice = sinceDown_ < kDoubleTap && hero_.grounded;
    sinceDown_ = 1.0f;
    if (twice && charge_ >= kPips) {
        cast(Art::Flare);
        return;
    }
    if (nearLantern_ >= 0 && hero_.grounded) {  // rest
        hero_.hp = maxHp();
        resetFoes();
        events_.add(Cue::Lantern, hero_.center(), 1.0f);
        if (canUpgrade() && glim_ >= kindleCost()) {
            glim_ -= kindleCost();
            ++bought_;
            ++pending_;
            offerPerks();
        }
        return;
    }
    if (nearMapmaker_ >= 0 && hero_.grounded) {  // buy the map of this land
        const Site& s = world_.mapmakers()[nearMapmaker_];
        if (glim_ >= kMapCost) {
            glim_ -= kMapCost;
            mapped_ |= 1u << s.region;
            nearMapmaker_ = -1;
            events_.add(Cue::MapFound, {s.x + 0.5f, s.y - 0.5f}, s.region);
            return;
        }
        events_.add(Cue::MapShort, {s.x + 0.5f, s.y - 0.5f});  // and DOWN still drops or slams
    }
    if (hero_.grounded) {
        const int ty = floorInt(hero_.position.y + 0.1f);
        const int x0 = floorInt(hero_.position.x - Hero::kWidth * 0.5f);
        const int x1 = floorInt(hero_.position.x + Hero::kWidth * 0.5f - kEps);
        bool platform = false, rock = false, cracked = false;
        for (int x = x0; x <= x1; ++x) {
            const Tile t = world_.at(x, ty);
            platform |= t == Tile::Platform;
            cracked |= t == Tile::Cracked;
            rock |= solid(t) && t != Tile::Cracked;
        }
        if (platform && !rock && !cracked) {
            events_.sound(Sfx::EmberDrop, hero_.position);
            dropTime_ = 0.22f;
            hero_.grounded = false;
            coyote_ = 0.0f;
        } else if (cracked && has(kSlam)) {  // hop, then come down hard
            hero_.velocity.y = -9.0f;
            hero_.grounded = false;
            coyote_ = 0.0f;
            hero_.slamming = true;
            slamWait_ = kSlamCool;
            events_.sound(Sfx::EmberDive, hero_.position);
        } else {
            sinceDown_ = 0.0f;
        }
    } else if (has(kSlam) && !hero_.slamming && slamWait_ <= 0.0f) {
        hero_.slamming = true;
        slamWait_ = kSlamCool * (has(Relic::Quake) ? 0.4f : 1.0f);
        hero_.dashTime = 0.0f;
        hero_.velocity = {0.0f, kSlamSpeed * 0.6f};
        carry_ = 0;
        events_.sound(Sfx::EmberDive, hero_.center());
    }
}
