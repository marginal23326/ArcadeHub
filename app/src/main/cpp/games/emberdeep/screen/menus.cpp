// Title, ready and game over screens.
#include "games/emberdeep/screen/common.h"

using namespace screenparts;

namespace {

constexpr float kTitleX = 1390.0f, kTitleY = 700.0f;  // the flame on the title screen

}  // namespace

// The mountain's mouth, drifting slowly past a waiting flame.
void EmberScreen::drawTitle(Renderer& r) {
    const ember::Biome& moss = ember::biome(0);
    const Vec2 drift{40.0f + std::sin(time_ * 0.07f) * 6.0f, 20.0f};
    ember::drawBackdrop(r, drift, moss, moss, 1.0f, time_);
    const Vec2 at{kTitleX, kTitleY};
    r.light({at.x, at.y - 90.0f}, 520.0f, 420.0f, kFire.alpha(0.2f));
    // A mossy crag for it to burn on.
    const Vec2 crag[7] = {{at.x - 270.0f, at.y + 30.0f}, {at.x + 270.0f, at.y + 30.0f}, {at.x + 218.0f, at.y + 92.0f},
                          {at.x + 96.0f, at.y + 118.0f}, {at.x + 20.0f, at.y + 196.0f}, {at.x - 104.0f, at.y + 126.0f},
                          {at.x - 226.0f, at.y + 104.0f}};
    r.polygon(crag, 7, moss.rock);
    r.roundRect({at.x - 286.0f, at.y + 12.0f, 572.0f, 34.0f}, 17.0f, moss.leaf);
    for (int i = 0; i < 12; ++i) {  // tufts
        const Vec2 tuft{at.x - 262.0f + i * 47.0f, at.y + 14.0f};
        const float lean = std::sin(time_ * 1.3f + i * 1.7f) * 4.0f;
        const Vec2 blade[3] = {{tuft.x - 9.0f, tuft.y + 4.0f}, {tuft.x + lean, tuft.y - 14.0f - (i % 3) * 7.0f},
                               {tuft.x + 9.0f, tuft.y + 4.0f}};
        r.polygon(blade, 3, moss.leafTip);
    }
    ember::drawFlame(r, {at.x, at.y + 16.0f}, 190.0f, time_, kFire, kFireHot);
    ember::drawForeground(r, drift, moss, moss, 1.0f, time_);
}

void EmberScreen::drawReady(Renderer& r) {
    const Rect card = drawTitleCard(r, "Bring the fire back to the mountain.");
    char fastest[24];
    ui::bestTimeText(fastest, sizeof(fastest), best());
    ui::stat(r, "BEST TIME", fastest, card.x + 56.0f, card.y + 300.0f, Align::Left, accent_, TextStyle::Title);

    const char* rows[5] = {"You attack all by yourself",
                           "OK jumps, DOWN drops down",
                           "Rest at lanterns to get stronger",
                           "Number keys use your powers",
                           "Beat 3 of 4 bosses to open the last door"};
    // A saved run adds a second button, so the tips close up to clear it.
    const bool saved = EmberGame::hasSave(app_.save());
    const float step = saved ? 46.0f : 52.0f;
    float y = card.y + (saved ? 414.0f : 448.0f);
    for (int i = 0; i < 5; ++i, y += step) {
        const Vec2 at{card.x + 72.0f, y};
        switch (i) {
            case 0: ember::drawPerkIcon(r, Perk::Blade, at, 44.0f, time_); break;
            case 1: ember::drawKeys(r, at, "O", 30.0f); break;
            case 2: ember::drawLanternIcon(r, at, 46.0f, time_); break;
            case 3: ember::drawArtIcon(r, Art::Flare, at, 46.0f, time_); break;
            default: ember::drawGuardianIcon(r, {at.x, at.y - 4.0f}, 50.0f, time_); break;
        }
        r.text(TextStyle::Caption, rows[i], card.x + 112.0f, y, theme::kText);
    }

    const Rect button{card.x + 56.0f, card.bottom() - 188.0f, card.w - 112.0f, 88.0f};
    if (!saved) {
        r.roundRect(button, 22.0f, accent_);
        r.text(TextStyle::Label, "Press OK to play", button.cx(), button.cy(), theme::kBackground, Align::Center);
        ui::hints(r, card.cx(), card.bottom() - 48.0f, {{"BACK", "Menu"}});
        return;
    }
    const char* labels[2] = {"Continue", confirmErase_ ? "OK again to erase your run" : "New game"};
    for (int i = 0; i < 2; ++i) {
        const Rect b{button.x, button.y - 104.0f + i * 104.0f, button.w, button.h};
        const bool focused = menu_ == i;
        r.roundRect(b, 22.0f, focused ? (i == 1 && confirmErase_ ? theme::kDanger : accent_) : theme::kSurfaceHigh);
        r.text(TextStyle::Label, labels[i], b.cx(), b.cy(), focused ? theme::kBackground : theme::kTextDim, Align::Center);
    }
    ui::hints(r, card.cx(), card.bottom() - 48.0f, {{"^v", "Choose"}, {"OK", "Start"}, {"BACK", "Menu"}});
}

void EmberScreen::drawOver(Renderer& r) {
    const Rect card = drawModal(r, 760.0f, 640.0f);
    char text[64];
    ember::drawFlame(r, {card.cx(), card.y + 170.0f}, 90.0f, time_, kFire, kFireHot);
    r.text(TextStyle::Heading, "You win!", card.cx(), card.y + 232.0f, theme::kText, Align::Center);
    ui::clockText(text, sizeof(text), game_.time());
    r.text(TextStyle::Display, text, card.cx(), card.y + 346.0f, accent_, Align::Center);
    if (newBest_) {
        r.text(TextStyle::Body, "NEW BEST TIME", card.cx(), card.y + 436.0f, theme::kGold, Align::Center);
    } else {
        char fastest[24];
        ui::bestTimeText(fastest, sizeof(fastest), best());
        std::snprintf(text, sizeof(text), "Best %s", fastest);
        r.text(TextStyle::Body, text, card.cx(), card.y + 436.0f, theme::kTextDim, Align::Center);
    }
    std::snprintf(text, sizeof(text), "Deaths %d", game_.deaths());
    r.text(TextStyle::Body, text, card.cx(), card.y + 496.0f, theme::kTextDim, Align::Center);
    if (phaseTime_ >= kRetryDelay) {
        ui::hints(r, card.cx(), card.bottom() - 56.0f, {{"OK", "New game"}, {"BACK", "Title"}});
    }
}
