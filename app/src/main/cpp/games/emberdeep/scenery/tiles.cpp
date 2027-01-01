// The rock itself and every special tile.
#include "games/emberdeep/scenery/common.h"

namespace ember::cave {
namespace {

constexpr Color kInk = rgb(0x1A1420);

// Rock and what passes for it.
bool stone(Tile t) { return t == Tile::Rock || t == Tile::Fake; }

constexpr float kRound = 22.0f;

// What covers the edges of a rock tile. Corners that stick out are rounded, so
// straight strips stop short of them.
void rockTrim(Renderer& r, const Cell& c, bool up, bool down, bool leftOpen, bool rightOpen) {
    const Biome& b = biome(c.region);
    const uint32_t h = c.h;
    const float mid = c.left + T * 0.5f;
    const float lt = up && leftOpen ? kRound : 0.0f, rt = up && rightOpen ? kRound : 0.0f;
    const float lb = down && leftOpen ? kRound : 0.0f, rb = down && rightOpen ? kRound : 0.0f;
    const Color none = b.edge.alpha(0.0f);
    if (leftOpen) fadeAcross(r, c.left, c.top + lt * 0.8f, 9.0f, T - (lt + lb) * 0.8f, b.edge.alpha(0.55f), none);
    if (rightOpen) fadeAcross(r, c.left + T - 9.0f, c.top + rt * 0.8f, 9.0f, T - (rt + rb) * 0.8f, none, b.edge.alpha(0.55f));
    const bool soft = c.region == kMoss || c.region == kFens || c.region == kSky;
    if (down) {
        fadeDown(r, c.left + lb, c.top + T - 10.0f, T - lb - rb, 10.0f, b.shadow.alpha(0.0f), b.shadow);
        if (c.region == kMoss && h % 3 != 0) {
            hang(r, Sprite::Moss, {mid, c.top + T - 14.0f}, 80.0f, 34.0f, 0.0f, 0.0f, h & 8, b.leafDark, b.leaf);
        } else if (h % 2 == 0) {  // a knuckle of rock, so the roof is never a ruled line
            turn(r, Sprite::Rock, {c.left + 18.0f + unit(h, 6) * 24.0f, c.top + T - 1.0f}, 34.0f + unit(h, 19) * 22.0f,
                 14.0f + unit(h, 11) * 14.0f, kPi, b.rock, b.lit);
        }
    }
    if (!up) return;
    if (soft) {
        const bool flip = h & 4;
        hang(r, Sprite::Moss, {mid + (lt - rt) * 0.3f, c.top - (c.region == kFens ? 11.0f : 18.0f)}, 86.0f - (lt + rt) * 0.7f,
             c.region == kFens ? 30.0f : 46.0f, 0.0f, 0.0f, flip, mix(b.edge, b.leafTip, unit(h, 14) * 0.6f),
             mix(b.leaf, b.leafDark, 0.4f));
        return;
    }
    solid(r, {c.left + lt, c.top}, {c.left + T - rt, c.top}, {c.left + T - rt * 0.6f, c.top + 6.0f},
          {c.left + lt * 0.6f, c.top + 6.0f}, b.edge);
    fadeDown(r, c.left + lt * 0.6f, c.top + 6.0f, T - (lt + rt) * 0.6f, 12.0f, b.edge.alpha(0.4f), none);
    if (c.region == kCistern) {  // dressed stone
        r.rect({c.left + ((c.x + c.y) & 1 ? 14.0f : 40.0f), c.top + 6.0f, 3.0f, 22.0f}, b.deep.alpha(0.7f));
        r.rect({c.left, c.top + 28.0f, T - rt, 3.0f}, b.deep.alpha(0.55f));
        return;
    }
    const float x = c.left + 8.0f + unit(h, 8) * 44.0f;
    if (h % 2 == 0) {
        stand(r, Sprite::Rock, {x, c.top + 11.0f}, 26.0f + unit(h, 16) * 18.0f, 16.0f, 0.0f, h & 16,
              mix(b.edge, b.detail, 0.3f), b.lit);
    }
    if (c.region == kCrystal && h % 3 != 0) {
        const float gx = c.left + 8.0f + unit(h, 20) * 44.0f;
        turn(r, Sprite::Crystal, {gx, c.top + 4.0f}, 9.0f, 17.0f + unit(h, 3) * 9.0f, (unit(h, 12) - 0.5f) * 1.4f,
             (h & 64) ? b.detail : b.bloomB, b.edge);
    } else if (c.region == kForge && h % 3 == 0) {
        fadeDown(r, c.left + 6.0f, c.top + 6.0f, 40.0f, 24.0f, b.glow.alpha(0.35f), b.glow.alpha(0.0f));
    }
}

}  // namespace

}  // namespace ember::cave

namespace ember {

using namespace cave;

void drawTiles(Renderer& r, const World& world, Vec2 camera, Vec2 hero, float time, int embers) {
    // The view, and a margin for what overhangs into it.
    const int x0 = static_cast<int>(std::floor(camera.x)) - 2;
    const int y0 = static_cast<int>(std::floor(camera.y)) - 2;
    const int x1 = x0 + static_cast<int>(W / T) + 5;
    const int y1 = y0 + static_cast<int>(H / T) + 5;
    const Breeze wind{time, px(hero)};

    auto cellAt = [&](int x, int y) { return Cell{x, y, world.region(x, y), hash(x, y), x * T, y * T}; };
    auto isOpen = [&](int x, int y) { return !stone(world.at(x, y)); };

    for (const Site& s : world.landmarks()) {
        if (s.x > x0 - 6 && s.x < x1 + 6 && s.y > y0 - 2 && s.y < y1 + 9) landmark(r, s, time);
    }
    for (int y = y0; y <= y1; ++y) {
        for (int x = x0; x <= x1; ++x) {
            if (world.at(x, y) == Tile::Air) backWall(r, world, cellAt(x, y), wind);
        }
    }

    // Rock: a colour at every corner, so it sinks smoothly into the dark and one
    // land's stone bleeds into the next.
    // Only gently darker far inside: the full `deep` shows as smudges in big masses.
    auto core = [](const Biome& k) { return mix(k.rock, k.deep, 0.4f); };
    auto corner = [&](int x, int y) {  // the point shared by four tiles, left of and above (x, y)
        const int a = world.region(x - 1, y - 1), b = world.region(x, y - 1);
        const int c = world.region(x - 1, y), d = world.region(x, y);
        const int sum = world.depth(x - 1, y - 1) + world.depth(x, y - 1) + world.depth(x - 1, y) + world.depth(x, y);
        auto of = [sum, &core](int region) {
            const Biome& k = biome(region);
            return sum <= 4 ? mix(k.lit, k.rock, sum / 4.0f) : mix(k.rock, core(k), (sum - 4) / 4.0f);
        };
        if (a == b && a == c && a == d) return of(a);
        return mix(mix(of(a), of(b), 0.5f), mix(of(c), of(d), 0.5f), 0.5f);
    };
    auto flat = [&](int x, int y) {  // buried deep, one land all round
        const int region = world.region(x, y);
        for (int dy = -1; dy <= 1; ++dy) {
            for (int dx = -1; dx <= 1; ++dx) {
                if (world.depth(x + dx, y + dy) != 2 || world.region(x + dx, y + dy) != region) return false;
            }
        }
        return true;
    };
    for (int y = y0; y <= y1; ++y) {
        for (int x = x0; x <= x1; ++x) {
            if (isOpen(x, y)) continue;
            if (flat(x, y)) {  // one quad for a whole stretch
                int last = x;
                while (last < x1 && flat(last + 1, y) && world.region(last + 1, y) == world.region(x, y)) ++last;
                r.rect({x * T, y * T, (last + 1 - x) * T, T}, core(biome(world.region(x, y))));
                x = last;
                continue;
            }
            const float left = x * T, top = y * T;
            const Color k[4] = {corner(x, y), corner(x + 1, y), corner(x + 1, y + 1), corner(x, y + 1)};
            const bool up = isOpen(x, y - 1), down = isOpen(x, y + 1);
            const bool west = isOpen(x - 1, y), east = isOpen(x + 1, y);
            const bool round[4] = {up && west, up && east, down && east, down && west};
            const Vec2 p[4] = {{left, top}, {left + T, top}, {left + T, top + T}, {left, top + T}};
            if (!round[0] && !round[1] && !round[2] && !round[3]) {
                r.shadedQuad(p, k);
                continue;
            }
            // A corner that sticks out is bent round, as a fan about the middle.
            Vec2 rim[12];
            Color tone[12];
            int n = 0;
            for (int i = 0; i < 4; ++i) {
                if (!round[i]) {
                    rim[n] = p[i];
                    tone[n++] = k[i];
                    continue;
                }
                const Vec2 back = normalize(p[(i + 3) % 4] - p[i]), on = normalize(p[(i + 1) % 4] - p[i]);
                rim[n] = p[i] + back * kRound;
                tone[n++] = k[i];
                rim[n] = p[i] + (back + on) * (kRound * 0.29f);
                tone[n++] = k[i];
                rim[n] = p[i] + on * kRound;
                tone[n++] = k[i];
            }
            const Vec2 mid{left + T * 0.5f, top + T * 0.5f};
            const Color centre = mix(mix(k[0], k[1], 0.5f), mix(k[2], k[3], 0.5f), 0.5f);
            for (int i = 0; i < n; i += 2) {
                const int a = (i + 1) % n, b = (i + 2) % n;
                const Vec2 q[4] = {mid, rim[i], rim[a], n - i == 1 ? rim[a] : rim[b]};
                const Color c[4] = {centre, tone[i], tone[a], n - i == 1 ? tone[a] : tone[b]};
                r.shadedQuad(q, c);
            }
        }
    }
    // And where two faces meet inward, the crook is filled.
    for (int y = y0; y <= y1; ++y) {
        for (int x = x0; x <= x1; ++x) {
            if (!isOpen(x, y)) continue;
            const bool up = !isOpen(x, y - 1), down = !isOpen(x, y + 1);
            const bool west = !isOpen(x - 1, y), east = !isOpen(x + 1, y);
            if (!(up || down) || !(west || east)) continue;
            const Color lit = biome(world.region(x, y)).lit;
            auto crook = [&](float cx, float cy, float dx, float dy) {
                const Vec2 q[4] = {{cx, cy}, {cx + dx * 24.0f, cy}, {cx + dx * 7.0f, cy + dy * 7.0f}, {cx, cy + dy * 24.0f}};
                const Color c[4] = {lit, lit, lit, lit};
                r.shadedQuad(q, c);
            };
            const float left = x * T, top = y * T;
            if (up && west) crook(left, top, 1.0f, 1.0f);
            if (up && east) crook(left + T, top, -1.0f, 1.0f);
            if (down && west) crook(left, top + T, 1.0f, -1.0f);
            if (down && east) crook(left + T, top + T, -1.0f, -1.0f);
        }
    }

    // Stonework and growth on the faces.
    for (int y = y0; y <= y1; ++y) {
        for (int x = x0; x <= x1; ++x) {
            if (isOpen(x, y)) continue;
            const Cell c = cellAt(x, y);
            const int d = world.depth(x, y);
            const uint32_t h = c.h;
            if (d < 2 && h % (d == 0 ? 5 : 11) == 0) {
                const Biome& b = biome(c.region);
                const Color face = d == 0 ? mix(b.lit, b.edge, 0.08f) : mix(b.rock, b.lit, 0.6f);
                // Kept inside the tile, so no stone ever seems to hang in the air.
                turn(r, Sprite::Rock, {c.left + 24.0f + unit(h, 6) * 12.0f, c.top + 22.0f + unit(h, 14) * 16.0f},
                     26.0f + unit(h, 22) * 22.0f, 20.0f + unit(h, 3) * 14.0f, (unit(h, 9) - 0.5f) * 0.8f, face,
                     mix(face, b.rock, 0.7f));
            }
            if (d == 0) rockTrim(r, c, isOpen(x, y - 1), isOpen(x, y + 1), isOpen(x - 1, y), isOpen(x + 1, y));
        }
    }

    suspendLedges(r, world, x0, y0, x1, y1, time);

    for (int y = y0; y <= y1; ++y) {
        for (int x = x0; x <= x1; ++x) {
            const Tile tile = world.at(x, y);
            if (tile == Tile::Rock) continue;
            if (tile == Tile::Fake) {  // looks solid; the loose pebbles give it away
                const uint32_t k = hash(x, y, 5);
                const Color glint = biome(world.region(x, y)).edge;
                for (int i = 0; i < 3; ++i) {
                    r.ellipse({x * T + 12.0f + unit(k, i * 7) * 36.0f, y * T + 14.0f + i * 15.0f}, 3.0f, 2.0f,
                              glint.alpha(0.35f + 0.2f * std::sin(time * 1.5f + i + y)));
                }
                continue;
            }
            const Cell c = cellAt(x, y);
            const Biome& b = biome(c.region);
            const float left = c.left, top = c.top;
            const uint32_t h = c.h;
            switch (tile) {
                case Tile::Air: {
                    if (stone(world.at(x, y + 1))) {
                        const bool roomy = world.at(x, y - 1) == Tile::Air;
                        switch (c.region) {
                            case kMoss: mossFloor(r, c, wind, roomy); break;
                            case kFens: fensFloor(r, c, wind, roomy); break;
                            case kSky: skyFloor(r, c, wind); break;
                            case kCistern: cisternFloor(r, c, wind); break;
                            case kCrystal: crystalFloor(r, c, wind, roomy); break;
                            case kForge: forgeFloor(r, c, wind); break;
                            default: heartFloor(r, c, wind); break;
                        }
                    }
                    if (stone(world.at(x, y - 1))) ceiling(r, world, c, wind);
                    for (int way : {-1, 1}) {
                        if (!stone(world.at(x + way, y))) continue;
                        wall(r, c, wind, static_cast<float>(way));
                        const uint32_t k = hash(x, y, 53 + way);
                        if (k % 3 == 0) {  // a shoulder of rock, so no wall runs straight
                            turn(r, Sprite::Rock, {left + (way < 0 ? 1.0f : T - 1.0f), top + 12.0f + unit(k, 9) * 36.0f},
                                 16.0f + unit(k, 17) * 14.0f, 30.0f + unit(k, 3) * 20.0f, 0.0f, b.lit, mix(b.lit, b.rock, 0.4f));
                        }
                    }
                    break;
                }
                case Tile::Spikes: hazardBed(r, c, time); break;
                case Tile::Platform: {
                    const bool first = world.at(x - 1, y) != Tile::Platform;
                    const bool last = world.at(x + 1, y) != Tile::Platform;
                    const float a = left + (first ? 3.0f : 0.0f), z = left + T - (last ? 3.0f : 0.0f);
                    if (c.region == kFens) {  // a spotted cap
                        const Color cap = mix(b.bloomB, b.rock, 0.3f);
                        fadeDown(r, a, top + 2.0f, z - a, 16.0f, cap, mix(cap, kInk, 0.55f));
                        if (first) r.ellipse({a, top + 9.0f}, 9.0f, 9.0f, mix(cap, kInk, 0.15f));
                        if (last) r.ellipse({z, top + 9.0f}, 9.0f, 9.0f, mix(cap, kInk, 0.15f));
                        solid(r, {a, top}, {z, top}, {z, top + 5.0f}, {a, top + 5.0f}, mix(b.bloomB, b.bloomA, 0.5f));
                        r.ellipse({left + 14.0f + unit(h, 9) * 30.0f, top + 7.0f}, 6.0f, 3.5f, rgb(0xFFE8F6).alpha(0.8f));
                        break;
                    }
                    const Color body = c.region == kMoss ? rgb(0x4A3A24) : c.region == kForge ? rgb(0x4B3A38)
                                       : c.region == kSky ? rgb(0x6B523C) : b.lit;
                    fadeDown(r, a, top, z - a, 17.0f, mix(body, b.edge, 0.3f), mix(body, kInk, 0.55f));
                    if (first) r.ellipse({a, top + 8.5f}, 5.0f, 8.5f, mix(body, kInk, 0.2f));
                    if (last) r.ellipse({z, top + 8.5f}, 5.0f, 8.5f, mix(body, kInk, 0.2f));
                    if (c.region == kMoss) {
                        hang(r, Sprite::Moss, {left + T * 0.5f, top - 13.0f}, 76.0f, 34.0f, 0.0f, 0.0f, h & 4, b.edge, b.leaf);
                        if (h % 3 == 0) {
                            const float vx = left + 10.0f + unit(h, 9) * 40.0f;
                            hang(r, Sprite::Vine, {vx, top + 12.0f}, 22.0f, 30.0f + unit(h, 17) * 22.0f, 0.0f,
                                 wind.at(vx, top + 40.0f, 8.0f), h & 16, b.leaf, b.leafTip);
                        } else if (h % 5 == 1) {
                            flower(r, {left + 30.0f, top}, 9.0f, 13.0f, wind.at(left, top, 3.0f), b.bloomA, rgb(0xFFD45E), b.leaf);
                        }
                    } else if (c.region == kSky) {  // planks bound in living root
                        hang(r, Sprite::Moss, {left + T * 0.5f, top - 9.0f}, 72.0f, 24.0f, 0.0f, 0.0f, h & 4, b.edge, b.leaf);
                        hang(r, Sprite::Roots, {left + T * 0.5f, top + 12.0f}, 44.0f, 20.0f + unit(h, 9) * 26.0f, 0.0f,
                             wind.at(left, top, 7.0f), h & 8, b.lit, b.detail);
                    } else {
                        solid(r, {a, top}, {z, top}, {z, top + 5.0f}, {a, top + 5.0f}, b.edge);
                        if (c.region == kForge) {
                            r.ellipse({left + 16.0f, top + 11.0f}, 3.0f, 3.0f, b.edge);
                            r.ellipse({left + 44.0f, top + 11.0f}, 3.0f, 3.0f, b.edge);
                            if (h % 3 == 0) hang(r, Sprite::Chain, {left + 30.0f, top + 15.0f}, 12.0f, 34.0f, 0.0f,
                                                 wind.at(left, top, 4.0f), false, b.leaf, b.lit);
                        } else if (h % 3 != 2) {
                            const float vx = left + 12.0f + unit(h, 9) * 36.0f;
                            const Sprite drip = c.region == kCrystal ? Sprite::Crystal : Sprite::Tendril;
                            turn(r, drip, {vx, top + 25.0f}, 12.0f, 24.0f, kPi, b.leaf, b.leafTip);
                        }
                    }
                    break;
                }
                case Tile::Cracked: {
                    r.rect({left + 1.0f, top + 1.0f, T - 2.0f, T - 2.0f}, mix(b.lit, b.detail, 0.14f));
                    turn(r, Sprite::Cracks, {left + T * 0.5f, top + T * 0.5f}, 74.0f, 74.0f, unit(h, 8) * 6.0f,
                         kInk.alpha(0.9f), kInk.alpha(0.9f));
                    solid(r, {left, top}, {left + T, top}, {left + T, top + 4.0f}, {left, top + 4.0f}, b.edge);
                    break;
                }
                case Tile::Veil: {
                    const float pulse = 0.5f + 0.5f * std::sin(time * 3.0f + y * 0.9f);
                    r.rect({left + 8.0f, top, T - 16.0f, T}, rgb(0x9B7CFF).alpha(0.18f + 0.12f * pulse));
                    r.light({left + T * 0.5f, top + T * 0.5f}, 44.0f, 52.0f, rgb(0x9B7CFF).alpha(0.3f));
                    for (int i = 0; i < 2; ++i) {
                        const float phase = time * 4.0f + y * 1.7f + i * 2.4f;
                        const float cx = left + 30.0f;
                        r.line({cx + std::sin(phase) * 16.0f, top}, {cx + std::sin(phase + 1.7f) * 16.0f, top + T}, 5.0f,
                               rgb(0xCBB8FF).alpha(0.75f));
                    }
                    break;
                }
                case Tile::Door: {
                    r.rect({left, top, T, T}, kInk);
                    for (int i = 0; i < 3; ++i) r.rect({left + 8.0f + i * 18.0f, top, 9.0f, T}, rgb(0x8C7A5A));
                    r.rect({left, top + 26.0f, T, 8.0f}, rgb(0xC2A86F));
                    break;
                }
                case Tile::Gate: {
                    r.rect({left, top, T, T}, kInk.alpha(0.55f));
                    for (int i = 0; i < 3; ++i) r.rect({left + 9.0f + i * 17.0f, top, 8.0f, T}, rgb(0x7C8794));
                    r.rect({left + 4.0f, top + 24.0f, T - 8.0f, 9.0f}, theme::kGold);
                    break;
                }
                case Tile::Bounce: {  // a puffball, fat and springy
                    const float breathe = std::sin(time * 3.0f + x) * 2.0f;
                    r.rect({left, top + 26.0f, T, T - 26.0f}, b.lit);
                    r.light({left + T * 0.5f, top + 14.0f}, 56.0f, 44.0f, b.bloomB.alpha(0.3f));
                    r.ellipse({left + T * 0.5f, top + 27.0f - breathe * 0.5f}, 36.0f, 27.0f + breathe, b.bloomB);
                    r.ellipse({left + T * 0.5f, top + 16.0f - breathe}, 22.0f, 11.0f, mix(b.bloomB, rgb(0xFFFFFF), 0.4f));
                    r.ellipse({left + 17.0f, top + 30.0f}, 5.0f, 4.0f, b.glow);
                    r.ellipse({left + 45.0f, top + 36.0f}, 4.0f, 3.0f, b.glow);
                    break;
                }
                case Tile::Seal: {
                    r.rect({left, top, T, T}, rgb(0x2A1B3D));
                    r.rect({left + 4.0f, top + 4.0f, T - 8.0f, 8.0f}, rgb(0xB45CE0));
                    break;
                }
                default: break;
            }
        }
    }
    // Three sockets on the seal, lit by the embers held.
    for (int y = y0; y <= y1; ++y) {
        for (int x = x0 - 3; x <= x1; ++x) {
            if (world.at(x, y) != Tile::Seal || world.at(x - 1, y) == Tile::Seal) continue;
            for (int i = 0; i < World::kEmbersNeeded; ++i) {
                const Vec2 at{x * T + 60.0f + i * 60.0f, y * T + 34.0f};
                r.ellipse(at, 14.0f, 14.0f, kInk);
                if (i < embers) {
                    r.glow(at, 40.0f, rgb(0xFF7A45).alpha(0.7f));
                    r.ellipse(at, 9.0f, 9.0f, rgb(0xFFD36B));
                }
            }
        }
    }
}

}  // namespace ember
