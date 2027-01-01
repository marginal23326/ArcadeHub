// The pause screen.
#include "games/emberdeep/screen/common.h"

using namespace screenparts;

void EmberScreen::drawPause(Renderer& r) {
    if (growing_) {
        GameScreen::drawPause(r);
        return;
    }
    r.rect({-400.0f, -400.0f, Renderer::kWidth + 800.0f, Renderer::kHeight + 800.0f}, theme::kBackground);
    const Rect map{80.0f, 70.0f, 940.0f, 830.0f};
    ui::panel(r, map);
    const Rect view = chartedBounds();
    const float scale = std::min({7.0f, (map.w - 40.0f) / view.w, (map.h - 40.0f) / view.h});
    drawMap(r, {map.cx() - view.w * scale * 0.5f, map.cy() - view.h * scale * 0.5f}, scale, view, true);

    // Keepsakes held, and the little flames brought home.
    r.text(TextStyle::Caption, "KEEPSAKES", map.x, 932.0f, theme::kTextFaint);
    int held = 0;
    for (int i = 0; i < static_cast<int>(Relic::Count); ++i) {
        if (!game_.has(static_cast<Relic>(i))) continue;
        const Vec2 at{map.x + 40.0f + held++ * 92.0f, 996.0f};
        r.ellipse(at, 40.0f, 40.0f, theme::kSurface);
        ember::drawRelicIcon(r, static_cast<Relic>(i), at, 60.0f, time_);
    }
    if (!held) r.text(TextStyle::Caption, "None yet", map.x, 996.0f, theme::kTextDim);
    char found[24];
    std::snprintf(found, sizeof(found), "%d / %d", game_.wicks(), game_.world().wickCount());
    ember::drawWickIcon(r, {map.right() - 150.0f, 996.0f}, 56.0f, time_);
    r.text(TextStyle::Label, found, map.right() - 110.0f, 996.0f, theme::kText);

    const float x = 1060.0f;
    char text[64];
    r.text(TextStyle::Title, "Paused", x, 100.0f, theme::kText);
    r.text(TextStyle::Body, ember::biome(region_).name, x, 166.0f, ember::biome(region_).detail);

    ui::clockText(text, sizeof(text), game_.time());
    ui::stat(r, "TIME", text, x, 226.0f, Align::Left);
    ui::stat(r, "DEATHS", game_.deaths(), x + 220.0f, 226.0f, Align::Left);
    ui::bestTimeText(text, sizeof(text), best());
    ui::stat(r, "BEST TIME", text, x + 420.0f, 226.0f, Align::Left, accent_);

    r.text(TextStyle::Caption, "YOUR UPGRADES", x, 356.0f, theme::kTextFaint);
    int shown = 0;
    for (int i = 0; i < static_cast<int>(Perk::Mend); ++i) {
        const Perk perk = static_cast<Perk>(i);
        if (game_.level(perk) == 0) continue;
        const Vec2 at{x + 42.0f + (shown % 7) * 112.0f, 414.0f + (shown / 7) * 94.0f};
        r.ellipse(at, 43.0f, 43.0f, theme::kSurface);
        ember::drawPerkIcon(r, perk, at, 64.0f, time_);
        std::snprintf(text, sizeof(text), "%d", game_.level(perk));
        r.ellipse({at.x + 34.0f, at.y + 28.0f}, 17.0f, 17.0f, theme::kSurfaceHigh);
        r.text(TextStyle::Caption, text, at.x + 34.0f, at.y + 28.0f, theme::kText, Align::Center);
        ++shown;
    }

    r.text(TextStyle::Caption, "YOUR POWERS", x, 578.0f, theme::kTextFaint);
    int column = 0;
    for (int i = 0; i < static_cast<int>(Art::Count); ++i) {
        const Art art = static_cast<Art>(i);
        if (!game_.owns(art)) continue;
        const float cx = x + 58.0f + column++ * 142.0f;
        r.ellipse({cx, 640.0f}, 43.0f, 43.0f, theme::kSurface);
        ember::drawArtIcon(r, art, {cx, 640.0f}, 64.0f, time_);
        const char key[2] = {static_cast<char>('1' + i), '\0'};
        ember::drawKeys(r, {cx - 34.0f, 610.0f}, key, 36.0f);
        r.text(TextStyle::Caption, artInfo(art).name, cx, 706.0f, theme::kText, Align::Center, 0.86f);
    }

    r.text(TextStyle::Caption, "YOUR MOVES", x, 758.0f, theme::kTextFaint);
    for (int i = 0; i < 5; ++i) {
        const Move& move = kMoves[i];
        const bool have = (game_.abilities() & move.ability) != 0;
        const float cx = x + 72.0f + i * 170.0f;
        r.ellipse({cx, 822.0f}, 45.0f, 45.0f, theme::kSurface);
        if (!have) {
            r.text(TextStyle::Label, "?", cx, 822.0f, theme::kTextFaint, Align::Center);
            continue;
        }
        ember::drawAbilityIcon(r, move.ability, {cx, 822.0f}, 68.0f, time_);
        r.text(TextStyle::Caption, move.name, cx, 888.0f, theme::kText, Align::Center);
        ember::drawKeys(r, {cx, 934.0f}, move.keys, 36.0f);
    }

    for (int region = 0; region < kRegionCount; ++region) {
        if (!game_.mapped(region)) continue;
        r.text(TextStyle::Caption, "Grey: not explored yet", map.right() - 24.0f, map.bottom() - 28.0f,
               theme::kTextDim, Align::Right);
        break;
    }

    // What the pictures on the map are.
    const float ly = 990.0f;
    ember::drawLanternIcon(r, {x + 18.0f, ly}, 40.0f, time_);
    r.text(TextStyle::Caption, "Rest", x + 44.0f, ly, theme::kTextDim);
    drawBell(r, {x + 150.0f, ly}, 34.0f, kGlim);
    r.text(TextStyle::Caption, "Bell", x + 176.0f, ly, theme::kTextDim);
    ember::drawChestIcon(r, {x + 282.0f, ly}, 38.0f);
    r.text(TextStyle::Caption, "Chest", x + 310.0f, ly, theme::kTextDim);
    ember::drawHeart(r, {x + 434.0f, ly}, 36.0f, kThreat);
    r.text(TextStyle::Caption, "Heart", x + 460.0f, ly, theme::kTextDim);
    ember::drawGuardianIcon(r, {x + 584.0f, ly - 4.0f}, 46.0f, time_);
    r.text(TextStyle::Caption, "Boss", x + 610.0f, ly, theme::kTextDim);
    r.ellipse({x + 712.0f, ly}, 11.0f, 11.0f, theme::kText);
    r.text(TextStyle::Caption, "You", x + 734.0f, ly, theme::kTextDim);
    ui::hints(r, x + 360.0f, 1044.0f, {{"OK", "Resume"}, {"BACK", "Save and quit"}});
}
