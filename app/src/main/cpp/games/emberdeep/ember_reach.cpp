#include "games/emberdeep/ember_reach.h"

#include <algorithm>
#include <cmath>

#include "games/emberdeep/ember_physics.h"

namespace {

// std::floor is a library call on 32-bit ARM, and flights floor constantly.
int floorInt(float v) {
    const int i = static_cast<int>(v);
    return i - (v < static_cast<float>(i));
}
constexpr uint32_t bit(Tile t) { return 1u << static_cast<int>(t); }
bool solid(Tile t) { return (bit(Tile::Rock) | bit(Tile::Bounce) | bit(Tile::Cracked)) & bit(t); }

// A changed tile makes set() look again at the nodes this far around it.
constexpr int kAside = 11, kAbove = 34, kBelow = 9;

}  // namespace

Reach::Reach()
    : tiles(kW * kH, Tile::Rock),
      cache_(kW * kH),
      known_(kW * kH, 0),
      links_(kW * kH),
      read_(kW * kH),
      stale_(kW * kH, 0),
      listed_(kW * kH, 0) {}

void Reach::countCrowd() {
    crowd_.assign(kW * kH, 0);
    for (int y = 0; y < kH; ++y) {
        for (int x = 0; x < kW; ++x) {
            uint8_t count = 0;
            for (int j = y - 2; j <= y + 2; ++j) {
                for (int i = x - 1; i <= x + 1; ++i) count += at(i, j) != Tile::Air;
            }
            crowd_[y * kW + x] = count;
        }
    }
}

void Reach::set(int x, int y, Tile tile) {
    if (x < 0 || y < 0 || x >= kW || y >= kH || tiles[y * kW + x] == tile) return;
    const int change = (tile != Tile::Air) - (tiles[y * kW + x] != Tile::Air);
    tiles[y * kW + x] = tile;
    if (!crowd_.empty() && change != 0) {
        for (int j = std::max(0, y - 2); j <= std::min(kH - 1, y + 2); ++j) {
            for (int i = std::max(0, x - 1); i <= std::min(kW - 1, x + 1); ++i) crowd_[j * kW + i] += change;
        }
    }
    // Jumps reach a few tiles sideways; a fall can start far above. Of the
    // nodes near by, only those that read this tile can come out differently.
    const int j0 = std::max(0, y - kAbove), j1 = std::min(kH - 1, y + kBelow);
    const int i0 = std::max(0, x - kAside), i1 = std::min(kW - 1, x + kAside);
    for (int j = j0; j <= j1; ++j) {
        for (int i = i0; i <= i1; ++i) {
            const int n = j * kW + i;
            if (known_[n] && (stale_[n] || read_[n].holds(x, y))) known_[n] = 0;
        }
    }
    // A few long flights read tiles farther off than that. Their nodes are kept
    // for now, and worked out again at the next change near them.
    for (int n : far_) {
        const int i = n % kW, j = n / kW;
        if (known_[n] && (i < i0 || i > i1 || j < j0 || j > j1) && read_[n].holds(x, y)) stale_[n] = 1;
    }
}

void Reach::link(int a, int b) {
    links_[a].push_back(b);
    links_[b].push_back(a);
    known_[a] = known_[b] = 0;
}

bool Reach::stands(int x, int y) const {
    const Tile feet = at(x, y), head = at(x, y - 1);
    if (solid(feet) || solid(head) || feet == Tile::Spikes) return false;
    if (feet == Tile::Water) return true;  // swimming
    const Tile under = at(x, y + 1);
    return solid(under) || under == Tile::Platform;
}

// The node under a hero who has come to rest at `x`, `y` (feet).
int Reach::settle(float x, float y) const {
    const int row = floorInt(y - 0.01f);
    for (float dx : {0.0f, -0.34f, 0.34f}) {
        const int column = floorInt(x + dx);
        if (column >= 0 && column < kW && row > 0 && row < kH && stands(column, row)) return row * kW + column;
    }
    return -1;
}

void Reach::fly(Flight& f, int dir, float after, float until, float pause) {
    // One step is one frame of the game's, which takes a slower frame in pieces
    // of this size. The three rates are the game's easing over one step.
    constexpr float kStep = 1.0f / 60.0f, half = phys::kHeroWidth * 0.5f, tall = phys::kHeroHeight;
    constexpr float kEps = 0.001f;
    constexpr float kTurn = 0.3069f;   // 1 - exp(-22 * kStep), running in the air or water
    constexpr float kKick = 0.3935f;   // 1 - exp(-30 * kStep), running off the ground
    constexpr float kDraw = 0.1335f;   // 1 - exp(-8.6 * kStep), a draught taking hold
    if (f.end != kAloft) return;
    float x = f.x, y = f.y, vx = f.vx, vy = f.vy, t = f.t, dropping = f.dropping, took = f.took;
    float top = y, bottom = y;
    int step = f.step, end = -1;  // -1 if the steps run out
    // Running never turns back, so the two ends bound everywhere in between.
    left_ = std::min(left_, x);
    right_ = std::max(right_, x);
    for (; step < 180; ++step, t += kStep) {
        if (t >= pause) {
            end = kAloft;
            break;
        }
        took = t;
        const float want = t >= after && t < until ? dir * phys::kRunSpeed : 0.0f;
        const int cx = static_cast<int>(x), cy = static_cast<int>(y - tall * 0.5f);
        // Open air all round: the same movement as below, with nothing to meet.
        if (!f.off && static_cast<unsigned>(cx) < kW && static_cast<unsigned>(cy) < kH && crowd_[cy * kW + cx] == 0) {
            vx += (want - vx) * kTurn;
            vy = std::min(vy + phys::kGravity * kStep, phys::kMaxFall);
            dropping -= kStep;
            x += vx * kStep;
            y += vy * kStep;
            top = std::min(top, y);
            bottom = std::max(bottom, y);
            continue;
        }
        const bool wet = at(cx, cy) == Tile::Water, draft = at(cx, cy) == Tile::Updraft;
        const float pace = wet ? want * 0.75f : want;
        if (f.off) {
            // The game starts a jump after it has dealt with that frame's gravity,
            // and still steers as it does on the ground.
            vx += (pace - vx) * (wet ? kTurn : kKick);
            f.off = false;
        } else {
            vx += (pace - vx) * kTurn;
            if (draft) vy += (-phys::kDraftSpeed - vy) * kDraw;
            else vy = std::min(vy + phys::kGravity * (wet ? 0.35f : 1.0f) * kStep, wet ? phys::kSinkSpeed : phys::kMaxFall);
        }
        dropping -= kStep;
        if (vx != 0.0f) {
            const float nx = x + vx * kStep;
            const float side = vx > 0 ? half : -half;
            const int tx = static_cast<int>(nx + side);
            bool hit = false;
            // As in the game, only a new column can be in the way.
            if (tx != static_cast<int>(x + side - (vx > 0 ? kEps : -kEps))) {
                for (int row = static_cast<int>(y - tall + kEps); row <= static_cast<int>(y - kEps); ++row) hit |= solid(at(tx, row));
            }
            if (hit) {
                x = vx > 0 ? tx - half : tx + 1 + half;
                vx = 0.0f;
            } else {
                x = nx;
            }
        }
        if (vy > 0.0f) {
            const float ny = y + vy * kStep;
            const int ty = static_cast<int>(ny);
            if (ty != static_cast<int>(y - kEps)) {
                bool hit = false, bounce = false;
                for (int column = static_cast<int>(x - half + kEps); column <= static_cast<int>(x + half - kEps); ++column) {
                    const Tile tile = at(column, ty);
                    hit |= solid(tile) || (tile == Tile::Platform && dropping <= 0.0f && y <= ty + kEps);
                    bounce |= tile == Tile::Bounce;
                }
                if (hit && bounce) {
                    y = static_cast<float>(ty);
                    vy = -phys::kBounceSpeed;  // as in the game, the throw starts on the next step
                } else if (hit) {
                    end = settle(x, static_cast<float>(ty));
                    break;
                } else {
                    y = ny;
                }
            } else {
                y = ny;
            }
        } else if (vy < 0.0f) {
            const float ny = y + vy * kStep;
            const int ty = static_cast<int>(ny - tall);
            bool hit = false;
            if (ty != static_cast<int>(y - tall + kEps)) {
                for (int column = static_cast<int>(x - half + kEps); column <= static_cast<int>(x + half - kEps); ++column) {
                    hit |= solid(at(column, ty));
                }
            }
            if (hit) {
                y = ty + 1 + tall;
                vy = 0.0f;
            } else {
                y = ny;
            }
        }
        top = std::min(top, y);
        bottom = std::max(bottom, y);
        // As wide as the game looks for them.
        const int fx = static_cast<int>(x), fy = static_cast<int>(y - 0.3f);
        if (at(static_cast<int>(x - 0.2f), fy) == Tile::Spikes || at(static_cast<int>(x + 0.2f), fy) == Tile::Spikes) break;
        // Splashing down leaves the hero swimming.
        if (vy > 0.0f && at(fx, static_cast<int>(y - 0.5f)) == Tile::Water) {
            end = settle(x, y);
            break;
        }
    }
    left_ = std::min(left_, x);
    right_ = std::max(right_, x);
    top_ = std::min(top_, top);
    bottom_ = std::max(bottom_, bottom);
    f = {x, y, vy, dropping, vx, t, took, step, end};
}

void Reach::edges(int node, std::vector<int>& out) {
    out = links_[node];
    const int x = node % kW, y = node / kW;
    auto add = [&](int n) {
        if (n >= 0 && n != node && std::find(out.begin(), out.end(), n) == out.end()) out.push_back(n);
    };
    const bool wet = at(x, y) == Tile::Water;
    const float fx = x + 0.5f, fy = y + 1.0f;
    left_ = right_ = fx;
    top_ = bottom_ = fy;
    // One press from standing or falling, flown to its end.
    auto go = [&](Flight f, int dir, float until) {
        fly(f, dir, 0.0f, until, kNever);
        add(f.end);
    };
    // A puffball is no place to stand: whatever touches it can only be thrown.
    const bool sprung = at(x, y + 1) == Tile::Bounce;
    for (int d : {-1, 1}) {
        if (sprung) break;
        if (stands(x + d, y)) add(node + d);
        else if (!solid(at(x + d, y)) && !solid(at(x + d, y - 1))) {
            if (at(x + d, y) == Tile::Updraft && at(x, y) != Tile::Updraft) {
                // Wind lifts the hero on the way in, so nobody rests out there:
                // they cross the edge running.
                Flight run{fx + d * 0.5f, fy, 0.0f};
                run.vx = d * phys::kRunSpeed;
                go(run, d, 0.2f);
                go(run, d, 9.0f);
            } else {
                go({fx + d * 0.9f, fy, 0.0f}, d, 0.2f);
                go({fx + d * 0.6f, fy, 0.0f}, d, 9.0f);
            }
        }
    }
    if (wet) {
        if (stands(x, y - 1)) add(node - kW);
        if (stands(x, y + 1)) add(node + kW);
        if (at(x, y - 1) == Tile::Water) add(node - kW);
    }
    // Too deep to leap from.
    const bool sunk = wet && at(x, y - 1) == Tile::Water && at(x, y - 2) == Tile::Water;
    if (!sunk && at(x, y + 1) == Tile::Platform) {
        for (int d : {-1, 0, 1}) go({fx, fy, 0.0f, 0.22f}, d, 9.0f);
    }
    // Under water only the surface gives a real leap.
    const bool deep = wet && (at(x, y - 1) == Tile::Water || solid(at(x, y - 1)));
    const float up = sprung ? -phys::kBounceSpeed
                     : deep ? -phys::kSwimStroke
                            : -phys::kJumpSpeed;
    // A jump counts only if it lands the same from a little to either side: no
    // player, and no finer step of the game's, takes off from an exact spot.
    // Returns how long the longer of the two flights lasted.
    auto leap = [&](const Flight (&from)[2], int dir, float after, float until) {
        Flight one = from[0];
        fly(one, dir, after, until, kNever);
        if (one.end < 0) return 99.0f;
        // Somewhere already known: the second flight could add nothing. (Flown
        // with a shorter press, the first flight only differs if it was still
        // aloft, so its own time is what the caller needs.)
        if (one.end == node || std::find(out.begin(), out.end(), one.end) != out.end()) return one.took;
        Flight two = from[1];
        fly(two, dir, after, until, kNever);
        if (one.end != two.end) return 99.0f;
        add(one.end);
        return std::max(one.took, two.took);
    };
    if (!sunk) {
        // Every jump that steers late rises straight until then, so rise once.
        Flight jump[2] = {{fx - 0.08f, fy, up}, {fx + 0.08f, fy, up}};
        jump[0].off = jump[1].off = !sprung;  // a puffball's throw has no such step
        Flight early[2] = {jump[0], jump[1]}, late[2];
        for (int side = 0; side < 2; ++side) {
            fly(early[side], 0, 0.0f, 0.0f, 0.14f);
            late[side] = early[side];
            fly(late[side], 0, 0.0f, 0.0f, 0.28f);
        }
        leap(late, 0, 0.0f, 0.0f);
        for (int d : {-1, 1}) {
            // Likewise the jumps that let go early, from the one held throughout.
            Flight brief[2] = {jump[0], jump[1]}, longer[2];
            for (int side = 0; side < 2; ++side) {
                fly(brief[side], d, 0.0f, 9.0f, 0.22f);
                longer[side] = brief[side];
                fly(longer[side], d, 0.0f, 9.0f, 0.4f);
            }
            const float held = leap(longer, d, 0.0f, 9.0f);
            leap(early, d, 0.14f, 9.0f);
            leap(late, d, 0.28f, 9.0f);
            // Letting go after a flight that is already over changes nothing.
            if (held >= 0.22f) leap(brief, d, 0.0f, 0.22f);
            if (held >= 0.4f) leap(longer, d, 0.0f, 0.4f);
        }
    }

    // Everything read lies within a tile or two of the positions flown through.
    Box& box = read_[node];
    box = {std::min(x - 1, floorInt(left_ - 0.75f)), std::min(y - 2, floorInt(top_ - 2.0f)),
           std::max(x + 1, floorInt(right_ + 0.75f)), std::max(y + 1, floorInt(bottom_ + 2.0f))};
    stale_[node] = 0;
    if (!listed_[node] && (box.x0 < x - kAside || box.x1 > x + kAside || box.y0 < y - kBelow || box.y1 > y + kAbove)) {
        listed_[node] = 1;
        far_.push_back(node);
    }
}

void Reach::explore(int start) {
    forward_.assign(kW * kH, 0);
    back_.assign(kW * kH, 0);
    if (crowd_.empty()) countCrowd();
    order_.clear();
    order_.push_back(start);
    forward_[start] = 1;
    for (size_t i = 0; i < order_.size(); ++i) {
        const int node = order_[i];
        if (!known_[node]) {
            if (stopped()) return;
            edges(node, cache_[node]);
            known_[node] = 1;
        }
        for (int n : cache_[node]) {
            if (!forward_[n]) {
                forward_[n] = 1;
                order_.push_back(n);
            }
        }
    }
    // Backwards over the same edges.
    into_.assign(kW * kH, -1);
    next_.clear();
    from_.clear();
    for (int node : order_) {
        for (int n : cache_[node]) {
            next_.push_back(into_[n]);
            from_.push_back(node);
            into_[n] = static_cast<int>(from_.size()) - 1;
        }
    }
    home_.assign(1, start);
    back_[start] = 1;
    for (size_t i = 0; i < home_.size(); ++i) {
        for (int e = into_[home_[i]]; e >= 0; e = next_[e]) {
            if (!back_[from_[e]]) {
                back_[from_[e]] = 1;
                home_.push_back(from_[e]);
            }
        }
    }
}
