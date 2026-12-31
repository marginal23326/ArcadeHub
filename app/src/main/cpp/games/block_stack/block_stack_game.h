#pragma once

#include <array>
#include <vector>

#include "core/math.h"
#include "core/rng.h"

// Rules of Block Stack, independent of drawing. Two ways to build:
//  Tower - a floor slides over the tower, alternating axes; overhang is cut off.
//  Crane - a floor swings from a hook; the tower keeps every mistake and leans.
// Both share the climb: a new zone every ten floors, each with its own
// twist, special floors, a focus charge that slows time, and a blueprint to
// pick at every zone.
enum class StackMode { Tower, Crane };
inline constexpr int kStackModes = 2;

enum class Special { None, Gold, Magnet, Comet, Prism };
enum class Twist { None, Gust, Breathe, Quake, Phantom, LowGravity };
// None: nothing was decided (yet).
enum class Grade { None, Perfect, Great, Good, Miss };

enum class Blueprint {
    Rebuild,      // full size again (crane: one more life)
    SteadyHands,  // wider perfect window
    SlowWinds,    // everything moves a little slower
    SafetyNet,    // one miss forgiven
    Midas,        // more gold, worth double
    Reservoir,    // one more focus charge, all refilled
    GreenThumb,   // the block grows back sooner and faster
    Showman,      // higher multiplier
    Gyroscope,    // crane: half the sway
    LaserLevel,   // crane: see where the floor will land
    Payday,       // points now
    Count
};

struct StackBlock {
    float x, z, width, depth;
    Special special = Special::None;
    Grade grade = Grade::None;
};

struct CraneFloor {
    float x;  // centre, before sway
    Special special = Special::None;
    Grade grade = Grade::None;
};

struct DropOutcome {
    Grade grade = Grade::None;
    Special special = Special::None;
    bool grown = false;
    bool saved = false;     // a safety net took the miss
    bool lifeLost = false;  // crane
    bool newZone = false;
    bool charged = false;  // a focus charge filled up
    int points = 0;

    bool hasOffcut = false;
    int side = 1;  // which side of the tower the offcut fell from
    StackBlock block{};
    Vec2 at{};  // crane: where the floor landed or fell from
    float velocity = 0.0f;
    float shift = 0.0f;  // tower: how far a quake had it displaced

    int collapsed = 0;  // crane: floors shaken off the top
    std::array<CraneFloor, 3> rubble{};
};

class BlockStackGame {
public:
    static constexpr int kZoneFloors = 10;
    static constexpr int kZoneStyles = 7;

    // Tower
    static constexpr float kSize = 300.0f;  // footprint of a full block
    static constexpr float kHeight = 44.0f;
    static constexpr float kRange = 430.0f;  // how far the block travels
    // Crane, in world units with y up from the ground
    static constexpr float kFloorWidth = 220.0f;
    static constexpr float kFloorHeight = 88.0f;
    static constexpr float kCable = 240.0f;
    static constexpr float kPivotRise = 540.0f;  // hook pivot above the tower top
    static constexpr float kFoundation = 460.0f;
    static constexpr int kStartLives = 3;
    static constexpr int kMaxLives = 5;
    static constexpr float kCranePerfect = 15.0f;  // before blueprints and specials

    static constexpr int kPips = 5;  // perfects per focus charge

    void reset(StackMode mode, Rng& rng);
    // The crane lands its floor from here; the tower never decides anything.
    DropOutcome update(float dt, Rng& rng);
    // Places the piece, or releases it from the hook.
    DropOutcome drop(Rng& rng);
    bool useFocus();

    // At each new zone the game waits for one of three blueprints.
    bool choosing() const { return choosing_; }
    const std::array<Blueprint, 3>& offers() const { return offers_; }
    void choosePerk(int index, Rng& rng);
    int perk(Blueprint p) const { return perks_[static_cast<int>(p)]; }

    StackMode mode() const { return mode_; }
    bool over() const { return over_; }
    int height() const { return height_; }  // floors standing
    int score() const { return score_; }
    int streak() const { return streak_; }  // consecutive perfect drops
    int multiplier() const;
    int perfects() const { return perfects_; }
    int bestStreak() const { return bestStreak_; }

    int zone() const { return zone_; }
    static int zoneStyle(int zone);  // which of the looks a zone wears
    Twist twist() const { return twist_; }
    Special special() const { return special_; }  // of the piece in play

    int charges() const { return charges_; }
    int maxCharges() const { return 2 + perk(Blueprint::Reservoir); }
    int pips() const { return pips_; }
    bool focusing() const { return focus_; }
    int nets() const { return nets_; }
    float time() const { return time_; }  // seconds of this run

    bool movingAlongX() const { return height_ % 2 == 0; }
    // Index 0 is the foundation.
    const std::vector<StackBlock>& blocks() const { return blocks_; }
    StackBlock movingBlock() const;
    // Quake: how far the structure below is displaced.
    float quake() const;
    // Phantom: how solid the moving piece looks right now.
    float visibility() const;

    // Crane
    const std::vector<CraneFloor>& floors() const { return floors_; }
    int lives() const { return lives_; }
    float lean() const { return lean_; }  // -1..1; past either end it collapses
    bool falling() const { return falling_; }
    float wind() const { return wind_; }
    float towerTop() const { return height_ * kFloorHeight; }
    float topX() const { return floors_.empty() ? 0.0f : floors_.back().x; }
    float sway(int floor) const;  // horizontal offset of a floor right now
    Vec2 pivot() const { return {topX(), towerTop() + kPivotRise}; }
    Vec2 load() const;            // centre of the hanging or falling floor
    float landingX() const;       // where a release right now would put it
    float craneWindow() const { return perfectWindow(kCranePerfect); }

private:
    void spawn(Rng& rng);
    void dropBlock(DropOutcome& out);
    void release();
    void land(DropOutcome& out);
    // Scores a placed piece and moves the run on.
    void placed(DropOutcome& out, Rng& rng);
    void makeOffers(Rng& rng);
    bool offerable(Blueprint p) const;

    float pace() const;       // speed factor from perks, focus and specials
    float perfectWindow(float base) const;
    float breathe() const;    // size factor of the moving piece
    float swayReach() const;  // where the sway is heading
    float swingAngle() const;
    float swingRate() const;
    float swingReach() const;
    Vec2 releaseVelocity() const;
    float gravity() const;

    StackMode mode_ = StackMode::Tower;
    std::vector<StackBlock> blocks_;
    std::vector<CraneFloor> floors_;

    float position_ = 0.0f;  // tower: along the axis
    float direction_ = 1.0f;
    float phase_ = 0.0f;  // pendulum-style motion
    float pieceTime_ = 0.0f;
    // Running totals, so slow time changes their rate without making them jump.
    float breath_ = 0.0f;
    float tremor_ = 0.0f;
    float reach_ = 0.0f;  // crane: sway, eased towards swayReach()
    float time_ = 0.0f;

    int height_ = 0;
    int score_ = 0;
    int streak_ = 0;
    int perfects_ = 0;
    int bestStreak_ = 0;
    int zone_ = 0;
    Twist twist_ = Twist::None;
    Special special_ = Special::None;
    int charges_ = 1;
    int pips_ = 0;
    bool focus_ = false;
    int nets_ = 0;
    bool over_ = false;
    bool choosing_ = false;
    std::array<Blueprint, 3> offers_{};
    std::array<int, static_cast<int>(Blueprint::Count)> perks_{};

    int lives_ = kStartLives;
    float lean_ = 0.0f;
    bool falling_ = false;
    Vec2 fall_{};
    Vec2 velocity_{};
    float wind_ = 0.0f;
};
