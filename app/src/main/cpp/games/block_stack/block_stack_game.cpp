#include "games/block_stack/block_stack_game.h"

#include <algorithm>
#include <cmath>

namespace {

constexpr float kSpecialChance = 0.2f;
constexpr int kFirstSpecial = 3;

}  // namespace

int BlockStackGame::zoneStyle(int zone) {
    // After the last look, climb through them again without the harbour.
    return zone < kZoneStyles ? zone : 1 + (zone - kZoneStyles) % (kZoneStyles - 1);
}

void BlockStackGame::reset(StackMode mode, Rng& rng) {
    mode_ = mode;
    height_ = score_ = streak_ = perfects_ = bestStreak_ = zone_ = 0;
    charges_ = 1;
    pips_ = nets_ = 0;
    focus_ = over_ = choosing_ = falling_ = false;
    perks_.fill(0);
    lives_ = kStartLives;
    lean_ = 0.0f;
    phase_ = time_ = wind_ = 0.0f;
    tremor_ = reach_ = 0.0f;
    special_ = Special::None;
    blocks_.assign(1, {0.0f, 0.0f, kSize, kSize});
    floors_.clear();
    blocks_.reserve(128);
    floors_.reserve(128);
    spawn(rng);
}

void BlockStackGame::spawn(Rng& rng) {
    pieceTime_ = breath_ = 0.0f;
    focus_ = false;
    falling_ = false;

    const int style = zoneStyle(zone_);
    static constexpr Twist kTwists[kZoneStyles] = {Twist::None,    Twist::Gust,    Twist::Breathe,
                                                   Twist::Quake,   Twist::Phantom, Twist::LowGravity,
                                                   Twist::None};
    twist_ = kTwists[style];
    // The last zone draws a different twist for every floor.
    if (style == kZoneStyles - 1) twist_ = kTwists[1 + rng.below(kZoneStyles - 2)];

    const Special previous = special_;
    special_ = Special::None;
    const bool midas = perk(Blueprint::Midas) > 0;
    if (height_ >= kFirstSpecial && previous == Special::None &&
        rng.chance(midas ? kSpecialChance + 0.1f : kSpecialChance)) {
        const float roll = rng.unit();
        const bool damaged = mode_ == StackMode::Crane
                                 ? std::fabs(lean_) > 0.2f
                                 : blocks_.back().width < kSize || blocks_.back().depth < kSize;
        if (roll < (midas ? 0.55f : 0.32f)) special_ = Special::Gold;
        else if (roll < 0.62f) special_ = Special::Magnet;
        else if (roll < 0.84f) special_ = Special::Comet;
        else special_ = damaged ? Special::Prism : Special::Magnet;
    }

    if (mode_ == StackMode::Tower) {
        position_ = -kRange;
        direction_ = 1.0f;
        phase_ = -kPi * 0.5f;
    } else {
        // Each floor starts its swing from one side or the other.
        phase_ = (rng.chance(0.5f) ? 0.5f : 1.5f) * kPi;
        wind_ = twist_ == Twist::Gust ? (rng.chance(0.5f) ? 1.0f : -1.0f) * rng.range(70.0f, 150.0f)
                                      : 0.0f;
    }
}

float BlockStackGame::pace() const {
    float factor = 1.0f - 0.1f * perk(Blueprint::SlowWinds);
    if (focus_) factor *= 0.4f;
    if (special_ == Special::Comet) factor *= 1.3f;
    return factor;
}

float BlockStackGame::perfectWindow(float base) const {
    float window = base * (1.0f + 0.3f * perk(Blueprint::SteadyHands));
    if (special_ == Special::Magnet) window *= 2.8f;
    return window;
}

float BlockStackGame::breathe() const {
    if (twist_ != Twist::Breathe || mode_ == StackMode::Crane) return 1.0f;
    // Starts full and narrows to 60%, a bit off the beat of the sweep.
    return 0.8f + 0.2f * std::cos(breath_);
}

float BlockStackGame::quake() const {
    if (twist_ != Twist::Quake || mode_ == StackMode::Crane) return 0.0f;
    // Eases in, so the first moments of a floor are calm.
    const float amount = saturate(pieceTime_ * 2.0f);
    return std::sin(tremor_) * amount * 42.0f;
}

float BlockStackGame::visibility() const {
    if (twist_ != Twist::Phantom) return 1.0f;
    float near;  // 0 over the target, 1 and beyond far from it
    if (mode_ == StackMode::Tower) {
        near = std::fabs(position_) / (kRange * 0.6f);
    } else {
        if (falling_) return 1.0f;
        near = std::fabs(std::sin(phase_));
    }
    return clampf((near - 0.6f) * 3.0f, 0.06f, 1.0f);
}

DropOutcome BlockStackGame::update(float dt, Rng& rng) {
    DropOutcome out;
    if (over_ || choosing_) return out;
    time_ += dt;
    pieceTime_ += dt;
    const float beat = focus_ ? 0.4f : 1.0f;
    breath_ += 5.2f * beat * dt;
    tremor_ += 2.6f * beat * dt;
    reach_ = approach(reach_, swayReach(), 8.0f, dt);

    float gust = 1.0f;
    if (twist_ == Twist::Gust) gust = 1.0f + 0.6f * std::sin(pieceTime_ * 5.0f);

    if (mode_ == StackMode::Tower) {
        const float speed = std::min(450.0f + height_ * 8.0f, 820.0f) * pace();
        if (twist_ == Twist::LowGravity) {
            phase_ += speed / kRange * 1.15f * dt;
            position_ = std::sin(phase_) * kRange;
        } else {
            position_ += direction_ * speed * gust * dt;
            if (position_ > kRange) {
                position_ = kRange;
                direction_ = -1.0f;
            } else if (position_ < -kRange) {
                position_ = -kRange;
                direction_ = 1.0f;
            }
        }
    } else if (falling_) {
        const float step = focus_ ? dt * 0.55f : dt;
        velocity_.y -= gravity() * step;
        fall_.x += (velocity_.x + wind_) * step;
        fall_.y += velocity_.y * step;
        if (fall_.y - kFloorHeight * 0.5f <= towerTop()) {
            fall_.y = towerTop() + kFloorHeight * 0.5f;
            land(out);
            if (out.grade != Grade::None) placed(out, rng);
        }
    } else {
        phase_ += swingRate() * dt;
    }
    return out;
}

float BlockStackGame::swingRate() const {
    float rate = std::min(2.2f + height_ * 0.035f, 4.2f) * pace();
    if (twist_ == Twist::LowGravity) rate *= 0.8f;
    return rate;
}

float BlockStackGame::swingReach() const {
    const float reach = std::min(0.62f + height_ * 0.006f, 0.85f);
    return twist_ == Twist::LowGravity ? reach * 1.3f : reach;
}

float BlockStackGame::swingAngle() const { return swingReach() * std::sin(phase_); }

float BlockStackGame::gravity() const { return twist_ == Twist::LowGravity ? 1100.0f : 2600.0f; }

Vec2 BlockStackGame::load() const {
    if (falling_) return fall_;
    float cable = kCable;
    if (twist_ == Twist::Breathe) cable += std::sin(pieceTime_ * 4.2f) * 55.0f;
    const Vec2 hook = pivot();
    const float angle = swingAngle();
    return {hook.x + std::sin(angle) * cable, hook.y - std::cos(angle) * cable};
}

Vec2 BlockStackGame::releaseVelocity() const {
    // A share of the swing carries into the fall, so a good drop leads a little.
    const float angle = swingAngle();
    const float angular = swingReach() * std::cos(phase_) * swingRate();
    return {std::cos(angle) * kCable * angular * 0.28f, 0.0f};
}

float BlockStackGame::landingX() const {
    const Vec2 from = falling_ ? fall_ : load();
    const Vec2 v = falling_ ? velocity_ : releaseVelocity();
    const float drop = std::max(0.0f, from.y - kFloorHeight * 0.5f - towerTop());
    const float g = gravity();
    const float t = (v.y + std::sqrt(v.y * v.y + 2.0f * g * drop)) / g;
    return from.x + (v.x + wind_) * t;
}

float BlockStackGame::swayReach() const {
    if (mode_ != StackMode::Crane || height_ == 0) return 0.0f;
    float reach = 3.0f + std::fabs(lean_) * 62.0f;
    if (twist_ == Twist::Quake) reach += 30.0f;
    if (perk(Blueprint::Gyroscope)) reach *= 0.5f;
    if (focus_) reach *= 0.2f;
    return reach * std::min(1.0f, height_ / 6.0f);
}

float BlockStackGame::sway(int floor) const {
    if (mode_ != StackMode::Crane || height_ == 0) return 0.0f;
    // Only the upper floors move much; the base stays put.
    const float up = saturate(1.0f - (height_ - 1 - floor) / 14.0f);
    return std::sin(time_ * 1.7f) * reach_ * up * up;
}

void BlockStackGame::release() {
    fall_ = load();
    velocity_ = releaseVelocity();
    falling_ = true;
}

StackBlock BlockStackGame::movingBlock() const {
    StackBlock m = blocks_.back();
    m.special = special_;
    const float size = breathe();
    m.width *= size;
    m.depth *= size;
    (movingAlongX() ? m.x : m.z) = position_;
    return m;
}

bool BlockStackGame::useFocus() {
    if (over_ || choosing_ || focus_ || falling_ || charges_ == 0) return false;
    --charges_;
    focus_ = true;
    return true;
}

int BlockStackGame::multiplier() const {
    return std::min(1 + streak_ / 2, 5 + 2 * perk(Blueprint::Showman));
}

DropOutcome BlockStackGame::drop(Rng& rng) {
    DropOutcome out;
    if (over_ || choosing_) return out;
    if (mode_ == StackMode::Crane) {
        if (!falling_) release();
        return out;
    }
    dropBlock(out);
    placed(out, rng);
    return out;
}

void BlockStackGame::dropBlock(DropOutcome& out) {
    StackBlock below = blocks_.back();
    const bool alongX = movingAlongX();
    StackBlock moving = movingBlock();
    out.special = special_;

    // A quake is judged where the tower is now.
    const float shift = quake();
    out.shift = shift;
    const float center = (alongX ? below.x : below.z) + shift;
    const float size = alongX ? below.width : below.depth;
    const float mine = alongX ? moving.width : moving.depth;
    const float offset = position_ - center;
    const float miss = std::fabs(offset);
    const float window = perfectWindow(std::max(14.0f, size * 0.055f));
    StackBlock next = below;
    next.special = special_;

    const float lo = std::max(center - size * 0.5f, position_ - mine * 0.5f);
    const float hi = std::min(center + size * 0.5f, position_ + mine * 0.5f);

    if (hi - lo <= 4.0f) {
        out.grade = Grade::Miss;
        out.hasOffcut = true;
        out.side = offset < 0 ? -1 : 1;
        out.block = moving;
        return;
    }
    if (miss <= window && mine >= size * 0.9f) {
        out.grade = Grade::Perfect;
    } else {
        const float kept = hi - lo;
        out.grade = miss <= window * 2.2f && kept >= size * 0.85f ? Grade::Great : Grade::Good;
        (alongX ? next.width : next.depth) = kept;
        (alongX ? next.x : next.z) = (lo + hi) * 0.5f - shift;
        // Only what hung over the edge falls.
        const float over = mine * 0.5f + miss - size * 0.5f;
        if (over > 1.0f) {
            out.hasOffcut = true;
            out.side = offset < 0 ? -1 : 1;
            out.block = moving;
            const float edge = center + out.side * size * 0.5f;
            (alongX ? out.block.width : out.block.depth) = over;
            (alongX ? out.block.x : out.block.z) = edge + out.side * over * 0.5f;
            (alongX ? out.block.z : out.block.x) = alongX ? next.z : next.x;
        }
    }
    next.grade = out.grade;
    blocks_.push_back(next);
}

void BlockStackGame::land(DropOutcome& out) {
    const bool first = floors_.empty();
    const float target = first ? 0.0f : floors_.back().x + sway(height_ - 1);
    float offset = fall_.x - target;
    const float miss = std::fabs(offset);
    const float window = craneWindow();
    out.special = special_;
    out.at = fall_;
    out.velocity = velocity_.x + wind_;

    const float reach = first ? (kFoundation - kFloorWidth) * 0.5f : kFloorWidth * 0.55f;
    if (miss > reach) {
        out.grade = Grade::Miss;
        out.hasOffcut = true;
        out.side = offset < 0 ? -1 : 1;
        return;
    }
    if (miss <= window) {
        out.grade = Grade::Perfect;
        offset = 0.0f;
    } else {
        out.grade = miss <= window * 2.4f ? Grade::Great : Grade::Good;
    }

    CraneFloor floor;
    floor.x = first ? offset : floors_.back().x + offset;
    floor.special = special_;
    floor.grade = out.grade;
    floors_.push_back(floor);
    out.at.x = fall_.x;

    // The lean remembers each off-centre floor, and forgets slowly. Dropping
    // to the other side pays it back.
    if (!first) lean_ = lean_ * 0.965f + offset / kFloorWidth * 1.8f;
    if (out.grade == Grade::Perfect) lean_ *= special_ == Special::Prism ? 0.0f : 0.7f;
}

void BlockStackGame::placed(DropOutcome& out, Rng& rng) {
    if (out.grade == Grade::Miss) {
        streak_ = 0;
        if (nets_ > 0) {
            --nets_;
            out.saved = true;
        } else if (mode_ == StackMode::Crane) {
            out.lifeLost = true;
            if (--lives_ <= 0) over_ = true;
        } else {
            over_ = true;
        }
        if (!over_) spawn(rng);
        return;
    }

    ++height_;

    // Great keeps the streak alive; anything worse ends it.
    if (out.grade == Grade::Perfect) {
        ++streak_;
        ++perfects_;
        bestStreak_ = std::max(bestStreak_, streak_);
    } else if (out.grade == Grade::Good) {
        streak_ = 0;
    }

    int points = out.grade == Grade::Perfect ? 20 : out.grade == Grade::Great ? 12 : 8;
    points *= multiplier();
    if (out.special == Special::Gold) points *= perk(Blueprint::Midas) ? 10 : 5;
    if (out.special == Special::Comet) points *= 3;

    if (out.grade == Grade::Perfect) {
        // Growing back.
        const bool green = perk(Blueprint::GreenThumb) > 0;
        const bool streaked = streak_ >= (green ? 2 : 3);
        const bool prism = out.special == Special::Prism;
        if (streaked || prism) {
            const float grow = prism ? 80.0f : green ? 34.0f : 22.0f;
            if (mode_ == StackMode::Tower) {
                StackBlock& b = blocks_.back();
                out.grown = b.width < kSize || b.depth < kSize;
                b.width = std::min(kSize, b.width + grow);
                b.depth = std::min(kSize, b.depth + grow);
            }
        }

        const bool bonus = out.special == Special::Gold || out.special == Special::Comet;
        pips_ += bonus ? 2 : 1;
        if (pips_ >= kPips) {
            if (charges_ < maxCharges()) {
                ++charges_;
                pips_ -= kPips;
                out.charged = true;
            } else {
                pips_ = kPips;
            }
        }
    }

    // A crane that leans too far sheds its top floors.
    if (mode_ == StackMode::Crane && std::fabs(lean_) > 1.0f) {
        out.collapsed = std::min(3, height_);
        for (int i = 0; i < out.collapsed; ++i) {
            out.rubble[i] = floors_.back();
            out.rubble[i].x += sway(height_ - 1);
            floors_.pop_back();
            --height_;
        }
        lean_ *= 0.3f;
        streak_ = 0;
        out.lifeLost = true;
        if (--lives_ <= 0) over_ = true;
    }

    // Zones are only ever reached once, even if floors fall back below one.
    if (!over_ && height_ >= (zone_ + 1) * kZoneFloors) {
        ++zone_;
        out.newZone = true;
        points += 50 * zone_;
    }
    out.points = points;
    score_ += points;

    if (over_) return;
    spawn(rng);
    if (out.newZone) makeOffers(rng);
}

bool BlockStackGame::offerable(Blueprint p) const {
    const bool crane = mode_ == StackMode::Crane;
    switch (p) {
        case Blueprint::Rebuild:
            if (crane) return lives_ < kMaxLives;
            return std::min(blocks_.back().width, blocks_.back().depth) < kSize * 0.85f;
        case Blueprint::SteadyHands: return perk(p) < 2;
        case Blueprint::SlowWinds: return perk(p) < 2;
        case Blueprint::SafetyNet: return !crane && nets_ < 2;
        case Blueprint::Midas: return perk(p) < 1;
        case Blueprint::Reservoir: return perk(p) < 2;
        case Blueprint::GreenThumb: return !crane && perk(p) < 1;
        case Blueprint::Showman: return perk(p) < 2;
        case Blueprint::Gyroscope:
        case Blueprint::LaserLevel: return crane && perk(p) < 1;
        default: return false;
    }
}

void BlockStackGame::makeOffers(Rng& rng) {
    std::array<Blueprint, static_cast<int>(Blueprint::Count)> pool{};
    int count = 0;
    for (int i = 0; i < static_cast<int>(Blueprint::Count); ++i) {
        const Blueprint p = static_cast<Blueprint>(i);
        if (offerable(p)) pool[count++] = p;
    }
    for (Blueprint& offer : offers_) {
        if (count == 0) {
            offer = Blueprint::Payday;
            continue;
        }
        const int pick = rng.below(count);
        offer = pool[pick];
        pool[pick] = pool[--count];
    }
    choosing_ = true;
}

void BlockStackGame::choosePerk(int index, Rng& rng) {
    if (!choosing_ || index < 0 || index >= 3) return;
    const Blueprint p = offers_[index];
    ++perks_[static_cast<int>(p)];
    switch (p) {
        case Blueprint::Rebuild:
            if (mode_ == StackMode::Crane) {
                lives_ = std::min(kMaxLives, lives_ + 1);
            } else {
                blocks_.back().width = blocks_.back().depth = kSize;
            }
            break;
        case Blueprint::SafetyNet: ++nets_; break;
        case Blueprint::Reservoir: charges_ = maxCharges(); break;
        case Blueprint::Payday: score_ += 250 * zone_; break;
        default: break;
    }
    choosing_ = false;
    const Special kept = special_;
    spawn(rng);  // the blueprint applies from a fresh approach
    special_ = kept;
}
