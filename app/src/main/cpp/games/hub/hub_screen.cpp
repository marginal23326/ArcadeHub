#include "games/hub/hub_screen.h"

#include <cstdio>
#include <iterator>

#include "games/block_stack/iso_block.h"
#include "games/emberdeep/ember_art.h"
#include "games/jelly_jar/jelly_art.h"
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
    {ScreenId::Emberdeep, "Emberdeep", "Explore the living caves", theme::kEmberdeep, "DEEP_BEST"},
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

void drawEmberArt(Renderer& r, float time) {
    const ember::Biome& cave = ember::biome(0);
    r.glow({-30.0f, 20.0f}, 170.0f, theme::kEmberdeep.alpha(0.35f));
    r.rect({-160.0f, 96.0f, 320.0f, 56.0f}, cave.rock);
    r.rect({-160.0f, 96.0f, 320.0f, 10.0f}, cave.edge);
    r.roundRect({52.0f, -28.0f, 108.0f, 18.0f}, 9.0f, cave.edge);
    for (int i = 0; i < 4; ++i) {
        const float x = -150.0f + i * 92.0f;
        const Vec2 rock[3] = {{x, -150.0f}, {x + 54.0f, -150.0f}, {x + 27.0f, -100.0f + (i % 2) * 28.0f}};
        r.polygon(rock, 3, cave.rock);
    }
    ember::HeroPose pose;
    r.push();
    r.translate(-56.0f, 96.0f - std::fabs(std::sin(time * 2.4f)) * 30.0f);
    r.scale(1.5f, {0.0f, 0.0f});
    ember::drawHero(r, {0.0f, 0.0f}, pose, time);
    r.pop();
    Enemy foe;
    foe.foe = Foe::Flyer;
    foe.position = {1.7f, -1.35f + std::sin(time * 3.0f) * 0.12f};
    foe.facing = -1;
    ember::drawFoe(r, foe, 1, time);
}

void drawStackArt(Renderer& r, float time) {
    const Vec2 origin{0.0f, 20.0f};
    drawIsoBlock(r, origin, 0, 0, -55, 160, 160, 55, theme::kSurfaceHigh);
    for (int i = 0; i < 3; ++i) {
        drawIsoBlock(r, origin, 0, 0, i * 30.0f, 150.0f - i * 8, 150.0f - i * 8, 30.0f,
                     hsv(28.0f + i * 9, 0.68f, 1.0f));
    }
    drawIsoBlock(r, origin, std::sin(time * 1.8f) * 80.0f, 0, 90, 126, 126, 30,
                 hsv(55.0f, 0.68f, 1.0f));
}

void drawEchoArt(Renderer& r, float time) {
    r.translate(0.0f, -50.0f);  // keeps the reflection inside the art panel
    r.rect({-170, 70, 340, 4}, theme::kEchoRunner);
    const float lift = std::max(0.0f, std::sin(time * 3.2f)) * 46.0f;
    r.roundRect({-110, 12 - lift, 58, 58}, 14, theme::kText);
    r.roundRect({-110, 82 + lift, 58, 58}, 14, theme::kEchoRunner.alpha(0.25f));
    r.roundRect({0, -80, 34, 150}, 8, theme::kEchoRunner.alpha(0.18f));
    r.roundRectOutline({0, -80, 34, 150}, 8, 4, theme::kEchoRunner);
    r.roundRect({100, -80, 34, 150}, 8, theme::kText);
}

void drawOrbitArt(Renderer& r, float time) {
    const Vec2 a{-62, 72};
    const Vec2 b{70, -64};
    r.ring(a, 66, 3, theme::kStroke);
    r.ring(b, 66, 3, theme::kOrbitHop.alpha(0.7f));
    r.circle(a, 26, theme::kSurfaceHigh);
    r.circle(b, 26, theme::kOrbitHop);
    const Vec2 ship = a + fromAngle(time * 2.6f) * 66.0f;
    for (int i = 5; i >= 1; --i) {
        r.circle(a + fromAngle(time * 2.6f - i * 0.16f) * 66.0f, 11.0f - i * 1.4f,
                 theme::kOrbitHop.alpha(0.6f - i * 0.09f));
    }
    r.circle(ship, 12, theme::kText);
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
        std::snprintf(text, sizeof(text), "Best %d", app_.save().get(entry.bestKey));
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
    const int previous = selected_ + setting_ * 100 + (onSettings_ ? 1000 : 0);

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
    if (previous != selected_ + setting_ * 100 + (onSettings_ ? 1000 : 0)) mixer.play(Sfx::Select);
}
