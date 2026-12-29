#include "games/jelly_jar/jelly_jar_game.h"

#include <algorithm>
#include <cmath>

namespace {

constexpr float kGravity = 2600.0f;
constexpr float kMaxSpeed = 2200.0f;
constexpr float kSubstepRate = 360.0f;  // physics steps per second
constexpr float kMaxPush = 3.0f;        // overlap resolved per substep, so nothing explodes
constexpr float kFriction = 0.05f;
constexpr float kTouchSlop = 1.5f;      // jellies this close count as touching
constexpr float kMaxRise = 420.0f;      // contacts never fling a jelly up faster than this
constexpr float kShakeRise = 1380.0f;   // the same while a shake is throwing them
constexpr float kSky = 250.0f;          // room between the danger line and the top of the screen

constexpr float kRadii[JellyJarGame::kTiers] = {28.0f,  37.0f,  49.0f,  59.0f,  73.0f, 86.0f,
                                                99.0f, 113.0f, 128.0f, 145.0f, 165.0f};

}  // namespace

float JellyJarGame::tierRadius(int tier) { return kRadii[std::max(0, std::min(tier, kTiers - 1))]; }

int JellyJarGame::tierPoints(int tier) { return tier * (tier + 1) * 5; }

void JellyJarGame::reset(Rng& rng) {
    for (Jelly& j : jellies_) j.alive = false;
    used_ = score_ = chain_ = bestChain_ = biggest_ = charge_ = 0;
    chainTime_ = cooldown_ = grace_ = 0.0f;
    heat_ = jam_ = 0.0f;
    over_ = false;
    current_ = 0;
    next_ = dealTier(rng);
}

int JellyJarGame::dealTier(Rng& rng) const {
    // Bigger sizes join the deal once the jar has produced something larger.
    static constexpr int kWeights[kDropTiers] = {30, 28, 20, 14, 8};
    const int top = std::max(2, std::min(kDropTiers - 1, biggest_ - 1));
    int total = 0;
    for (int i = 0; i <= top; ++i) total += kWeights[i];
    int pick = rng.below(total);
    for (int i = 0; i < top; ++i) {
        pick -= kWeights[i];
        if (pick < 0) return i;
    }
    return top;
}

int JellyJarGame::freeSlot() const {
    for (int i = 0; i < kCapacity; ++i) {
        if (!jellies_[i].alive) return i;
    }
    return -1;
}

int JellyJarGame::count() const {
    int alive = 0;
    for (int i = 0; i < used_; ++i) alive += jellies_[i].alive ? 1 : 0;
    return alive;
}

float JellyJarGame::clampX(float x, float radius) { return clampf(x, radius, kWidth - radius); }

bool JellyJarGame::drop(float x, Rng& rng) {
    if (!ready()) return false;
    const int slot = freeSlot();
    if (slot < 0) return false;

    Jelly& j = jellies_[slot];
    j = Jelly{};
    j.tier = current_;
    j.radius = tierRadius(current_);
    // A hair of randomness, so a column of jellies does not balance for ever.
    j.position = {clampX(x + rng.range(-0.6f, 0.6f), j.radius), kDropY};
    j.velocity = {0.0f, 260.0f};
    j.alive = true;
    used_ = std::max(used_, slot + 1);

    chain_ = 0;  // whatever merges now is this drop's doing
    chainTime_ = 0.0f;

    biggest_ = std::max(biggest_, current_);
    current_ = next_;
    next_ = dealTier(rng);
    cooldown_ = kDropDelay;
    return true;
}

bool JellyJarGame::rush() {
    if (over_) return false;
    if (jam_ <= 0.0f) {
        heat_ += 1.0f;
        if (heat_ < kRushLimit) return false;
        heat_ = 0.0f;
    }
    jam_ = kJamTime;  // tapping on keeps it jammed
    return true;
}

void JellyJarGame::swap() {
    if (!over_) std::swap(current_, next_);
}

bool JellyJarGame::shake(Rng& rng) {
    if (over_ || charge_ < kShakeCost) return false;
    charge_ = 0;
    grace_ = 1.6f;
    for (int i = 0; i < used_; ++i) {
        Jelly& j = jellies_[i];
        if (!j.alive) continue;
        const float heft = 1.0f - 0.04f * j.tier;  // big ones move a little less
        j.velocity = j.velocity +
                     Vec2{rng.range(-780.0f, 780.0f) * heft, -rng.range(780.0f, 1380.0f) * heft};
        j.wobble = 0.16f;
        j.wobbleTime = 0.0f;
        j.overTime = 0.0f;
    }
    return true;
}

float JellyJarGame::landingY(float x, float radius, int* partner) const {
    if (partner) *partner = -1;
    // The floor, or the rounded corner when the jelly is small enough to reach into it.
    float y = kHeight - radius;
    const float reach = kCorner - radius;
    const float edge = std::min(x, kWidth - x);
    if (reach > 0.0f && edge < kCorner) {
        const float dx = kCorner - edge;
        y = std::min(y, kHeight - kCorner + std::sqrt(std::max(0.0f, reach * reach - dx * dx)));
    }
    for (int i = 0; i < used_; ++i) {
        const Jelly& j = jellies_[i];
        if (!j.alive) continue;
        const float dx = x - j.position.x;
        const float sum = radius + j.radius;
        if (std::fabs(dx) >= sum) continue;
        const float contact = j.position.y - std::sqrt(sum * sum - dx * dx);
        if (contact < y && j.position.y > kDropY) {
            y = contact;
            if (partner) *partner = i;
        }
    }
    return y;
}

float JellyJarGame::danger() const {
    float worst = 0.0f;
    for (int i = 0; i < used_; ++i) {
        if (jellies_[i].alive) worst = std::max(worst, jellies_[i].overTime);
    }
    return saturate(worst / kOverLimit);
}

void JellyJarGame::contain(Jelly& j) const {
    const float r = j.radius;
    Vec2& p = j.position;
    bool hit = false;

    if (p.x < r) { p.x = r; hit = true; }
    if (p.x > kWidth - r) { p.x = kWidth - r; hit = true; }
    if (p.y > kHeight - r) {
        p.y = kHeight - r;
        p.x -= (p.x - j.previous.x) * kFriction * 0.5f;
        hit = true;
    }
    // Rounded bottom corners.
    const float reach = kCorner - r;
    if (reach > 0.0f && p.y > kHeight - kCorner) {
        const float centerX = p.x < kCorner ? kCorner : p.x > kWidth - kCorner ? kWidth - kCorner : p.x;
        const Vec2 d = p - Vec2{centerX, kHeight - kCorner};
        const float len = length(d);
        if (len > reach) {
            p = Vec2{centerX, kHeight - kCorner} + d * (reach / len);
            hit = true;
        }
    }
    if (hit) j.touching = true;
}

void JellyJarGame::solvePair(Jelly& a, Jelly& b) const {
    const Vec2 delta = b.position - a.position;
    const float sum = a.radius + b.radius;
    const float distance2 = dot(delta, delta);
    if (distance2 >= sum * sum) return;

    const float distance = std::sqrt(distance2);
    const Vec2 normal = distance > 1e-4f ? delta * (1.0f / distance) : Vec2{0.0f, -1.0f};
    const float push = std::min(sum - distance, kMaxPush);

    // Mass grows with area: a big jelly barely notices a small one.
    const float massA = a.radius * a.radius;
    const float massB = b.radius * b.radius;
    const float shareA = massB / (massA + massB);
    const float shareB = 1.0f - shareA;

    a.position = a.position - normal * (push * shareA);
    b.position = b.position + normal * (push * shareB);

    // Friction opposes sliding along the contact.
    const Vec2 slide = (b.position - b.previous) - (a.position - a.previous);
    const Vec2 tangent = slide - normal * dot(slide, normal);
    a.position = a.position + tangent * (kFriction * shareA);
    b.position = b.position - tangent * (kFriction * shareB);

    a.touching = b.touching = true;
}

void JellyJarGame::merge(int a, int b, JellyEvents& events) {
    Jelly& first = jellies_[a];
    Jelly& second = jellies_[b];
    const int tier = first.tier + 1;
    const Vec2 at = (first.position + second.position) * 0.5f;

    chain_ = chainTime_ > 0.0f ? chain_ + 1 : 1;
    chainTime_ = kChainWindow;
    bestChain_ = std::max(bestChain_, chain_);
    const int multiplier = chainMultiplier(chain_);
    const int points = (tier < kTiers ? tierPoints(tier) : kPopBonus) * multiplier;
    score_ += points;
    charge_ = std::min(kShakeCost, charge_ + tier);

    if (events.mergeCount < JellyEvents::kMaxMerges) {
        events.merges[events.mergeCount++] = {at, tier, points, chain_};
    }

    second.alive = false;
    if (tier >= kTiers) {  // two of the largest clear each other away
        first.alive = false;
        charge_ = kShakeCost;
        return;
    }

    biggest_ = std::max(biggest_, tier);
    const Vec2 velocity = (first.velocity + second.velocity) * 0.25f;
    const float radius = first.radius;
    first = Jelly{};
    first.tier = tier;
    first.radius = radius;  // grows into its new size over the next few frames
    first.position = at;
    first.previous = at;
    first.velocity = velocity + Vec2{0.0f, -90.0f};
    first.age = 0.5f;
    first.wobble = 0.22f;
    first.alive = true;
}

void JellyJarGame::substep(float h, JellyEvents& events) {
    for (int i = 0; i < used_; ++i) {
        Jelly& j = jellies_[i];
        if (!j.alive) continue;
        const float target = tierRadius(j.tier);
        if (j.radius < target) j.radius = std::min(target, j.radius + 140.0f * h);

        j.velocity.y += kGravity * h;
        const float speed2 = dot(j.velocity, j.velocity);
        if (speed2 > kMaxSpeed * kMaxSpeed) j.velocity = j.velocity * (kMaxSpeed / std::sqrt(speed2));
        j.previous = j.position;
        j.position = j.position + j.velocity * h;
        j.touching = false;
    }

    // Equal sizes that touch are remembered and fused once the solver is done.
    int pairs[JellyEvents::kMaxMerges][2];
    int pairCount = 0;
    bool taken[kCapacity] = {};

    for (int i = 0; i < used_; ++i) {
        Jelly& a = jellies_[i];
        if (!a.alive) continue;
        for (int k = i + 1; k < used_; ++k) {
            Jelly& b = jellies_[k];
            if (!b.alive) continue;
            const float sum = a.radius + b.radius + kTouchSlop;
            const float dx = b.position.x - a.position.x;
            const float dy = b.position.y - a.position.y;
            if (dx * dx + dy * dy >= sum * sum) continue;
            if (a.tier == b.tier && !taken[i] && !taken[k] && pairCount < JellyEvents::kMaxMerges) {
                taken[i] = taken[k] = true;
                pairs[pairCount][0] = i;
                pairs[pairCount][1] = k;
                ++pairCount;
            }
            solvePair(a, b);
        }
    }

    for (int i = 0; i < used_; ++i) {
        Jelly& j = jellies_[i];
        if (!j.alive) continue;
        contain(j);
        Vec2 solved = (j.position - j.previous) * (1.0f / h);
        // Pushing two overlapping jellies apart must not fling them: a merge that
        // swells into its neighbours would otherwise launch them up the jar.
        // A shake is allowed to throw them much higher, but never off the screen.
        const float room = std::max(0.0f, j.position.y - j.radius + kSky);
        const float rise = grace_ > 0.0f ? std::min(kShakeRise, std::sqrt(2.0f * kGravity * room)) : kMaxRise;
        solved.y = std::max(solved.y, -rise);
        // How much speed the contacts took away: a hard stop squashes the jelly.
        const float impact = j.velocity.y - solved.y;
        if (impact > 420.0f) {
            const float strength = saturate((impact - 420.0f) / 1200.0f);
            if (0.07f + strength * 0.13f > j.wobble) {
                j.wobble = 0.07f + strength * 0.13f;
                j.wobbleTime = 0.0f;
                events.thud = std::max(events.thud, strength + 0.05f);
            }
        }
        j.velocity = solved * (1.0f - 0.5f * h);
        // Settle: without this a deep pile creeps and jitters.
        if (j.touching && dot(j.velocity, j.velocity) < 14.0f * 14.0f) j.velocity = j.velocity * 0.8f;
    }

    for (int p = 0; p < pairCount; ++p) merge(pairs[p][0], pairs[p][1], events);
}

JellyEvents JellyJarGame::update(float dt) {
    JellyEvents events;
    if (over_ || dt <= 0.0f) return events;

    const int steps = std::max(1, std::min(20, static_cast<int>(std::ceil(dt * kSubstepRate - 0.01f))));
    const float h = dt / steps;
    for (int s = 0; s < steps; ++s) substep(h, events);

    cooldown_ = std::max(0.0f, cooldown_ - dt);
    chainTime_ = std::max(0.0f, chainTime_ - dt);
    grace_ = std::max(0.0f, grace_ - dt);
    heat_ = std::max(0.0f, heat_ - dt);
    jam_ = std::max(0.0f, jam_ - dt);

    for (int i = 0; i < used_; ++i) {
        Jelly& j = jellies_[i];
        if (!j.alive) continue;
        j.age += dt;
        j.wobbleTime += dt;
        j.wobble *= std::exp(-5.0f * dt);

        const bool over = j.age > 1.0f && grace_ <= 0.0f && j.position.y - j.radius < 0.0f;
        j.overTime = over ? j.overTime + dt : std::max(0.0f, j.overTime - dt * 2.0f);
        if (j.overTime >= kOverLimit) over_ = events.full = true;
    }
    while (used_ > 0 && !jellies_[used_ - 1].alive) --used_;
    return events;
}
