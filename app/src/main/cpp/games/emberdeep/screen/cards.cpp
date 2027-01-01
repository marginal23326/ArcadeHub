// The "you got something" card.
#include "games/emberdeep/screen/common.h"

using namespace screenparts;

namespace {

const Move& moveFor(int bit) {
    for (const Move& move : kMoves) {
        if (move.ability == bit) return move;
    }
    return kMoves[0];
}

}  // namespace

void EmberScreen::drawBanner(Renderer& r) {
    const Rect card = drawModal(r, 900.0f, 580.0f);
    const float cx = card.cx();
    const Vec2 icon{cx, card.y + 156.0f};
    const char* name;
    const char* how;
    const char* keys = nullptr;
    char number[2] = {};
    r.glow(icon, 170.0f, kGlim.alpha(0.35f));
    r.ellipse(icon, 104.0f, 104.0f, theme::kBackground);
    if (banner_.relic >= 0) {
        const Relic relic = static_cast<Relic>(banner_.relic);
        name = relicInfo(relic).name;
        how = relicInfo(relic).text;
        ember::drawRelicIcon(r, relic, icon, 150.0f, time_);
    } else if (banner_.art >= 0) {
        const Art art = static_cast<Art>(banner_.art);
        name = artInfo(art).name;
        how = artInfo(art).text;
        number[0] = static_cast<char>('1' + banner_.art);
        keys = number;
        ember::drawArtIcon(r, art, icon, 150.0f, time_);
    } else if (banner_.ability == 0) {
        name = perkInfo(Perk::Heart).name;
        how = perkInfo(Perk::Heart).text;
        ember::drawPerkIcon(r, Perk::Heart, icon, 150.0f, time_);
    } else {
        const Move& move = moveFor(banner_.ability);
        name = move.name;
        how = move.how;
        keys = move.keys;
        ember::drawAbilityIcon(r, move.ability, icon, 150.0f, time_);
    }
    r.text(TextStyle::Title, name, cx, card.y + 306.0f, theme::kText, Align::Center);
    r.text(TextStyle::Body, how, cx, card.y + 372.0f, theme::kTextDim, Align::Center);
    if (keys) ember::drawKeys(r, {cx, card.y + 446.0f}, keys, 64.0f);
    if (banner_.age > 0.7f) ui::hints(r, cx, card.bottom() - 40.0f, {{"OK", "Continue"}});
}
