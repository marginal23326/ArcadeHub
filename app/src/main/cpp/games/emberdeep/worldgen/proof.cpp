// The proof that it can all be walked, and the pruning of unused ledges.
#include "games/emberdeep/worldgen/common.h"

// --- The proof --------------------------------------------------------------

// Stone steps between a place that can be walked and one that cannot. A way
// is first traced through open air and any rock a room's own cut could have
// taken, then ledges are set along it, never more than a jump apart.
void WorldBuilder::stair(Reach& reach, int target, const std::vector<uint8_t>& good, bool trapped, int attempt) {
    came.resize(kWidth * kHeight, -1);
    for (int n : trail) came[n] = -1;
    trail.assign(1, target);
    came[target] = target;
    int end = -1;

    for (size_t i = 0; i < trail.size() && end < 0 && trail.size() < 9000; ++i) {
        const int n = trail[i], x = n % kWidth, y = n / kWidth;
        // Sideways and down before up, so ways rise gently.
        for (int next : {n - 1, n + 1, n + kWidth, n - kWidth}) {
            const int nx = next % kWidth, ny = next / kWidth;
            if (nx < 3 || ny < 3 || nx >= kWidth - 3 || ny >= kHeight - 3 || came[next] >= 0) continue;
            const Tile t = w.tiles_[next];
            const bool open = t != Tile::Rock && t != Tile::Spikes && t != Tile::Cracked && t != Tile::Gate &&
                              t != Tile::Bounce && t != Tile::Seal;
            if (!open && !(t == Tile::Rock && inside[next] && !locked[next])) continue;
            if (std::abs(nx - x) + std::abs(ny - y) != 1) continue;
            came[next] = n;
            trail.push_back(next);
            if (good[next]) {
                end = next;
                break;
            }
        }
    }
    if (end < 0) return;
    std::vector<int> way;  // from the good ground to the lost spot
    for (int n = end; n != target; n = came[n]) way.push_back(n);
    way.push_back(target);
    if (trapped) std::reverse(way.begin(), way.end());

    auto open = [&](int x, int y) {
        if (x < 2 || y < 2 || x >= kWidth - 2 || y >= kHeight - 2) return;
        const int i = y * kWidth + x;
        if (locked[i] || !inside[i] || w.tiles_[i] != Tile::Rock) return;
        w.tiles_[i] = Tile::Air;
        reach.set(x, y, Tile::Air);
    };
    auto ledge = [&](int x, int y) {
        for (int dx = -1; dx <= 1; ++dx) {
            const int i = y * kWidth + x + dx;
            if (gated[i] || w.tiles_[i] != Tile::Air || y >= kHeight - 2) continue;
            w.tiles_[i] = Tile::Platform;
            loose[i] = 1;
            reach.set(x + dx, y, Tile::Platform);
        }
    };
    // Widen the whole way enough to jump along.
    for (int n : way) {
        const int x = n % kWidth, y = n / kWidth;
        for (int dy = -2 - (attempt > 4); dy <= 0; ++dy) {
            open(x, y + dy);
            if (attempt > 2) {
                open(x - 1, y + dy);
                open(x + 1, y + dy);
            }
        }
    }
    int lx = way.front() % kWidth, ly = way.front() / kWidth;
    const int rise = attempt > 7 ? 2 : 3;
    for (size_t i = 1; i < way.size(); ++i) {
        const int x = way[i] % kWidth, y = way[i] / kWidth;
        if (std::abs(y - ly) < rise && std::abs(x - lx) < (attempt > 3 ? 2 : 3)) continue;
        // Stand just beside the line when climbing, so as not to cap it.
        const int sx = x + (std::abs(x - lx) < 2 ? (i / 3 % 2 ? 1 : -1) : 0);
        open(sx - 1, y);
        open(sx, y);
        open(sx + 1, y);
        open(sx, y - 1);
        open(sx, y - 2);
        const Tile under = w.tiles_[(y + 1) * kWidth + sx];
        if (under == Tile::Air) ledge(sx, y + 1);
        lx = sx;
        ly = y;
    }
    ++w.repairs_;
}

// Adds footholds until every feature can be reached and nowhere is a trap.
void WorldBuilder::mendAll(Reach& reach, int start) {
    std::vector<int> tries(kChunks, 0);
    for (int pass = 0; pass < 90; ++pass) {
        reach.explore(start);
        if (reach.stopped()) return;
        std::vector<uint8_t> good(kWidth * kHeight, 0);
        for (int n : reach.visited()) good[n] = reach.returns(n);
        std::vector<uint8_t> fixed(kChunks, 0);
        int missing = 0, stuck = 0;
        auto mend = [&](int target, bool trapped) {
            const int cell = World::chunkAt(target % kWidth, target / kWidth);
            if (fixed[cell] || tries[cell] > 12) return;
            fixed[cell] = 1;
            stair(reach, target, good, trapped, tries[cell]++);
        };
        for (int t : mustReach) {
            if (!reach.reached(t)) {
                ++missing;
                mend(t, false);
            } else if (!reach.returns(t)) {
                ++missing;
                mend(t, true);
            }
        }
        if (!missing) {
            for (int n : reach.visited()) {
                if (!reach.returns(n)) {
                    ++stuck;
                    mend(n, true);
                }
            }
        }
        w.unproven_ = missing;
        bool changed = false;
        for (uint8_t f : fixed) changed |= f != 0;
        if ((!missing && !stuck) || !changed) break;
    }
}

// Ledges that no way stands on are only clutter. This finds a way from home
// to every feature and every part of every room, and back, keeping to solid
// ground where it can, and takes down the loose ledges none of them uses.
void WorldBuilder::prune(Reach& reach, int start) {
    reach.explore(start);
    const int total = kWidth * kHeight;
    auto onLedge = [&](int n) { return n + kWidth < total && loose[n + kWidth] && w.tiles_[n + kWidth] == Tile::Platform; };
    std::vector<std::vector<int>> out(total), in(total);
    for (int n : reach.visited()) {
        for (int m : reach.next(n)) {
            out[n].push_back(m);
            in[m].push_back(n);
        }
    }
    // Cheapest ways from home (`ahead`) or to it: a step costs 1, taking to a ledge far more.
    auto flood = [&](const std::vector<std::vector<int>>& edges, bool ahead, std::vector<int>& cost,
                     std::vector<int>& via) {
        cost.assign(total, INT_MAX);
        via.assign(total, -1);
        std::priority_queue<std::pair<int, int>, std::vector<std::pair<int, int>>, std::greater<std::pair<int, int>>> open;
        cost[start] = 0;
        open.push({0, start});
        while (!open.empty()) {
            const auto [paid, n] = open.top();
            open.pop();
            if (paid > cost[n]) continue;
            for (int m : edges[n]) {
                const int from = ahead ? n : m, to = ahead ? m : n;
                const bool mounts = onLedge(to) && !(onLedge(from) && from / kWidth == to / kWidth);
                const int sum = paid + 1 + (mounts ? 12 : 0);
                if (sum >= cost[m]) continue;
                cost[m] = sum;
                via[m] = n;
                open.push({sum, m});
            }
        }
    };
    std::vector<int> costOut, costBack, viaOut, viaBack;
    flood(out, true, costOut, viaOut);
    flood(in, false, costBack, viaBack);
    auto usable = [&](int n) { return costOut[n] != INT_MAX && costBack[n] != INT_MAX; };

    std::vector<uint8_t> used(total, 0);
    auto keep = [&](int target) {
        if (!usable(target)) return;
        for (const std::vector<int>* via : {&viaOut, &viaBack}) {
            for (int n = target; n >= 0; n = (*via)[n]) {
                if (onLedge(n)) used[n + kWidth] = 1;
            }
        }
    };
    for (int t : mustReach) keep(t);
    for (const Chest& c : w.chests_) keep(node(c.x, c.y));
    for (const Room& room : w.rooms_) {
        for (int cell : room.cells) {
            int best = -1;
            for (int y = originY(cell); y < originY(cell) + kH; ++y) {
                for (int x = originX(cell); x < originX(cell) + kW; ++x) {
                    const int n = node(x, y);
                    if (usable(n) && (best < 0 || costOut[n] + costBack[n] < costOut[best] + costBack[best])) best = n;
                }
            }
            if (best >= 0) keep(best);
        }
    }
    // A ledge stays or goes as a whole.
    for (int y = 0; y < kHeight; ++y) {
        for (int x = 0; x < kWidth; ++x) {
            auto ledge = [&](int i) { return loose[node(i, y)] && w.tiles_[node(i, y)] == Tile::Platform; };
            if (!ledge(x)) continue;
            int end = x;
            bool wanted = false;
            for (; end < kWidth && ledge(end); ++end) wanted |= used[node(end, y)] != 0;
            for (int i = x; !wanted && i < end; ++i) {
                w.tiles_[node(i, y)] = Tile::Air;
                reach.set(i, y, Tile::Air);
            }
            x = end;
        }
    }
}

bool WorldBuilder::prove() {
    auto reach = std::make_unique<Reach>();
    reach->stop = stop_;
    reach->tiles = w.tiles_;
    for (Tile& t : reach->tiles) {
        if (t == Tile::Veil || t == Tile::Gate || t == Tile::Fake) t = Tile::Air;
        if (t == Tile::Seal) t = Tile::Platform;
    }
    for (const Crack& c : w.cracks_) {
        for (int index : c.tiles) reach->tiles[index] = c.after;
    }
    for (const auto& l : abilityLinks) reach->link(l.first, l.second);
    const int start = node(static_cast<int>(w.startX_), static_cast<int>(w.startY_) - 1);

    mendAll(*reach, start);
    if (reach->stopped()) return false;
    prune(*reach, start);
    mendAll(*reach, start);  // whatever that left stranded
    if (reach->stopped()) return false;
    reached.assign(kWidth * kHeight, 0);
    for (int n : reach->visited()) reached[n] = 1;
    return w.unproven_ == 0;
}
