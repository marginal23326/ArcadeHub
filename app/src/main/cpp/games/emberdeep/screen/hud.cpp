// Hearts, gems, the hotbar, boss bar, toasts and key hints.
#include "games/emberdeep/screen/common.h"

using namespace screenparts;

void EmberScreen::drawHotbar(Renderer& r) {
    constexpr float size = 92.0f, step = 104.0f;
    const float top = 956.0f;
    // Only the powers held, packed together: no gaps to hint at the others.
    int shown = 0;
    for (int i = 0; i < static_cast<int>(Art::Count); ++i) {
        const Art art = static_cast<Art>(i);
        if (!game_.owns(art)) continue;
        const Rect slot{40.0f + shown++ * step, top, size, size};
        const bool ready = game_.canCast(art);
        r.roundRect(slot, 20.0f, theme::kBackground.alpha(0.78f));
        r.roundRectOutline(slot.inset(1.0f), 19.0f, ready ? 4.0f : 2.0f,
                           ready ? artColor(art) : theme::kStroke);
        r.push();
        r.fade(ready ? 1.0f : 0.38f);
        ember::drawArtIcon(r, art, {slot.cx(), slot.cy() - 5.0f}, 56.0f, time_);
        r.pop();
        const int cost = artInfo(art).cost;
        for (int p = 0; p < cost; ++p) {
            r.roundRect({slot.cx() + (p - cost * 0.5f) * 22.0f + 2.0f, slot.bottom() - 15.0f, 18.0f, 8.0f}, 4.0f,
                        ready ? kFire : theme::kTextFaint);
        }
        char key[2] = {static_cast<char>('1' + i), '\0'};
        r.ellipse({slot.x + 12.0f, slot.y + 4.0f}, 18.0f, 18.0f, theme::kSurfaceHigh);
        r.text(TextStyle::Caption, key, slot.x + 12.0f, slot.y + 4.0f, theme::kText, Align::Center);
    }
}

void EmberScreen::drawHud(Renderer& r) {
    if (phase_ == Phase::Over || growing_) return;
    char text[64];
    const Hero& hero = game_.hero();

    for (int i = 0; i < game_.maxHp(); ++i) {
        const Vec2 at{62.0f + i * 50.0f, 74.0f};
        ember::drawHeart(r, at + Vec2{0.0f, 3.0f}, 46.0f, theme::kBackground.alpha(0.7f));
        ember::drawHeart(r, at, 40.0f, i < hero.hp ? kThreat : theme::kSurfaceHigh);
    }
    for (int i = 0; i < EmberGame::kPips; ++i) {
        const Rect pip{40.0f + i * 82.0f, 112.0f, 74.0f, 20.0f};
        const float fill = saturate(game_.charge() - i);
        r.roundRect(pip.inset(-3.0f), 13.0f, theme::kBackground.alpha(0.75f));
        r.roundRect(pip, 10.0f, theme::kSurfaceHigh);
        if (fill > 0.05f) {
            r.roundRect({pip.x, pip.y, std::max(20.0f, pip.w * fill), pip.h}, 10.0f,
                        fill >= 1.0f ? kFire : kFire.alpha(0.55f));
        }
    }
    ember::drawGem(r, {52.0f, 170.0f}, 34.0f);
    std::snprintf(text, sizeof(text), "%d", game_.glim());
    r.text(TextStyle::Label, text, 78.0f, 170.0f, theme::kText);
    for (int i = 0; i < World::kEmbersNeeded; ++i) {
        const Vec2 at{226.0f + i * 34.0f, 170.0f};
        r.ellipse(at, 15.0f, 15.0f, theme::kBackground.alpha(0.8f));
        if (i < game_.embers()) ember::drawFlame(r, {at.x, at.y + 10.0f}, 18.0f, time_ + i, kFire, kFireHot);
        else r.ring(at, 10.0f, 3.0f, theme::kStroke);
    }

    // Minimap: the caves around the hero.
    constexpr float kScale = 3.5f;
    const Rect panel{Renderer::kWidth - 360.0f, 40.0f, 320.0f, 190.0f};
    r.roundRect(panel, 16.0f, theme::kBackground.alpha(0.72f));
    const Rect view{hero.position.x - (panel.w - 20.0f) / kScale * 0.5f,
                    hero.position.y - (panel.h - 20.0f) / kScale * 0.5f, (panel.w - 20.0f) / kScale,
                    (panel.h - 20.0f) / kScale};
    drawMap(r, {panel.x + 10.0f, panel.y + 10.0f}, kScale, view, false);
    r.text(TextStyle::Caption, "0 Map", panel.right(), panel.bottom() + 28.0f, theme::kTextDim, Align::Right);

    drawHotbar(r);

    const Boss& boss = game_.boss();
    if (toastTime_ > 0.0f && !banner_.open && !game_.choosing()) {
        const float alpha = saturate(toastTime_ * 2.0f) * saturate((2.6f - toastTime_) * 6.0f);
        const float y = 232.0f;
        r.text(TextStyle::Heading, toast_, 963.0f, y + 3.0f, theme::kBackground.alpha(alpha * 0.85f), Align::Center);
        r.text(TextStyle::Heading, toast_, 960.0f, y, toastColor_.alpha(alpha), Align::Center);
    }

    // What the buttons do here.
    constexpr float kHintX = 1320.0f, kHintY = 1016.0f;
    if (!travel_ && !banner_.open && !game_.choosing() && !boss.active() && !game_.dead()) {
        if (game_.atWaystone() >= 0 && game_.waystonesLit() > 1) {
            ui::hints(r, kHintX, kHintY, {{"v", "Ring to travel"}}, theme::kText);
        } else if (game_.atMapmaker()) {
            std::snprintf(text, sizeof(text), "Buy map (%d gems)", EmberGame::kMapCost);
            ui::hints(r, kHintX, kHintY, {{"v", text}}, theme::kText);
        } else if (game_.atLantern()) {
            std::snprintf(text, sizeof(text), "Upgrade (%d gems)", game_.kindleCost());
            if (game_.glim() < game_.kindleCost()) {
                std::snprintf(text, sizeof(text), "Rest (upgrade: %d gems)", game_.kindleCost());
            }
            if (!game_.canUpgrade()) std::snprintf(text, sizeof(text), "Rest");
            ui::hints(r, kHintX, kHintY, {{"v", text}}, theme::kText);
        } else if (game_.time() < 25.0f) {
            ui::hints(r, kHintX, kHintY, {{"<>", "Walk"}, {"OK", "Jump"}, {"v", "Drop"}, {"BACK", "Map"}}, theme::kText);
        }
    }

    if (game_.dead()) {
        r.rect({-400.0f, -400.0f, Renderer::kWidth + 800.0f, Renderer::kHeight + 800.0f}, theme::kBackground.alpha(0.6f));
        r.text(TextStyle::Title, "Your flame went out", 960.0f, 480.0f, kThreat, Align::Center);
        if (game_.shade().glim > 0) {
            std::snprintf(text, sizeof(text), "Your %d gems wait where you fell", game_.shade().glim);
            r.text(TextStyle::Body, text, 960.0f, 570.0f, kGlim, Align::Center);
        }
    }
    if (travel_) drawTravel(r);
    if (banner_.open) drawBanner(r);
    else if (game_.choosing()) drawChoices(r);
}
