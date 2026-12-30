#include "games/echo_runner/echo_runner_game.h"

#include <algorithm>
#include <cmath>

namespace {

constexpr float kJumpVelocity = 1180.0f;
constexpr float kDiveVelocity = -1800.0f;
constexpr float kGravity = 4200.0f;
constexpr float kForgiveness = 9.0f;  // hitbox inset
constexpr float kBaseSpeed = 660.0f;
constexpr float kMaxSpeed = 1260.0f;
constexpr float kSlideTime = 0.42f;  // a tap slides at least this long
constexpr float kNoFloor = -1000.0f;

using Kind = EchoObstacle::Kind;
using Type = EchoEvent::Type;

// One piece of a pattern. Times are in seconds of running, so patterns stay
// fair at every speed. `world` is 0 or 1 (swapped at random) or 2 for both.
enum class P : uint8_t { Wall, Hurdle, Beam, Saw, Glitch, Pit, Bridge, Platform, Shards, Arc };
struct Piece {
    P kind;
    float t;
    float len;  // duration, or the number of shards
    int8_t world;
    float h;  // platform height, or shard centre above the ground
};
struct Chunk {
    int8_t zone;  // first zone it appears in
    float span;
    int8_t count;
    Piece pieces[8];
};

constexpr int8_t A = 0, B = 1, N = 2;

constexpr Chunk kChunks[] = {
    // 0: one wall, with shards waiting on the safe side.
    {0, 0.35f, 2, {{P::Wall, 0.1f, 0, A, 0}, {P::Shards, 0.0f, 3, B, 40}}},
    // 1: hurdle with an arc of shards over it.
    {0, 0.35f, 2, {{P::Hurdle, 0.18f, 0, N, 0}, {P::Arc, 0.18f, 5, A, 0}}},
    // 2: a pair of walls.
    {0, 0.65f, 2, {{P::Wall, 0.0f, 0, A, 0}, {P::Wall, 0.6f, 0, B, 0}}},
    // 3: rhythm.
    {0, 1.5f, 4, {{P::Wall, 0.0f, 0, A, 0}, {P::Wall, 0.5f, 0, B, 0}, {P::Wall, 1.0f, 0, A, 0},
                  {P::Wall, 1.5f, 0, B, 0}}},
    // 4: double hurdle.
    {0, 0.75f, 2, {{P::Hurdle, 0.0f, 0, N, 0}, {P::Hurdle, 0.72f, 0, N, 0}}},
    // 5: wall, then hurdle.
    {0, 0.6f, 3, {{P::Wall, 0.0f, 0, A, 0}, {P::Hurdle, 0.55f, 0, N, 0}, {P::Shards, 0.2f, 2, B, 40}}},
    // 6: shards pull you one way, a wall the other.
    {0, 0.75f, 2, {{P::Shards, 0.0f, 5, A, 40}, {P::Wall, 0.68f, 0, A, 0}}},
    // 7: slide beam.
    {1, 0.45f, 2, {{P::Beam, 0.12f, 0.12f, N, 0}, {P::Shards, 0.05f, 3, A, 22}}},
    // 8: pit.
    {1, 0.55f, 2, {{P::Pit, 0.15f, 0.24f, N, 0}, {P::Arc, 0.27f, 4, B, 0}}},
    // 9: a bridge that exists in one world only.
    {1, 1.0f, 3, {{P::Pit, 0.1f, 0.8f, N, 0}, {P::Bridge, 0.06f, 0.88f, A, 0}, {P::Shards, 0.3f, 4, A, 40}}},
    // 10: swap bridges half way over.
    {1, 1.2f, 4, {{P::Pit, 0.1f, 0.96f, N, 0}, {P::Bridge, 0.06f, 0.58f, A, 0},
                  {P::Bridge, 0.46f, 0.64f, B, 0}, {P::Shards, 0.7f, 3, B, 40}}},
    // 11: under, then over.
    {1, 0.8f, 2, {{P::Beam, 0.0f, 0.12f, N, 0}, {P::Hurdle, 0.7f, 0, N, 0}}},
    // 12: a long crawl into a wall.
    {1, 1.0f, 3, {{P::Beam, 0.0f, 0.42f, N, 0}, {P::Shards, 0.05f, 4, A, 22}, {P::Wall, 0.85f, 0, B, 0}}},
    // 13: platform with treasure on top.
    {2, 1.2f, 3, {{P::Platform, 0.2f, 0.95f, A, 115}, {P::Shards, 0.42f, 5, A, 160},
                  {P::Hurdle, 0.9f, 0, N, 0}}},
    // 14: stairs to the high road.
    {2, 1.6f, 4, {{P::Platform, 0.2f, 0.6f, N, 110}, {P::Platform, 0.78f, 0.75f, A, 215},
                  {P::Shards, 0.9f, 5, A, 262}, {P::Wall, 1.55f, 0, B, 0}}},
    // 15: a rolling saw.
    {2, 0.6f, 2, {{P::Saw, 0.3f, 0, N, 0}, {P::Arc, 0.2f, 4, B, 0}}},
    // 16: saws in a row.
    {2, 1.1f, 2, {{P::Saw, 0.15f, 0, N, 0}, {P::Saw, 1.05f, 0, N, 0}}},
    // 17: a platform across a chasm.
    {2, 1.1f, 3, {{P::Platform, 0.05f, 0.85f, N, 105}, {P::Pit, 0.3f, 0.45f, N, 0},
                  {P::Shards, 0.35f, 4, B, 150}}},
    // 18: a wall that cannot make up its mind.
    {3, 0.5f, 1, {{P::Glitch, 0.25f, 0, A, 0}}},
    // 19: two of them.
    {3, 0.9f, 2, {{P::Glitch, 0.15f, 0, A, 0}, {P::Glitch, 0.85f, 0, B, 0}}},
    // 20: duck into a glitch.
    {3, 0.95f, 2, {{P::Beam, 0.0f, 0.12f, N, 0}, {P::Glitch, 0.8f, 0, A, 0}}},
    // 21: leap, then shift.
    {3, 0.8f, 3, {{P::Pit, 0.0f, 0.22f, N, 0}, {P::Wall, 0.66f, 0, A, 0}, {P::Arc, 0.11f, 4, A, 0}}},
    // 22: three bridges.
    {3, 1.6f, 4, {{P::Pit, 0.1f, 1.36f, N, 0}, {P::Bridge, 0.06f, 0.56f, A, 0},
                  {P::Bridge, 0.48f, 0.54f, B, 0}, {P::Bridge, 0.9f, 0.6f, A, 0}}},
    // 23: everything at once.
    {4, 1.9f, 4, {{P::Wall, 0.0f, 0, A, 0}, {P::Hurdle, 0.5f, 0, N, 0}, {P::Beam, 1.15f, 0.12f, N, 0},
                  {P::Wall, 1.75f, 0, B, 0}}},
    // 24: saw, wall, pit, wall.
    {4, 2.1f, 4, {{P::Saw, 0.1f, 0, N, 0}, {P::Wall, 0.62f, 0, A, 0}, {P::Pit, 1.15f, 0.22f, N, 0},
                  {P::Wall, 1.9f, 0, B, 0}}},
    // 25: the skyway: platforms of alternating worlds over the abyss.
    {4, 2.0f, 6, {{P::Platform, 0.1f, 0.62f, N, 110}, {P::Pit, 0.3f, 1.3f, N, 0},
                  {P::Platform, 0.62f, 0.55f, A, 110}, {P::Platform, 1.07f, 0.7f, B, 110},
                  {P::Shards, 0.75f, 3, A, 156}, {P::Shards, 1.35f, 3, B, 156}}},
};
constexpr int kChunkCount = static_cast<int>(sizeof(kChunks) / sizeof(kChunks[0]));

// The patterns that open each zone and teach what is new in it.
constexpr int kIntros[EchoRunnerGame::kZones][3] = {
    {0, 1, -1}, {7, 8, 9}, {13, 15, -1}, {18, -1, -1}, {25, -1, -1}};

struct Box {
    float x, y, w, h;
};
bool overlaps(const Box& a, const EchoObstacle& o, float inset = 0.0f) {
    return a.x < o.x + o.width - inset && a.x + a.w > o.x + inset && a.y < o.y + o.height - inset &&
           a.y + a.h > o.y + inset;
}

}  // namespace

int EchoRunnerGame::chunkCount() { return kChunkCount; }
int EchoRunnerGame::chunkZone(int id) { return kChunks[id].zone; }

void EchoRunnerGame::reset() {
    for (EchoObstacle& o : obstacles_) o.active = false;
    stats_ = {};
    echo_ = airborne_ = sliding_ = slideHeld_ = shield_ = false;
    autoSpawn_ = true;
    lift_ = velocity_ = jumpBuffer_ = coyote_ = slideTime_ = time_ = distance_ = 0.0f;
    nextSpawn_ = powerTimer_ = chainTime_ = meter_ = overdrive_ = grace_ = magnet_ = twin_ = 0.0f;
    speed_ = kBaseSpeed;
    zone_ = spawnZone_ = introStep_ = chain_ = bonus_ = 0;
    lastChunk_ = -1;
    mult_ = 1;
    hinted_ = 0;
}

void EchoRunnerGame::debugStart(float seconds) {
    reset();
    time_ = seconds;
    speed_ = std::min(kBaseSpeed + time_ * 5.5f, kMaxSpeed);
    autoSpawn_ = false;
}

void EchoRunnerGame::setEcho(bool echo) {
    if (echo == echo_) return;
    const int old = echo_ ? 1 : 0;
    echo_ = echo;
    if (overdrive_ > 0.0f) return;
    // A wall left behind at the last moment counts as a close shift.
    for (EchoObstacle& o : obstacles_) {
        if (!o.active || o.done || (o.kind != Kind::Wall && o.kind != Kind::Glitch)) continue;
        const float gap = o.x - (kRunnerX + kRunnerSize - kForgiveness);
        if (o.world == old && gap < speed() * 0.13f && gap > -12.0f) o.grazed = true;
    }
}

void EchoRunnerGame::jump() {
    if (airborne_ && coyote_ <= 0.0f) {
        jumpBuffer_ = 0.13f;  // remembered until landing
        return;
    }
    airborne_ = true;
    sliding_ = false;
    slideTime_ = 0.0f;
    coyote_ = 0.0f;
    velocity_ = kJumpVelocity;
    ++stats_.jumps;
}

void EchoRunnerGame::setSlide(bool held) {
    if (held && !slideHeld_) {
        if (airborne_) velocity_ = std::min(velocity_, kDiveVelocity);
        slideTime_ = kSlideTime;
    }
    slideHeld_ = held;
}

EchoObstacle* EchoRunnerGame::add(Kind kind, int world, float x, float y, float w, float h) {
    for (EchoObstacle& o : obstacles_) {
        if (o.active) continue;
        o = {};
        o.kind = kind;
        o.world = static_cast<uint8_t>(world);
        o.x = x;
        o.y = y;
        o.width = w;
        o.height = h;
        o.active = true;
        return &o;
    }
    return nullptr;
}

float EchoRunnerGame::spawnChunk(int id, bool flip, float x0) {
    const Chunk& chunk = kChunks[id];
    const float s = speed_;
    for (int i = 0; i < chunk.count; ++i) {
        const Piece& p = chunk.pieces[i];
        const int world = p.world == N ? N : p.world ^ (flip ? 1 : 0);
        const float x = x0 + p.t * s;
        EchoObstacle* o = nullptr;
        EchoObstacle::Hint hint = EchoObstacle::Hint::None;
        switch (p.kind) {
            case P::Wall:
                o = add(Kind::Wall, world, x, kGround - kWallHeight, 52.0f, kWallHeight);
                hint = EchoObstacle::Hint::Shift;
                break;
            case P::Glitch:
                o = add(Kind::Glitch, world, x, kGround - kWallHeight, 56.0f, kWallHeight);
                if (o) o->finalWorld = static_cast<uint8_t>(world);
                hint = EchoObstacle::Hint::Glitch;
                break;
            case P::Hurdle:
                o = add(Kind::Hurdle, N, x, kGround - 62.0f, 58.0f, 62.0f);
                hint = EchoObstacle::Hint::Jump;
                break;
            case P::Saw:
                // It rolls towards the runner, so it starts further out.
                o = add(Kind::Saw, N, x, kGround - 70.0f, 70.0f, 70.0f);
                if (o) {
                    o->vx = 220.0f;
                    o->x += (o->x - kRunnerX) * o->vx / s;
                }
                hint = EchoObstacle::Hint::Jump;
                break;
            case P::Beam:
                o = add(Kind::Beam, N, x, kGround - 340.0f, std::max(44.0f, p.len * s), 290.0f);
                hint = EchoObstacle::Hint::Slide;
                break;
            case P::Pit:
                o = add(Kind::Pit, N, x, kGround, p.len * s, 320.0f);
                hint = EchoObstacle::Hint::Jump;
                break;
            case P::Bridge:
                o = add(Kind::Bridge, world, x, kGround, p.len * s, 26.0f);
                hint = EchoObstacle::Hint::Bridge;
                break;
            case P::Platform:
                o = add(Kind::Platform, world, x, kGround - p.h, p.len * s, 24.0f);
                hint = EchoObstacle::Hint::Platform;
                break;
            case P::Shards:
                for (int k = 0; k < static_cast<int>(p.len); ++k) {
                    add(Kind::Shard, world, x + k * 0.09f * s, kGround - p.h - 22.0f, 36.0f, 44.0f);
                }
                break;
            case P::Arc: {
                // Along the path of a jump centred on `t`.
                const int n = static_cast<int>(p.len);
                const float air = 2.0f * kJumpVelocity / kGravity;
                for (int k = 0; k < n; ++k) {
                    const float u = (k + 0.5f) / n;
                    const float height = 4.0f * u * (1.0f - u) * 165.0f + 34.0f;
                    add(Kind::Shard, world, x + (u - 0.5f) * air * 0.92f * s + 8.0f,
                        kGround - height - 22.0f, 36.0f, 44.0f);
                }
                break;
            }
        }
        const int bit = 1 << static_cast<int>(hint);
        // The bridge and the wall teach more than the pit under them.
        if (o && autoSpawn_ && hint != EchoObstacle::Hint::None && !(hinted_ & bit)) {
            hinted_ |= static_cast<uint8_t>(bit);
            o->hint = hint;
        }
    }
    return chunk.span;
}

void EchoRunnerGame::spawnAhead(Rng& rng) {
    const float x = kSpawnX - (distance_ - nextSpawn_);
    const int arrival = static_cast<int>((distance_ + x - kRunnerX) / kMetre / kZoneMetres);
    const float difficulty = saturate(time_ / 150.0f);
    float lead = 0.0f;
    if (arrival != spawnZone_) {
        // A breather at the border, with a trail of shards through the gate.
        spawnZone_ = arrival;
        introStep_ = 0;
        const int world = rng.chance(0.5f) ? 1 : 0;
        for (int k = 0; k < 6; ++k) {
            add(Kind::Shard, world, x + (0.35f + k * 0.1f) * speed_, kGround - 62.0f, 36.0f, 44.0f);
        }
        lead = 1.2f;
    }

    const int zone = spawnZone_ % kZones;
    int id = -1;
    bool flip = rng.chance(0.5f);
    if (spawnZone_ < kZones && introStep_ < 3 && kIntros[zone][introStep_] >= 0) {
        id = kIntros[zone][introStep_++];
        if (spawnZone_ == 0 && introStep_ == 1) flip = false;  // first wall: hold OK
    } else {
        // Patterns of the current zone come up three times as often.
        int total = 0;
        const int reached = spawnZone_ >= kZones ? kZones - 1 : zone;
        const auto weight = [&](int i) {
            if (i == lastChunk_ || kChunks[i].zone > reached) return 0;
            return kChunks[i].zone == zone ? 3 : 1;
        };
        for (int i = 0; i < kChunkCount; ++i) total += weight(i);
        int pick = rng.below(total);
        for (int i = 0; i < kChunkCount && id < 0; ++i) {
            pick -= weight(i);
            if (pick < 0) id = i;
        }
    }
    lastChunk_ = id;
    const float span = spawnChunk(id, flip, x + lead * speed_);

    float gap = lerp(0.66f, 0.42f, difficulty);
    if (powerTimer_ > 16.0f && overdrive_ <= 0.0f) {
        powerTimer_ = rng.range(-4.0f, 2.0f);
        gap += 0.5f;
        const float px = x + (lead + span + gap * 0.62f) * speed_;
        if (EchoObstacle* o = add(Kind::Power, N, px, kGround - 112.0f, 60.0f, 60.0f)) {
            o->power = static_cast<EchoObstacle::Power>(rng.below(3));
            if (o->power == EchoObstacle::Power::Shield && shield_) o->power = EchoObstacle::Power::Twin;
        }
    }
    nextSpawn_ += (lead + span + gap) * speed_;
}

// Height of the floor under the runner: the ground, a platform or nothing.
float EchoRunnerGame::supportHeight(float previousLift) const {
    const float centre = kRunnerX + kRunnerSize * 0.5f;
    const bool ghost = overdrive_ > 0.0f || grace_ > 0.0f;
    float floor = 0.0f;
    bool bridged = false;
    float platform = kNoFloor;
    for (const EchoObstacle& o : obstacles_) {
        if (!o.active) continue;
        if (o.kind == Kind::Pit) {
            if (!ghost && centre > o.x && centre < o.x + o.width) floor = kNoFloor;
        } else if (o.kind == Kind::Bridge) {
            if (solid(o) && centre > o.x && centre < o.x + o.width) bridged = true;
        } else if (o.kind == Kind::Platform && solid(o)) {
            const float height = kGround - o.y;
            if (kRunnerX + kRunnerSize - 12.0f > o.x && kRunnerX + 12.0f < o.x + o.width &&
                previousLift >= height - 8.0f) {
                platform = std::max(platform, height);
            }
        }
    }
    if (bridged) floor = 0.0f;
    return std::max(floor, platform);
}

void EchoRunnerGame::move(float dt, EchoEvents& events) {
    if (!airborne_) {
        const float floor = supportHeight(lift_);
        if (floor < lift_ - 0.5f) {
            airborne_ = true;  // ran off an edge, or shifted out from on top of one
            sliding_ = false;
            velocity_ = 0.0f;
            coyote_ = 0.09f;
        } else {
            lift_ = floor;
        }
    }
    if (airborne_) {
        jumpBuffer_ = std::max(0.0f, jumpBuffer_ - dt);
        coyote_ = std::max(0.0f, coyote_ - dt);
        const float previous = lift_;
        velocity_ -= kGravity * dt;
        lift_ += velocity_ * dt;
        const float floor = supportHeight(previous);
        // Catching the far edge of a pit a little low still counts.
        if (velocity_ <= 0.0f && floor > kNoFloor && lift_ <= floor && previous >= floor - 26.0f) {
            lift_ = floor;
            airborne_ = false;
            coyote_ = 0.0f;
            events.add(Type::Landed, {kRunnerX + 36.0f, kGround - floor});
            if (jumpBuffer_ > 0.0f) {
                jumpBuffer_ = 0.0f;
                jump();
                events.add(Type::Jumped, {kRunnerX + 36.0f, kGround - floor});
            }
        }
    }
    slideTime_ = std::max(0.0f, slideTime_ - dt);
    bool wantSlide = !airborne_ && (slideHeld_ || slideTime_ > 0.0f);
    if (sliding_ && !wantSlide && !airborne_) {
        // No standing up into a beam.
        const Box standing{kRunnerX, kGround - lift_ - kRunnerSize, kRunnerSize + 14.0f, kRunnerSize};
        for (const EchoObstacle& o : obstacles_) {
            if (o.active && o.kind == Kind::Beam && overlaps(standing, o)) wantSlide = true;
        }
    }
    if (wantSlide && !sliding_) events.add(Type::Slid, {kRunnerX, kGround - lift_});
    sliding_ = wantSlide;
}

void EchoRunnerGame::addChain() {
    ++chain_;
    chainTime_ = kChainSeconds;
    mult_ = 1 + std::min(chain_ / 6, kMaxMult - 1);
    stats_.bestMult = std::max(stats_.bestMult, mult_);
}

void EchoRunnerGame::collectShard(EchoObstacle& o, EchoEvents& events) {
    o.active = false;
    ++stats_.shards;
    addChain();
    const int points = 5 * mult_ * (twin_ > 0.0f ? 2 : 1);
    bonus_ += points;
    if (overdrive_ <= 0.0f) meter_ = std::min(1.0f, meter_ + 0.036f);
    events.add(Type::Shard, {o.x + o.width * 0.5f, o.y + o.height * 0.5f}, points, o.world);
}

void EchoRunnerGame::smash(EchoObstacle& o, EchoEvents& events) {
    o.active = false;
    ++stats_.smashes;
    const int points = 20 * mult_;
    bonus_ += points;
    const float y = o.kind == Kind::Beam ? o.y + o.height - 40.0f : o.y + o.height * 0.5f;
    events.add(Type::Smashed, {std::max(o.x, kRunnerX + kRunnerSize), y}, points, o.world);
}

bool EchoRunnerGame::hurt(EchoEvents& events, Vec2 at) {
    if (shield_) {
        shield_ = false;
        grace_ = 1.3f;
        events.add(Type::ShieldBroke, at);
        return false;
    }
    events.add(Type::Crashed, at, 0, echo_ ? 1 : 0);
    return true;
}

void EchoRunnerGame::collide(float dt, bool invincible, EchoEvents& events) {
    const float feet = kGround - lift_;
    const float height = sliding_ ? kSlideHeight : kRunnerSize;
    const Box body{kRunnerX + kForgiveness, feet - height + kForgiveness - 2.0f,
                   kRunnerSize - 2.0f * kForgiveness, height - 2.0f * kForgiveness + 2.0f};
    const Box grab{kRunnerX - 8.0f, feet - height - 8.0f, kRunnerSize + 16.0f, height + 14.0f};
    const Vec2 centre{kRunnerX + kRunnerSize * 0.5f, feet - height * 0.5f};
    const float step = speed() * dt;

    // Fallen into a pit, or against its far side.
    const float floor = supportHeight(lift_);
    if (lift_ < -170.0f || (lift_ < -26.0f && floor >= 0.0f)) {
        if (invincible || grace_ > 0.0f || overdrive_ > 0.0f || shield_) {
            if (!invincible && grace_ <= 0.0f && overdrive_ <= 0.0f) hurt(events, centre);
            lift_ = std::max(lift_, -20.0f);
            velocity_ = 1500.0f;  // thrown clear
            airborne_ = true;
            grace_ = std::max(grace_, 1.0f);
        } else {
            events.add(Type::Crashed, centre, 0, echo_ ? 1 : 0);
            return;
        }
    }

    for (EchoObstacle& o : obstacles_) {
        if (!o.active) continue;
        switch (o.kind) {
            case Kind::Shard: {
                if (magnet_ > 0.0f) {
                    const Vec2 to{centre.x - (o.x + o.width * 0.5f), centre.y - (o.y + o.height * 0.5f)};
                    if (to.x > -360.0f && to.x < 60.0f && std::fabs(to.y) < 320.0f) {
                        const float pull = 1.0f - std::exp(-12.0f * dt);
                        o.x += to.x * pull;
                        o.y += to.y * pull;
                        o.world = EchoObstacle::kBoth;  // drawn into this world
                    }
                }
                if ((solid(o) || twin_ > 0.0f) && overlaps(grab, o)) collectShard(o, events);
                break;
            }
            case Kind::Power:
                if (overlaps(grab, o)) {
                    o.active = false;
                    ++stats_.powers;
                    if (o.power == EchoObstacle::Power::Shield) shield_ = true;
                    if (o.power == EchoObstacle::Power::Magnet) magnet_ = kMagnetSeconds;
                    if (o.power == EchoObstacle::Power::Twin) twin_ = kTwinSeconds;
                    events.add(Type::Power, {o.x + 30.0f, o.y + 30.0f}, static_cast<int>(o.power));
                }
                break;
            case Kind::Wall:
            case Kind::Glitch:
            case Kind::Hurdle:
            case Kind::Beam:
            case Kind::Saw: {
                const float inset = o.kind == Kind::Saw ? 12.0f : 0.0f;
                if (!invincible && solid(o) && overlaps(body, o, inset)) {
                    if (overdrive_ > 0.0f) {
                        smash(o, events);
                        break;
                    }
                    if (grace_ > 0.0f) break;
                    if (hurt(events, centre)) return;
                    smash(o, events);
                    break;
                }
                if (!o.done && o.x + o.width < body.x) {
                    o.done = true;
                    if (o.grazed) {
                        ++stats_.closes;
                        addChain();
                        const int points = 25 * mult_;
                        bonus_ += points;
                        if (overdrive_ <= 0.0f) meter_ = std::min(1.0f, meter_ + 0.13f);
                        events.add(Type::Close, {centre.x, centre.y - 80.0f}, points);
                    }
                }
                break;
            }
            default:
                break;
        }
        if (o.active && o.x + o.width < -720.0f - step) o.active = false;
    }
}

EchoEvents EchoRunnerGame::update(float dt, Rng& rng, bool invincible) {
    EchoEvents events;
    time_ += dt;
    powerTimer_ += dt;
    speed_ = std::min(kBaseSpeed + time_ * 5.5f, kMaxSpeed);
    grace_ = std::max(0.0f, grace_ - dt);
    magnet_ = std::max(0.0f, magnet_ - dt);
    twin_ = std::max(0.0f, twin_ - dt);
    chainTime_ = std::max(0.0f, chainTime_ - dt);
    if (chainTime_ <= 0.0f) {
        chain_ = 0;
        mult_ = 1;
    }
    if (overdrive_ > 0.0f) {
        overdrive_ -= dt;
        meter_ = saturate(overdrive_ / kOverdriveSeconds);
        if (overdrive_ <= 0.0f) {
            overdrive_ = meter_ = 0.0f;
            grace_ = 1.2f;
            events.add(Type::OverdriveEnd);
        }
    } else if (meter_ >= 1.0f) {
        overdrive_ = kOverdriveSeconds;
        ++stats_.overdrives;
        events.add(Type::Overdrive, {kRunnerX + 36.0f, kGround - lift_ - 36.0f});
    }

    const float step = speed() * dt;
    distance_ += step;
    const int zone = static_cast<int>(distance_ / kMetre / kZoneMetres);
    if (zone != zone_) {
        zone_ = zone;
        bonus_ += 100 * std::min(zone, 10);
        events.add(Type::Zone, {}, zone);
    }
    if (autoSpawn_ && distance_ >= nextSpawn_) spawnAhead(rng);

    const float lock = speed_ * 0.55f;
    for (EchoObstacle& o : obstacles_) {
        if (!o.active) continue;
        o.x -= step + o.vx * dt;
        if (o.kind == Kind::Glitch) {
            const float away = o.x - kRunnerX;
            // Flickers between worlds until it is close, then settles.
            o.world = away > lock && (static_cast<int>((away - lock) / (speed_ * 0.17f)) & 1)
                          ? static_cast<uint8_t>(o.finalWorld ^ 1)
                          : o.finalWorld;
        }
    }

    move(dt, events);
    collide(dt, invincible, events);
    return events;
}
