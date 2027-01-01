// Which rooms join, by what kind of way, and how deep that puts them.
#include "games/emberdeep/worldgen/common.h"

// --- Ways between rooms ---------------------------------------------------

Join WorldBuilder::join(int a, int b, Way way) const {
    if (row(a) == row(b) ? column(a) > column(b) : row(a) > row(b)) std::swap(a, b);
    return {a, b, way};
}

bool WorldBuilder::planJoins() {
    std::vector<int> set(w.rooms_.size());
    for (size_t i = 0; i < set.size(); ++i) set[i] = static_cast<int>(i);
    auto find = [&](int i) {
        while (set[i] != i) i = set[i] = set[set[i]];
        return i;
    };
    // Within a land: a random tree, mostly sideways, then a few loops.
    std::vector<std::pair<int, int>> edges;
    for (int cell = 0; cell < kChunks; ++cell) {
        if (w.roomOf_[cell] < 0) continue;
        neighbours(cell, [&](int n) {
            if (n > cell && w.roomOf_[n] >= 0 && w.roomOf_[n] != w.roomOf_[cell] && land[n] == land[cell]) {
                edges.push_back({cell, n});
            }
        });
    }
    shuffle(edges);
    std::stable_sort(edges.begin(), edges.end(), [&](const std::pair<int, int>& a, const std::pair<int, int>& b) {
        const auto weight = [&](const std::pair<int, int>& e) {
            return (hash(e.first, e.second, salt) % 100) + (row(e.first) == row(e.second) ? 0 : 35);
        };
        return weight(a) < weight(b);
    });
    std::vector<std::pair<int, int>> spare;
    for (const auto& e : edges) {
        const int a = find(w.roomOf_[e.first]), b = find(w.roomOf_[e.second]);
        if (a == b) {
            spare.push_back(e);
            continue;
        }
        set[a] = b;
        joins.push_back(join(e.first, e.second, Way::Open));
    }
    // Loops: a second door somewhere, some of them shortcuts barred from one side.
    int levers = 0;
    for (const auto& e : spare) {
        if (!rng.chance(0.3f) || joined(w.roomOf_[e.first], w.roomOf_[e.second])) continue;
        const bool barred = levers < 6 && row(e.first) == row(e.second) && rng.chance(0.6f);
        joins.push_back(join(e.first, e.second, barred ? Way::Lever : Way::Open));
        levers += barred;
    }

    // Between lands, each pair with its own kind of threshold.
    struct Border { int a, b; Way side, updown; int count; };
    static constexpr Border kBorders[] = {
        {kMoss, kFens, Way::Open, Way::Open, 2},      {kMoss, kSky, Way::Wall, Way::Wall, 1},
        {kFens, kSky, Way::Open, Way::Bounce, 2},     {kMoss, kCistern, Way::Plug, Way::Plug, 1},
        {kFens, kCistern, Way::Veil, Way::Plug, 1},   {kMoss, kCrystal, Way::Veil, Way::Plug, 1},
        {kCrystal, kForge, Way::Plug, Way::Plug, 1},  {kCistern, kForge, Way::Wall, Way::Plug, 1},
        {kCrystal, kSky, Way::Veil, Way::Plug, 1},    {kCrystal, kCistern, Way::Veil, Way::Plug, 1},
    };
    for (const Border& border : kBorders) {
        auto found = pairs(border.a, border.b);
        shuffle(found);
        // A way that climbs keeps the farther land above.
        std::stable_sort(found.begin(), found.end(), [&](const std::pair<int, int>& x, const std::pair<int, int>& y) {
            auto fits = [&](const std::pair<int, int>& p) {
                if (p.first == altarCell || p.second == altarCell) return 2;
                return row(p.first) != row(p.second) && row(p.second) > row(p.first) ? 1 : 0;
            };
            return fits(x) < fits(y);
        });
        int made = 0;
        for (const auto& p : found) {
            if (made >= border.count) break;
            if (w.roomOf_[p.first] < 0 || w.roomOf_[p.second] < 0 || joined(w.roomOf_[p.first], w.roomOf_[p.second])) {
                continue;
            }
            const bool updown = row(p.first) != row(p.second);
            Way way = updown ? border.updown : border.side;
            // Climbs only bar the way up; the wrong way round they would not bar at all.
            if (updown && (way == Way::Wall || way == Way::Bounce) && row(p.second) > row(p.first)) way = Way::Plug;
            joins.push_back(join(p.first, p.second, way));
            set[find(w.roomOf_[p.first])] = find(w.roomOf_[p.second]);
            ++made;
        }
    }

    for (int i = 0; i < World::kBosses; ++i) {
        if (i == World::kFinalBoss) continue;
        if (w.roomOf_[doorCell[i]] < 0) return false;
        const int arenaSide = cellAt(column(arenaCell[i]) + (doorSide[i] < 0 ? 0 : 1), row(arenaCell[i]) + 1);
        Join j = join(doorCell[i], arenaSide, Way::Open);
        j.door = i;
        joins.push_back(j);
    }
    // Every room has to hang together with the start.
    const int home = find(w.roomOf_[startCell]);
    for (size_t i = 0; i < w.rooms_.size(); ++i) {
        if (find(static_cast<int>(i)) != home) return false;
    }
    return true;
}

bool WorldBuilder::joined(int a, int b) const {
    for (const Join& j : joins) {
        const int x = w.roomOf_[j.a], y = w.roomOf_[j.b];
        if ((x == a && y == b) || (x == b && y == a)) return true;
    }
    return false;
}

// Rooms by how many doors lie between them and home.
void WorldBuilder::measure() {
    roomDepth.assign(w.rooms_.size(), 999);
    std::vector<int> queue{w.roomOf_[startCell]};
    roomDepth[queue[0]] = 0;
    for (size_t i = 0; i < queue.size(); ++i) {
        for (const Join& j : joins) {
            if (j.door >= 0) continue;
            const int a = w.roomOf_[j.a], b = w.roomOf_[j.b];
            const int other = a == queue[i] ? b : b == queue[i] ? a : -1;
            if (other < 0 || j.way == Way::Lever || roomDepth[other] <= roomDepth[queue[i]] + 1) continue;
            roomDepth[other] = roomDepth[queue[i]] + 1;
            queue.push_back(other);
        }
    }
}
