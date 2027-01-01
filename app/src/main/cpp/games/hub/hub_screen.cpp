#include "games/hub/hub_screen.h"

#include <cstdio>
#include <iterator>
#include <tuple>

#include "games/block_stack/stack_art.h"
#include "games/block_stack/stack_scenery.h"
#include "games/echo_runner/echo_runner_art.h"
#include "games/emberdeep/ember_art.h"
#include "games/emberdeep/ember_icons.h"
#include "games/jelly_jar/jelly_art.h"
#include "games/orbit_hop/orbit_hop_art.h"
#include "ui/widgets.h"

namespace {

int lastSelected = 0;  // the menu reopens on the game that was just played

struct Entry {
    ScreenId screen;
    const char* name;
    const char* tagline;
    Color accent;
    const char* bestKey;
};

constexpr Entry kEntries[] = {
    {ScreenId::Emberdeep, "Emberdeep", "Explore the living caves", theme::kEmberdeep, "DEEP_BEST_TIME"},
    {ScreenId::JellyJar, "Jelly Jar", "Merge twins into giant jellies", theme::kJellyJar,
     "JELLY_HIGHSCORE"},
    {ScreenId::BlockStack, "Block Stack", "Build it high and straight", theme::kBlockStack,
     "BS_HIGHSCORE_LINEAR"},
    {ScreenId::EchoRunner, "Echo Runner", "Switch between worlds", theme::kEchoRunner,
     "ECHO_HIGHSCORE"},
    {ScreenId::OrbitHop, "Orbit Hop", "Slingshot to the stars", theme::kOrbitHop,
     "ORBIT_HIGHSCORE"},
    // Snake keeps a best per setup, so it has no single number to show here.
    {ScreenId::Snake, "Neon Snake", "Outlast the rival snake", theme::kSnake, nullptr},
};

// Small animated illustrations, drawn in a 340 x 320 box centred on (0, 0).

void drawJellyArt(Renderer& r, float time) {
    const float hop = std::fabs(std::sin(time * 3.0f));
    jelly::Face face;
    face.look = {0.5f, -0.6f};
    jelly::draw(r, {-78, 76}, 82, 8, face);
    face.look = {-0.5f, -0.7f};
    jelly::draw(r, {76, 92}, 66, 5, face);
    jelly::draw(r, {20, -6}, 44, 3, face);
    face.look = {0.0f, 0.8f};
    face.squash = -0.08f * hop;
    jelly::draw(r, {20, -116 + hop * 22.0f}, 44, 3, face);
}

// Fills the card's art panel with a game's sky, keeping its rounded corners.
void drawSky(Renderer& r, Color top, Color bottom) {
    const Rect panel{-354.0f, -164.0f, 708.0f, 328.0f};
    r.roundRect(panel, 25.0f, top);
    r.roundRect({panel.x, panel.bottom() - 64.0f, panel.w, 64.0f}, 25.0f, bottom);
    r.verticalGradient({panel.x, -100.0f, panel.w, panel.bottom() - 25.0f + 100.0f}, top, bottom);
}

// The little candle standing up to the Bramble Matron, the first guardian met.
// The later ones are left for the player to discover.
void drawEmberArt(Renderer& r, float time) {
    constexpr Color kFire = rgb(0xFF7A30), kFireHot = rgb(0xFFD36B);
    const ember::Biome& moss = ember::biome(0);
    drawSky(r, shade(moss.sky, 0.6f), moss.haze);

    // Far trunks, then the roof of the cave and what hangs from it.
    for (const float x : {-292.0f, -72.0f, 30.0f, 310.0f}) {
        const Vec2 trunk[4] = {{x - 24.0f, -140.0f}, {x + 24.0f, -140.0f}, {x + 14.0f, 120.0f}, {x - 16.0f, 120.0f}};
        r.polygon(trunk, 4, moss.sky.alpha(0.85f));
    }
    r.roundRect({-354.0f, -164.0f, 708.0f, 50.0f}, 25.0f, moss.rock);
    r.rect({-354.0f, -139.0f, 708.0f, 12.0f}, moss.rock);
    for (int i = 0; i < 11; ++i) {
        const float x = -330.0f + i * 60.0f, drop = 14.0f + (i * 37) % 34;
        const Vec2 leaf[3] = {{x, -128.0f}, {x + 58.0f, -128.0f},
                              {x + 27.0f + std::sin(time * 1.4f + i) * 4.0f, -128.0f + drop}};
        r.polygon(leaf, 3, i % 2 ? moss.leafDark : moss.rock);
    }

    r.light({-172.0f, 20.0f}, 176.0f, 142.0f, kFire.alpha(0.4f));

    Boss boss;
    boss.index = 0;  // the Matron
    boss.state = 1;
    boss.hp = boss.maxHp = 1.0f;
    boss.radius = 1.22f;
    boss.position = {143.0f / ember::kTile, 104.0f / ember::kTile - boss.radius};
    ember::drawBoss(r, boss, {-3.0f, 0.5f}, 2.0f, time);

    // The floor and its grass.
    r.roundRect({-354.0f, 100.0f, 708.0f, 64.0f}, 25.0f, moss.rock);
    r.rect({-354.0f, 100.0f, 708.0f, 30.0f}, moss.rock);
    r.rect({-354.0f, 100.0f, 708.0f, 9.0f}, moss.edge);
    for (int i = 0; i < 16; ++i) {
        const float x = -322.0f + i * 27.0f;
        const Vec2 blade[3] = {{x - 6.0f, 103.0f}, {x + std::sin(time * 2.0f + i) * 3.0f, 86.0f - (i % 3) * 5.0f},
                               {x + 6.0f, 103.0f}};
        r.polygon(blade, 3, moss.leafTip);
    }
    ember::drawLanternIcon(r, {-306.0f, 72.0f}, 62.0f, time);
    ember::drawGem(r, {-50.0f, 128.0f}, 30.0f);
    ember::drawGem(r, {-16.0f, 137.0f}, 22.0f);

    // Flames flying at the bloom.
    for (int i = 0; i < 3; ++i) {
        const float t = std::fmod(time * 0.9f + i / 3.0f, 1.0f);
        Projectile bolt;
        bolt.position = {(-112.0f + 190.0f * t) / ember::kTile, (34.0f - std::sin(t * 3.14159f) * 46.0f) / ember::kTile};
        bolt.velocity = {14.0f, std::cos(t * 3.14159f) * -9.0f};
        bolt.radius = 0.22f;
        r.push();
        r.fade(saturate(std::min(t, 1.0f - t) * 6.0f));
        ember::drawProjectile(r, bolt, time);
        r.pop();
    }

    ember::HeroPose pose;
    pose.flare = true;
    r.push();
    r.translate(-178.0f, 100.0f);
    r.scale(2.1f, {0.0f, 0.0f});
    ember::drawHero(r, {0.0f, 0.0f}, pose, time);
    r.pop();

    for (int i = 0; i < 12; ++i) {  // embers and fireflies on the air
        const float t = std::fmod(time * 0.22f + i * 0.618f, 1.0f);
        const float x = -300.0f + std::fmod(i * 97.0f, 330.0f) + std::sin(time * 1.7f + i) * 8.0f;
        r.circle({x, 90.0f - t * 190.0f}, 2.0f + (i % 3), (i % 2 ? moss.glow : kFireHot).alpha(0.9f * (1.0f - t)));
    }
}

void drawStackArt(Renderer& r, float time) {
    // A bright morning on the building site: both ways to build, side by side.
    const stack::Zone& day = stack::zone(1);
    drawSky(r, day.skyTop, day.skyBottom);
    r.light({-262, -96}, 92, 92, rgb(0xFFF4C4).alpha(0.45f));
    r.circle({-262, -96}, 30, rgb(0xFFF4C4));

    constexpr Vec2 clouds[] = {{-250, 8}, {44, -68}, {298, -22}};
    for (int i = 0; i < 3; ++i) {
        const Vec2 c = clouds[i] + Vec2{std::sin(time * 0.5f + i * 2.0f) * 14.0f, 0.0f};
        r.ellipse(c, 52, 17, theme::kText.alpha(0.3f));
        r.ellipse(c + Vec2{-12, -12}, 26, 18, theme::kText.alpha(0.3f));
        r.ellipse(c + Vec2{20, -7}, 24, 14, theme::kText.alpha(0.3f));
    }

    // The town behind, and the ground.
    constexpr float floor = 126.0f;
    constexpr float heights[] = {66, 96, 52, 78, 40, 60, 34, 86, 54, 100, 70};
    for (int i = 0; i < 11; ++i) {
        const float x = -346.0f + i * 63.0f;
        const float tall = heights[i];
        r.rect({x, floor - tall, 54.0f, tall}, rgb(0x3F72B0));
        for (float y = floor - tall + 12.0f; y < floor - 12.0f; y += 24.0f) {
            r.rect({x + 12.0f, y, 9.0f, 9.0f}, day.window.alpha(0.55f));
            r.rect({x + 33.0f, y, 9.0f, 9.0f}, day.window.alpha(0.3f));
        }
    }
    r.rect({-354, floor, 708, 14}, rgb(0x2C4C7E));
    r.roundRect({-354, floor, 708, 38}, 25.0f, rgb(0x2C4C7E));
    r.rect({-354, floor, 708, 5}, rgb(0xFFD24A));

    // The tower, with a golden floor sliding over it.
    const Vec2 origin{-96.0f, 72.0f};
    constexpr float side = 132.0f, story = 32.0f;
    stack::Look look;
    look.grade = Grade::Perfect;  // every window lit
    look.time = time;
    for (int i = 0; i < 4; ++i) {
        look.index = i + 1;
        stack::drawIsoFloor(r, origin, 0, 0, i * story, side, side, story, look);
    }
    look.index = 5;
    look.special = Special::Gold;
    look.grade = Grade::None;
    stack::drawIsoFloor(r, origin, std::sin(time * 1.8f) * 96.0f, 0, 4 * story + 4.0f, side, side, story,
                        look);

    // The crane: its jib, and a floor swinging over a second tower.
    constexpr float jib = -134.0f, mast = 190.0f, width = 112.0f, tall = 44.0f;
    const Color steel = rgb(0xF2B233);
    for (float x = 40.0f; x < 330.0f; x += 36.0f) {
        r.line({x, jib + 16.0f}, {x + 18.0f, jib}, 4.0f, shade(steel, 0.8f));
        r.line({x + 18.0f, jib}, {x + 36.0f, jib + 16.0f}, 4.0f, shade(steel, 0.8f));
    }
    r.rect({36, jib - 3.0f, 318, 6}, steel);
    r.rect({36, jib + 14.0f, 318, 6}, steel);
    r.roundRect({mast - 22.0f, jib + 16.0f, 44, 16}, 5.0f, rgb(0x2B2F45));

    look.special = Special::None;
    look.grade = Grade::Perfect;
    for (int i = 0; i < 2; ++i) {
        look.index = i + 2;
        stack::drawFrontFloor(r, {mast, floor - tall * (i + 0.5f)}, width, tall, 0.0f, look);
    }

    const float swing = std::sin(time * 2.2f + 0.9f) * 0.36f;
    const Vec2 hook{mast, jib + 28.0f};
    const Vec2 down{std::sin(swing), std::cos(swing)};
    const Vec2 load = hook + down * 78.0f;
    const Vec2 along{down.y, -down.x};
    const Vec2 eye = hook + down * 30.0f;
    r.line(hook, eye, 4.0f, rgb(0x1C1A2C));
    r.line(eye, load - down * (tall * 0.5f) - along * (width * 0.4f), 3.0f, rgb(0x1C1A2C));
    r.line(eye, load - down * (tall * 0.5f) + along * (width * 0.4f), 3.0f, rgb(0x1C1A2C));
    r.circle(eye, 8.0f, rgb(0xE5484D));
    look.index = 5;
    look.grade = Grade::None;
    stack::drawFrontFloor(r, load, width, tall, -swing, look);

    // New neighbours floating in.
    constexpr Vec2 homes[] = {{94, 60}, {310, 34}};
    const Color balloons[] = {rgb(0xFF6B8B), rgb(0x8CF08A)};
    for (int i = 0; i < 2; ++i) {
        const Vec2 p = homes[i] + Vec2{0.0f, std::sin(time * 2.0f + i * 3.0f) * 8.0f};
        r.line(p + Vec2{0, 14}, p + Vec2{0, 36}, 2.0f, theme::kText);
        r.ellipse(p, 13, 16, balloons[i]);
        r.circle(p + Vec2{0, 40}, 6.0f, rgb(0xFFD9B8));
        r.roundRect({p.x - 6.0f, p.y + 45.0f, 12, 13}, 4.0f, shade(balloons[i], 0.6f));
    }
}

void drawEchoArt(Renderer& r, float time) {
    constexpr float floor = 96.0f;
    // Neon Harbor: its sunset, skyline and track.
    drawSky(r, rgb(0x120F36), rgb(0x6B2F73));
    constexpr float sun = 124.0f;
    r.glow({30.0f, 30.0f}, 160.0f, rgb(0xFF8A5C).alpha(0.3f));
    for (int i = 0; i < 16; ++i) {
        const float y = 30.0f - sun + i * 12.0f;
        const float dy = y + 6.0f - 30.0f;
        if (y >= floor || std::fabs(dy) >= sun) continue;
        const float half = std::sqrt(sun * sun - dy * dy);
        r.rect({30.0f - half, y, half * 2.0f, 12.5f - std::max(0.0f, (i - 7) * 0.8f)},
               mix(rgb(0xFFE38A), rgb(0xFF3D81), i / 15.0f));
    }
    constexpr float heights[] = {92, 54, 70, 30, 46, 26, 60, 40, 84, 58};
    for (int i = 0; i < 10; ++i) {
        const float x = -320.0f + i * 65.0f;
        r.rect({x, floor - heights[i], 52.0f, heights[i]}, rgb(0x1C1440));
        r.rect({x + 14.0f, floor - heights[i] + 12.0f, 12.0f, 6.0f}, rgb(0xFF8A5C).alpha(0.6f));
    }
    r.rect({-354, floor, 708, 30}, rgb(0x170F33));
    r.roundRect({-354, floor + 16.0f, 708, 52}, 25.0f, rgb(0x170F33));
    r.rect({-300, floor, 600, 4}, echoart::kReal);

    // One wall of each world: the near one is solid, the far one is not.
    r.light({87, 16}, 60, 120, echoart::kEcho.alpha(0.3f));
    r.roundRect({70, floor - 170, 34, 170}, 8, echoart::kEcho);
    for (int i = 0; i < 3; ++i) r.rect({76, floor - 150.0f + i * 52.0f, 22, 6}, theme::kText.alpha(0.5f));
    r.roundRect({190, floor - 170, 34, 170}, 8, echoart::kReal.alpha(0.1f));
    r.roundRectOutline({190, floor - 170, 34, 170}, 8, 4, echoart::kReal.alpha(0.7f));

    const float lift = std::max(0.0f, std::sin(time * 3.2f)) * 40.0f;
    const echoart::Pose pose{-92.0f, floor - lift, time * 11.0f, 0.0f, lift > 4.0f, false};
    r.push();
    r.scale(1.25f, {pose.x + 36.0f, floor});
    for (int i = 2; i >= 1; --i) {
        echoart::Pose past = pose;
        past.x -= i * 46.0f;
        past.phase -= i * 0.9f;
        echoart::afterimage(r, past, echoart::kEcho.alpha(0.36f - i * 0.11f));
    }
    echoart::runner(r, pose, 0, echoart::kReal, time, 1.0f);
    r.pop();
}

void drawOrbitArt(Renderer& r, float time) {
    // Low orbit: deep blue, a wash of nebula and a few stars.
    drawSky(r, rgb(0x050A20), rgb(0x12315C));
    r.light({-170, -20}, 170, 120, rgb(0x2D6CDF).alpha(0.22f));
    r.light({180, 50}, 160, 100, rgb(0x35C7C7).alpha(0.18f));
    constexpr Vec2 stars[] = {{-300, -110}, {-240, 40}, {-205, -60}, {-150, 118}, {-20, -125},
                              {30, 96},     {96, 126},  {215, 90},   {262, -112}, {305, 20}};
    for (const Vec2& star : stars) r.rect({star.x, star.y, 4, 4}, theme::kText.alpha(0.55f));
    OrbitPlanet home;
    home.seed = 7;
    OrbitPlanet next;
    next.type = OrbitPlanet::Type::Giant;
    next.orbit = 112.0f;
    next.seed = 3;
    const Vec2 a{-108, 46};
    const Vec2 b{112, -38};
    orbitart::planet(r, home, a, orbitart::Focus::Current, time, 1.0f, 0.0f);
    orbitart::planet(r, next, b, orbitart::Focus::Ahead, time, 1.0f, 0.0f);
    for (int i = 0; i < 3; ++i) orbitart::mote(r, {-52.0f + i * 34.0f, -56.0f - i * 22.0f}, time + i);

    const float angle = time * 2.6f;
    Vec2 from = a + fromAngle(angle) * home.orbit;
    for (int i = 1; i <= 7; ++i) {
        const Vec2 to = a + fromAngle(angle - i * 0.13f) * home.orbit;
        r.line(from, to, 15.0f - i * 1.8f, orbitart::trailColor(0, time).alpha(0.6f - i * 0.07f));
        from = to;
    }
    orbitart::ship(r, 0, a + fromAngle(angle) * home.orbit, fromAngle(angle + kPi * 0.5f), time, 1.5f);
}

void drawSnakeArt(Renderer& r, float time) {
    constexpr float cell = 48.0f;
    for (int y = 0; y < 6; ++y) {
        for (int x = 0; x < 6; ++x) {
            if ((x + y) % 2 == 0) r.rect({-144 + x * cell, -144 + y * cell, cell, cell}, theme::kSurface);
        }
    }
    const Vec2 path[] = {{-120, 120}, {-120, 24}, {-24, 24}, {-24, -72}, {72, -72}};
    for (int i = 0; i < 4; ++i) {
        r.line(path[i], path[i + 1], 34.0f, shade(theme::kSnake, 0.55f + 0.15f * i));
    }
    r.circle(path[4], 22, theme::kSnake);
    r.circle(path[4] + Vec2{6, -8}, 4.5f, theme::kBackground);
    r.circle(path[4] + Vec2{6, 8}, 4.5f, theme::kBackground);
    r.circle({120, 72}, 15.0f + std::sin(time * 4.0f) * 2.0f, theme::kDanger);
}

// The menu is a grid: more games simply add rows, and it scrolls two at a time.
constexpr int kGames = static_cast<int>(std::size(kEntries));
constexpr int kColumns = 3;
constexpr int kRowsShown = 2;
constexpr int kRows = (kGames + kColumns - 1) / kColumns;
constexpr float kCardWidth = 538.0f;
constexpr float kCardHeight = 366.0f;
constexpr float kCardGap = 33.0f;
constexpr float kArtHeight = 236.0f;
constexpr float kArtScale = 0.72f;  // the illustrations are drawn for a 340 x 320 box
constexpr float kGridTop = 214.0f;
constexpr float kLeft = 120.0f;

}  // namespace

HubScreen::HubScreen(App& app) : app_(app), selected_(lastSelected) {
    static_assert(kGames <= kMaxGames, "raise HubScreen::kMaxGames");
    focus_[selected_] = 1.0f;
    scroll_ = static_cast<float>(std::max(0, selected_ / kColumns - (kRowsShown - 1)));
}

void HubScreen::update(float dt) {
    time_ += dt;
    for (int i = 0; i < kGames; ++i) {
        focus_[i] = approach(focus_[i], i == selected_ && !onSettings_ ? 1.0f : 0.0f, 16.0f, dt);
    }
    // Scroll only as far as it takes to keep the cursor on screen.
    const int row = selected_ / kColumns;
    float first = std::round(scroll_);
    first = clampf(first, static_cast<float>(row - (kRowsShown - 1)), static_cast<float>(row));
    scroll_ = approach(scroll_, first, 14.0f, dt);
}

void HubScreen::drawCard(Renderer& r, int index) {
    const Entry& entry = kEntries[index];
    const float focus = focus_[index];
    const float row = index / kColumns - scroll_;
    // Rows beyond the page fade out as they leave.
    const float shown = saturate(1.0f - std::max(-row, row - (kRowsShown - 1)) * 1.6f);
    if (shown <= 0.0f) return;
    const Rect card{kLeft + index % kColumns * (kCardWidth + kCardGap),
                    kGridTop + row * (kCardHeight + kCardGap), kCardWidth, kCardHeight};

    r.push();
    r.fade(shown);
    r.translate(0.0f, -8.0f * focus);
    r.scale(1.0f + 0.03f * focus, {card.cx(), card.cy()});

    r.roundRect(card, theme::kRadius, mix(theme::kSurface, theme::kSurfaceHigh, focus));
    const Rect art{card.x + 14, card.y + 14, card.w - 28, kArtHeight};
    r.roundRect(art, theme::kRadius - 10, theme::kBackground);

    r.push();
    r.translate(art.cx(), art.cy());
    r.scale(kArtScale, {0.0f, 0.0f});
    const float time = focus > 0.5f ? time_ : 0.6f;  // only the focused card moves
    switch (entry.screen) {
        case ScreenId::Emberdeep: drawEmberArt(r, time); break;
        case ScreenId::JellyJar: drawJellyArt(r, time); break;
        case ScreenId::BlockStack: drawStackArt(r, time); break;
        case ScreenId::EchoRunner: drawEchoArt(r, time); break;
        case ScreenId::OrbitHop: drawOrbitArt(r, time); break;
        default: drawSnakeArt(r, time); break;
    }
    r.pop();

    r.text(TextStyle::Label, entry.name, card.x + 28, card.y + 290, theme::kText);
    r.text(TextStyle::Caption, entry.tagline, card.x + 28, card.y + 334, theme::kTextDim);
    char text[32];
    if (entry.bestKey) {
        const int best = app_.save().get(entry.bestKey);
        if (entry.screen == ScreenId::Emberdeep) {  // a time, not points
            char time[24];
            ui::bestTimeText(time, sizeof(time), best);
            std::snprintf(text, sizeof(text), "Best %s", time);
        } else {
            std::snprintf(text, sizeof(text), "Best %d", best);
        }
        r.text(TextStyle::Body, text, card.right() - 28, card.y + 290, entry.accent, Align::Right);
    }

    if (focus > 0.01f) {
        r.roundRectOutline(card, theme::kRadius, 6.0f, entry.accent.alpha(focus));
    } else {
        r.roundRectOutline(card.inset(1), theme::kRadius - 1, 2.0f, theme::kStroke);
    }
    r.pop();
}

void HubScreen::draw(Renderer& r) {
    r.text(TextStyle::Title, "Arcade Hub", kLeft, 130.0f, theme::kText);

    for (int i = 0; i < kGames; ++i) {
        if (i != selected_) drawCard(r, i);
    }
    drawCard(r, selected_);  // on top, since it grows

    // Arrows at the side say there are more rows.
    if (scroll_ > 0.5f) ui::chevron(r, {60.0f, kGridTop + 60.0f}, 30.0f, -kPi * 0.5f, theme::kTextDim);
    if (scroll_ < kRows - kRowsShown - 0.5f) {
        const float bottom = kGridTop + kRowsShown * (kCardHeight + kCardGap) - kCardGap;
        ui::chevron(r, {60.0f, bottom - 60.0f}, 30.0f, kPi * 0.5f, theme::kTextDim);
    }

    const char* labels[2] = {app_.soundEnabled() ? "Sound  On" : "Sound  Off",
                             app_.fpsEnabled() ? "Stats  On" : "Stats  Off"};
    for (int i = 0; i < 2; ++i) {
        const Rect chip{Renderer::kWidth - kLeft - 500.0f + i * 260.0f, 96.0f, 240.0f, 68.0f};
        const bool focused = onSettings_ && setting_ == i;
        r.roundRect(chip, 34.0f, focused ? theme::kSurfaceHigh : theme::kSurface);
        r.roundRectOutline(chip.inset(1), 33.0f, focused ? 4.0f : 2.0f,
                           focused ? theme::kText : theme::kStroke);
        r.text(TextStyle::Caption, labels[i], chip.cx(), chip.cy(),
               focused ? theme::kText : theme::kTextDim, Align::Center);
    }

    ui::hints(r, Renderer::kWidth * 0.5f, 1034.0f,
              {{"<>^v", "Choose"}, {"OK", "Select"}, {"BACK", "Exit"}});
}

// Settings sit above the grid: UP from the top row reaches them.
void HubScreen::onKey(Key key, bool down) {
    if (!down) return;
    Mixer& mixer = app_.mixer();
    const auto cursor = [this] { return std::make_tuple(selected_, setting_, onSettings_); };
    const auto previous = cursor();

    switch (key) {
        case Key::Left:
            if (onSettings_) setting_ = 0;
            else selected_ = std::max(0, selected_ - 1);
            break;
        case Key::Right:
            if (onSettings_) setting_ = 1;
            else selected_ = std::min(kGames - 1, selected_ + 1);
            break;
        case Key::Up:
            if (selected_ >= kColumns && !onSettings_) selected_ -= kColumns;
            else onSettings_ = true;
            break;
        case Key::Down:
            if (onSettings_) onSettings_ = false;
            else if (selected_ / kColumns < kRows - 1) selected_ = std::min(kGames - 1, selected_ + kColumns);
            break;
        case Key::Ok:
            if (!onSettings_) {
                lastSelected = selected_;
                mixer.play(Sfx::Perfect, 1.05f);
                app_.open(kEntries[selected_].screen);
            } else {
                if (setting_ == 0) app_.setSoundEnabled(!app_.soundEnabled());
                else app_.setFpsEnabled(!app_.fpsEnabled());
                app_.save().flush();
                mixer.play(Sfx::Select);
            }
            return;
        case Key::Back: app_.requestExit(); return;
        default: return;
    }
    if (previous != cursor()) mixer.play(Sfx::Select);
}
