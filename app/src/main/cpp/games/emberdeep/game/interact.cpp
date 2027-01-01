// Lanterns, chests, levers, secrets, breakable rock and the map.
#include "games/emberdeep/game/common.h"

using namespace gameparts;

void EmberGame::breakCrack(int crack) {
    if (crack >= 64 || (broken_ >> crack) & 1u) return;
    broken_ |= 1ull << crack;
    const Crack& c = world_.cracks()[crack];
    for (int index : c.tiles) {
        world_.setIndex(index, c.after);
        events_.add(Cue::Break, {index % World::kWidth + 0.5f, index / World::kWidth + 0.5f});
    }
}

void EmberGame::breakAround(int tx, int ty, int radius) {
    for (int i = 0; i < static_cast<int>(world_.cracks().size()); ++i) {
        for (int index : world_.cracks()[i].tiles) {
            const int x = index % World::kWidth, y = index / World::kWidth;
            if (std::abs(x - tx) <= radius && y - ty <= 1 && ty - y <= radius) {
                breakCrack(i);
                break;
            }
        }
    }
}

void EmberGame::touchThings() {
    const Vec2 at = hero_.center();
    markSeen(at);

    nearLantern_ = -1;
    for (int i = 0; i < static_cast<int>(world_.lanterns().size()); ++i) {
        const Lantern& l = world_.lanterns()[i];
        if (std::fabs(l.x + 0.5f - at.x) < 1.2f && std::fabs(l.y + 0.3f - at.y) < 1.2f) {
            nearLantern_ = i;
            if (checkpoint_ != i) {
                checkpoint_ = i;
                lit_ |= 1u << i;
                hero_.hp = maxHp();
                events_.add(Cue::Lantern, {l.x + 0.5f, l.y + 0.5f});
            }
        }
    }

    for (int i = 0; i < static_cast<int>(world_.chests().size()) && i < 64; ++i) {
        const Chest& c = world_.chests()[i];
        if (chestOpen(i) || std::fabs(c.x + 0.5f - at.x) > 0.9f || std::fabs(c.y + 0.4f - at.y) > 1.0f) {
            continue;
        }
        chests_ |= 1ull << i;
        const Vec2 where{c.x + 0.5f, c.y + 0.5f};
        events_.add(Cue::Chest, where);
        switch (c.loot) {
            case Loot::Perk:
                ++pending_;
                offerPerks();
                break;
            case Loot::Ward:
            case Loot::Hush:
            case Loot::Lance: {
                const Art art = c.loot == Loot::Ward ? Art::Ward : c.loot == Loot::Hush ? Art::Hush : Art::Lance;
                arts_ |= static_cast<uint8_t>(1u << static_cast<int>(art));
                charge_ = static_cast<float>(kPips);  // try it at once
                events_.add(Cue::Ability, where, 0.0f, {static_cast<float>(art), 1.0f});
                break;
            }
            case Loot::Vigor:
                ++vigor_;
                hero_.hp = maxHp();
                events_.add(Cue::Ability, where, 0.0f);
                break;
            case Loot::Slam:
                abilities_ |= kSlam;
                events_.add(Cue::Ability, where, kSlam);
                break;
            case Loot::Dash:
                abilities_ |= kDash;
                events_.add(Cue::Ability, where, kDash);
                break;
            case Loot::Relic:
                relics_ |= 1u << c.extra;
                events_.add(Cue::Relic, where, c.extra);
                break;
            case Loot::Wick:
                ++wicks_;
                drop(where, 24, false);
                if (wicks_ % 4 == 0) {
                    ++vigor_;
                    hero_.hp = maxHp();
                }
                events_.add(Cue::Wick, where, static_cast<float>(wicks_));
                break;
        }
    }

    if (shade_.glim > 0 && length(shade_.position - hero_.position) < 1.2f) {
        glim_ += shade_.glim;
        events_.add(Cue::Recover, {shade_.position.x, shade_.position.y - 0.6f},
                    static_cast<float>(shade_.glim));
        shade_.glim = 0;
    }

    if (!sealOpen_ && !world_.seal().empty()) {
        const int index = world_.seal().front();
        const Vec2 seal{index % World::kWidth + 2.0f, static_cast<float>(index / World::kWidth)};
        if (length(seal - hero_.position) < 3.0f) {
            if (embers() >= World::kEmbersNeeded) {
                openSeal();
                events_.add(Cue::SealOpen, seal);
            } else if (sealedWait_ <= 0.0f) {
                sealedWait_ = 4.0f;
                events_.add(Cue::Sealed, seal);
            }
        }
    }
}

// The map fills in with what has been on screen around the hero, and only in
// the room it stands in: nothing is learnt through rock.
void EmberGame::markSeen(Vec2 at) {
    const int here = World::chunkAt(at.x, at.y);
    const int room = world_.roomOf(here);
    for (float dy : {-5.0f, 0.0f, 5.0f}) {
        for (float dx : {-9.0f, 0.0f, 9.0f}) {
            const int c = World::chunkAt(at.x + dx, at.y + dy);
            if (c == here || (room >= 0 && world_.roomOf(c) == room)) seen_[c / 30] |= 1u << (c % 30);
        }
    }
}

void EmberGame::touchSites() {
    const Vec2 at = hero_.center();
    auto by = [&](int x, int y, float reach) {
        return std::fabs(x + 0.5f - at.x) < reach && std::fabs(y + 0.3f - at.y) < 1.2f;
    };
    nearWaystone_ = -1;
    for (int i = 0; i < static_cast<int>(world_.waystones().size()); ++i) {
        const Site& s = world_.waystones()[i];
        if (!by(s.x, s.y, 1.3f)) continue;
        nearWaystone_ = i;
        if (!waystoneLit(i)) {
            waystones_ |= 1u << i;
            events_.add(Cue::Waystone, {s.x + 0.5f, s.y - 0.5f});
        }
    }
    nearMapmaker_ = -1;
    for (int i = 0; i < static_cast<int>(world_.mapmakers().size()); ++i) {
        const Site& s = world_.mapmakers()[i];
        if (!mapped(s.region) && by(s.x, s.y, 1.2f)) nearMapmaker_ = i;
    }
    for (int i = 0; i < static_cast<int>(world_.levers().size()); ++i) {
        const Lever& l = world_.levers()[i];
        if (leverPulled(i) || !by(l.x, l.y, 0.9f)) continue;
        levers_ |= 1u << i;
        for (int index : l.gate) {
            world_.setIndex(index, Tile::Air);
            events_.add(Cue::Break, {index % World::kWidth + 0.5f, index / World::kWidth + 0.5f});
        }
        events_.add(Cue::Lever, {l.x + 0.5f, l.y + 0.5f});
    }
    // False rock gives way as soon as the hero leans into it.
    for (int i = 0; i < static_cast<int>(world_.secrets().size()); ++i) {
        if ((secrets_ >> i) & 1u) continue;
        for (int index : world_.secrets()[i]) {
            const float dx = index % World::kWidth + 0.5f - at.x, dy = index / World::kWidth + 0.5f - at.y;
            if (std::fabs(dx) > 0.8f || std::fabs(dy) > 1.0f) continue;
            secrets_ |= 1u << i;
            for (int tile : world_.secrets()[i]) {
                world_.setIndex(tile, Tile::Air);
                events_.add(Cue::Break, {tile % World::kWidth + 0.5f, tile / World::kWidth + 0.5f});
            }
            events_.add(Cue::Secret, at);
            break;
        }
    }
    if (trial_ < 0 && !boss_.active() && hero_.grounded) {
        for (int i = 0; i < static_cast<int>(world_.trials().size()); ++i) {
            const Trial& t = world_.trials()[i];
            if (!trialDone(i) && by(t.x, t.y, 0.9f)) startTrial(i);
        }
    }
}
