// The map, the minimap and waystone travel.
#include "games/emberdeep/screen/common.h"

using namespace screenparts;

// The part of the mountain known so far, with a little room round it.
Rect EmberScreen::chartedBounds() const {
    int c0 = World::kCols, c1 = 0, r0 = World::kRows, r1 = 0;
    for (int c = 0; c < World::kChunks; ++c) {
        if (!game_.charted(c)) continue;
        c0 = std::min(c0, c % World::kCols);
        c1 = std::max(c1, c % World::kCols + 1);
        r0 = std::min(r0, c / World::kCols);
        r1 = std::max(r1, c / World::kCols + 1);
    }
    if (c1 <= c0) return {0.0f, 0.0f, static_cast<float>(World::kWidth), static_cast<float>(World::kHeight)};
    return {(c0 - 0.5f) * World::kChunkW, (r0 - 0.5f) * World::kChunkH, (c1 - c0 + 1.0f) * World::kChunkW,
            (r1 - r0 + 1.0f) * World::kChunkH};
}

// The true shape of every cave walked or bought, grey where only bought, and
// what is worth going back for.
void EmberScreen::drawMap(Renderer& r, Vec2 origin, float scale, const Rect& view, bool full) {
    const World& world = game_.world();
    auto place = [&](float x, float y) {
        return Vec2{origin.x + (x - view.x) * scale, origin.y + (y - view.y) * scale};
    };
    auto inside = [&](float x, float y) {
        return x >= view.x && y >= view.y && x < view.x + view.w && y < view.y + view.h;
    };
    auto known = [&](float x, float y) { return game_.charted(World::chunkAt(x, y)); };
    // What lies behind false rock stays off the map until it is found.
    auto hidden = [&](int x, int y) {
        for (size_t i = 0; i < world.pockets().size(); ++i) {
            const Pocket& p = world.pockets()[i];
            if (!game_.secretFound(static_cast<int>(i)) && x >= p.x0 && x <= p.x1 && y >= p.y0 && y <= p.y1) return true;
        }
        return false;
    };

    // Blocks of two tiles by two, joined into runs of one colour.
    constexpr int kBlock = 2;
    const int x0 = std::max(0, static_cast<int>(view.x) / kBlock);
    const int y0 = std::max(0, static_cast<int>(view.y) / kBlock);
    const int x1 = std::min(World::kWidth / kBlock, static_cast<int>(view.x + view.w) / kBlock);
    const int y1 = std::min(World::kHeight / kBlock, static_cast<int>(view.y + view.h) / kBlock);
    auto kind = [&](int bx, int by) {  // 0 nothing, 4 unexplored, else land and what fills it
        const int x = bx * kBlock, y = by * kBlock;
        if (!known(static_cast<float>(x), static_cast<float>(y))) return 0;
        int open = 0, wet = 0, barred = 0;
        for (int j = 0; j < kBlock; ++j) {
            for (int i = 0; i < kBlock; ++i) {
                const Tile t = world.at(x + i, y + j);
                if (t == Tile::Rock || t == Tile::Fake || hidden(x + i, y + j)) continue;
                if (t == Tile::Cracked || t == Tile::Gate || t == Tile::Veil || t == Tile::Seal || t == Tile::Door) ++barred;
                else ++open;
                wet += t == Tile::Water;
            }
        }
        if (barred < 1 && open < 2) return 0;
        if (!game_.seen(World::chunkAt(static_cast<float>(x), static_cast<float>(y)))) return 4;
        if (barred >= 1) return 3;
        return (wet >= 2 ? 2 : 1) + 8 * (world.region(x, y) + 1);
    };
    for (int by = y0; by < y1; ++by) {
        int start = x0, last = 0;
        for (int bx = x0; bx <= x1; ++bx) {
            const int now = bx < x1 ? kind(bx, by) : 0;
            if (now == last) continue;
            if (last) {
                Color color = last == 4 ? mix(theme::kSurfaceHigh, theme::kTextFaint, 0.5f) : theme::kGold;
                if (last > 4) {
                    const ember::Biome& b = ember::biome(last / 8 - 1);
                    color = last % 8 == 2 ? rgb(0x2FA8C0) : mix(b.haze, b.edge, 0.55f);
                }
                const Vec2 p = place(static_cast<float>(start * kBlock), static_cast<float>(by * kBlock));
                r.rect({p.x, p.y, (bx - start) * kBlock * scale + 0.5f, kBlock * scale + 0.5f}, color);
            }
            start = bx;
            last = now;
        }
    }

    const float dot = full ? 9.0f : 5.0f;
    auto mark = [&](float x, float y, auto draw) {
        if (inside(x, y) && known(x, y)) draw(place(x, y));
    };
    for (int i = 0; i < static_cast<int>(world.lanterns().size()); ++i) {
        const Lantern& l = world.lanterns()[i];
        mark(l.x + 0.5f, l.y + 0.5f, [&](Vec2 p) {
            if (!full) {
                r.ellipse(p, dot, dot * 1.2f, game_.lanternLit(i) ? kFire : theme::kTextFaint);
                return;
            }
            r.push();
            r.fade(game_.lanternLit(i) ? 1.0f : 0.45f);
            ember::drawLanternIcon(r, p, 30.0f, time_);
            r.pop();
        });
    }
    for (int i = 0; i < static_cast<int>(world.waystones().size()); ++i) {
        const Site& s = world.waystones()[i];
        mark(s.x + 0.5f, s.y + 0.5f, [&](Vec2 p) {
            drawBell(r, p, dot * 3.0f, game_.waystoneLit(i) ? kGlim : theme::kTextFaint);
        });
    }
    for (int i = 0; i < static_cast<int>(world.chests().size()); ++i) {
        const Chest& chest = world.chests()[i];
        // Only what has been walked past: a bought map does not give away treasure.
        if (game_.chestOpen(i) || hidden(chest.x, chest.y) || !game_.seen(World::chunkAt(chest.x, chest.y))) continue;
        mark(chest.x + 0.5f, chest.y + 0.5f, [&](Vec2 p) {
            if (chest.loot == Loot::Vigor) {
                ember::drawHeart(r, p, dot * 3.0f, kThreat);
            } else if (chest.loot == Loot::Perk) {
                ember::drawChestIcon(r, p, dot * 3.0f);
            } else {
                r.quad({p.x, p.y - dot * 1.4f}, {p.x + dot, p.y}, {p.x, p.y + dot * 1.4f}, {p.x - dot, p.y}, kGlim);
            }
        });
    }
    for (int i = 0; i < static_cast<int>(world.trials().size()); ++i) {
        const Trial& t = world.trials()[i];
        if (game_.trialDone(i)) continue;
        mark(t.x + 0.5f, t.y + 0.5f, [&](Vec2 p) { ember::drawFlame(r, {p.x, p.y + dot}, dot * 2.4f, time_, kThreat, kFireHot); });
    }
    for (const Site& s : world.mapmakers()) {
        if (game_.mapped(s.region) || !game_.seen(World::chunkAt(s.x, s.y))) continue;
        mark(s.x + 0.5f, s.y + 0.5f, [&](Vec2 p) {
            r.rect({p.x - dot, p.y - dot * 0.8f, dot * 2.0f, dot * 1.6f}, theme::kText);
        });
    }
    // A guardian's hall shows once its land has been walked.
    bool walked[kRegionCount] = {};
    for (int c = 0; c < World::kChunks; ++c) {
        const int room = world.roomOf(c);
        if (room >= 0 && game_.seen(c)) walked[world.rooms()[room].region] = true;
    }
    for (int i = 0; i < World::kBosses; ++i) {
        const BossRoom& room = world.boss(i);
        const float cx = room.x + World::kArenaW * 0.5f, cy = room.y + World::kArenaH * 0.5f;
        if (!walked[World::bossRegion(i)] && !game_.seen(World::chunkAt(room.x + 1.0f, room.y + 1.0f))) continue;
        if (!inside(cx, cy)) continue;
        const Vec2 m = place(cx, cy);
        if (game_.bossDown(i)) {
            r.ellipse(m, dot * 1.2f, dot * 1.2f, theme::kTextFaint);
        } else {
            r.ellipse(m, dot * 2.4f, dot * 2.4f, mix(theme::kSurface, kThreat, 0.4f));
            ember::drawGuardianIcon(r, m, dot * 4.0f, time_);
        }
    }
    const Shade& shade = game_.shade();
    if (shade.glim > 0 && inside(shade.position.x, shade.position.y)) {
        r.ring(place(shade.position.x, shade.position.y), dot * 1.6f, full ? 5.0f : 3.0f, kGlim);
    }
    const Vec2 at = game_.hero().center();
    if (inside(at.x, at.y)) {
        const float pulse = 1.0f + 0.3f * std::sin(time_ * 6.0f);
        r.ellipse(place(at.x, at.y), dot * pulse, dot * pulse, theme::kText);
    }
}

// Which bell to ride to.
void EmberScreen::drawTravel(Renderer& r) {
    r.rect({-400.0f, -400.0f, Renderer::kWidth + 800.0f, Renderer::kHeight + 800.0f}, theme::kBackground.alpha(0.88f));
    r.text(TextStyle::Title, "Ring the way", 960.0f, 92.0f, theme::kText, Align::Center);
    const Rect frame{200.0f, 170.0f, 1520.0f, 720.0f};
    ui::panel(r, frame);
    // Every bell rung has to be on the sheet, charted or not.
    Rect view = chartedBounds();
    const float scale = std::min({8.0f, (frame.w - 40.0f) / view.w, (frame.h - 40.0f) / view.h});
    const Vec2 origin{frame.cx() - view.w * scale * 0.5f, frame.cy() - view.h * scale * 0.5f};
    drawMap(r, origin, scale, view, true);
    const Site& s = game_.world().waystones()[travelPick_];
    const Vec2 p{origin.x + (s.x + 0.5f - view.x) * scale, origin.y + (s.y + 0.5f - view.y) * scale};
    r.ring(p, 30.0f + 4.0f * std::sin(time_ * 6.0f), 6.0f, theme::kGold);
    r.text(TextStyle::Heading, ember::biome(s.region).name, 960.0f, 944.0f, ember::biome(s.region).detail, Align::Center);
    ui::hints(r, 960.0f, 1024.0f, {{"<>", "Choose"}, {"OK", "Travel"}, {"v", "Stay"}});
}
