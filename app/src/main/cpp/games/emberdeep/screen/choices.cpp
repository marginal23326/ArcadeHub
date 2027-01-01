// The upgrade choice: arched shrine cards, each lit in the colour of its gift.
#include "games/emberdeep/screen/common.h"

using namespace screenparts;

namespace {

// In Perk order.
constexpr uint32_t kHue[static_cast<int>(Perk::Count)] = {
    0xFFC857, 0xFF7A45, 0xC8F25A, 0x7FD8FF, 0xB48CFF, 0xE56BD8,  // weapons
    0xFF5C74, 0x6FE08A, 0x4FE0D0, 0xFF6FB0, 0x6FA8FF, 0xFFA23A,  // boosts
    0xFF8FA0};
constexpr Color kNight = rgb(0x0B0A14);
constexpr Color kGilt = rgb(0xE9C984);
constexpr int kOutline = 24;

// A card with a pointed arch for a head and cut corners at its foot, grown by `g`.
void outline(const Rect& card, float g, Vec2 (&p)[kOutline]) {
    const Rect a = card.inset(-g);
    const float arch = 118.0f, cut = 30.0f;
    int n = 0;
    p[n++] = {a.x + cut, a.bottom()};
    p[n++] = {a.x, a.bottom() - cut};
    const Vec2 left{a.x, a.y + arch}, bend{a.x, a.y + arch * 0.22f}, top{a.cx(), a.y};
    for (int i = 0; i <= 9; ++i) {
        const float t = i / 9.0f;
        p[n++] = lerp(lerp(left, bend, t), lerp(bend, top, t), t);
    }
    for (int i = 10; i >= 1; --i) p[n++] = {a.x + a.right() - p[i + 1].x, p[i + 1].y};
    p[n++] = {a.right(), a.bottom() - cut};
    p[n++] = {a.right() - cut, a.bottom()};
}

void shade(Renderer& r, const Rect& card, Color head, Color foot) {
    Vec2 p[kOutline];
    outline(card, 0.0f, p);
    const Vec2 mid{card.cx(), card.cy()};
    auto at = [&](Vec2 v) { return mix(head, foot, saturate((v.y - card.y) / card.h)); };
    for (int i = 0; i < kOutline; ++i) {
        const Vec2 next = p[(i + 1) % kOutline];
        const Vec2 quad[4] = {mid, p[i], next, next};
        const Color colors[4] = {at(mid), at(p[i]), at(next), at(next)};
        r.shadedQuad(quad, colors);
    }
}

void edge(Renderer& r, const Rect& card, float g, Color color) {
    Vec2 p[kOutline];
    outline(card, g, p);
    r.polygon(p, kOutline, color);
}

void diamond(Renderer& r, Vec2 c, float rx, float ry, Color color) {
    r.quad({c.x, c.y - ry}, {c.x + rx, c.y}, {c.x, c.y + ry}, {c.x - rx, c.y}, color);
}

void fitted(Renderer& r, TextStyle style, const char* text, float x, float y, float room, Color color) {
    const float wide = r.textWidth(style, text);
    r.text(style, text, x, y, color, Align::Center, wide > room ? room / wide : 1.0f);
}

}  // namespace

void EmberScreen::drawChoices(Renderer& r) {
    const int count = game_.choiceCount();
    constexpr float width = 420.0f, height = 610.0f, gap = 70.0f, top = 252.0f;
    const float left = 960.0f - (count * width + (count - 1) * gap) * 0.5f;

    r.rect({-400.0f, -400.0f, Renderer::kWidth + 800.0f, Renderer::kHeight + 800.0f}, kNight.alpha(0.86f));
    for (int i = 0; i < count; ++i) {  // each gift throws its light on the dark
        const Color hue = rgb(kHue[static_cast<int>(game_.choice(i))]);
        const Vec2 at{left + i * (width + gap) + width * 0.5f, top + height * 0.4f};
        r.glow(at, 460.0f, hue.alpha(0.07f + 0.17f * cardFocus_[i]));
    }

    const char* title = "Pick one upgrade";
    r.text(TextStyle::Title, title, 960.0f, 138.0f, theme::kText, Align::Center);
    for (const float side : {-1.0f, 1.0f}) {
        const float x = 960.0f + side * (r.textWidth(TextStyle::Title, title) * 0.5f + 44.0f);
        diamond(r, {x, 138.0f}, 13.0f, 18.0f, kGilt);
        diamond(r, {x + side * 30.0f, 138.0f}, 6.0f, 9.0f, kGilt.alpha(0.7f));
        r.triangle({x + side * 46.0f, 134.0f}, {x + side * 260.0f, 138.0f}, {x + side * 46.0f, 142.0f}, kGilt.alpha(0.6f));
    }

    char text[32];
    for (int i = 0; i < count; ++i) {
        const Perk perk = game_.choice(i);
        const PerkInfo& info = perkInfo(perk);
        const Color hue = rgb(kHue[static_cast<int>(perk)]);
        const float f = cardFocus_[i];
        // Dealt one after another from below.
        const float dealt = saturate((choiceTime_ - i * 0.07f) / 0.3f);
        const Rect card{left + i * (width + gap), top, width, height};
        const float cx = card.cx();

        r.push();
        r.fade(dealt);
        r.translate(0.0f, (1.0f - easeOutCubic(dealt)) * 170.0f - 18.0f * f);
        r.scale(0.96f + 0.09f * f, {cx, card.cy()});

        edge(r, card, 18.0f + 3.0f * std::sin(time_ * 4.0f), hue.alpha(0.16f * f));
        edge(r, card, 10.0f, hue.alpha(0.3f * f));
        edge(r, card, 5.0f, mix(rgb(0x4A4458), hue, 0.25f + 0.75f * f));
        shade(r, card, mix(rgb(0x1B1830), hue, 0.34f), rgb(0x100E1C));
        // A gilt line set inside the rim.
        Vec2 inner[kOutline];
        outline(card, -15.0f, inner);
        for (int k = 0; k < kOutline; ++k) r.line(inner[k], inner[(k + 1) % kOutline], 2.5f, mix(rgb(0x5A5064), kGilt, f));
        for (const float side : {-1.0f, 1.0f}) {
            diamond(r, {cx + side * (width * 0.5f - 15.0f), card.y + 320.0f}, 7.0f, 14.0f, mix(rgb(0x5A5064), kGilt, f));
        }

        // The gift in its halo.
        const Vec2 icon{cx, card.y + 214.0f};
        for (int k = 0; k < 16; ++k) {
            const float a = k * kTau / 16 + time_ * 0.25f;
            const float reach = (k % 2 ? 150.0f : 178.0f) * (0.85f + 0.15f * f);
            r.triangle(icon, icon + fromAngle(a - 0.09f) * reach, icon + fromAngle(a + 0.09f) * reach,
                       hue.alpha(0.07f + 0.1f * f));
        }
        r.glow(icon, 170.0f, hue.alpha(0.25f + 0.3f * f));
        r.circle(icon, 106.0f, hue);
        r.circle(icon, 100.0f, kNight);
        r.circle(icon, 90.0f, mix(kNight, hue, 0.14f));
        for (int k = 0; k < 4; ++k) {
            const float a = k * kTau / 4 + time_ * (0.4f + 0.9f * f);
            r.arc(icon, 121.0f, 4.0f, a, 0.8f, hue.alpha(0.35f + 0.55f * f), true);
            diamond(r, icon + fromAngle(a + 1.18f) * 121.0f, 6.0f, 6.0f, kGilt.alpha(0.5f + 0.5f * f));
        }
        ember::drawPerkIcon(r, perk, icon, 144.0f + 10.0f * f + 4.0f * f * std::sin(time_ * 3.0f), time_);

        // Name, on a banner that overhangs the card.
        const float ny = card.y + 386.0f;
        auto banner = [&](float g, Color color) {
            const Vec2 p[6] = {{card.x - 20.0f - g, ny},        {card.x + 18.0f, ny - 40.0f - g},
                               {card.right() - 18.0f, ny - 40.0f - g}, {card.right() + 20.0f + g, ny},
                               {card.right() - 18.0f, ny + 40.0f + g}, {card.x + 18.0f, ny + 40.0f + g}};
            r.polygon(p, 6, color);
        };
        banner(4.0f, mix(rgb(0x5A5064), hue, 0.3f + 0.7f * f));
        banner(0.0f, mix(kNight, hue, 0.2f + 0.16f * f));
        fitted(r, TextStyle::Label, info.name, cx, ny, width - 60.0f, theme::kText);

        const bool mend = perk == Perk::Mend;
        const char* kind = mend ? "HEAL" : static_cast<int>(perk) <= static_cast<int>(Perk::Bombs) ? "WEAPON" : "BOOST";
        r.text(TextStyle::Caption, kind, cx, card.y + 456.0f, hue, Align::Center);
        fitted(r, TextStyle::Caption, info.text, cx, card.y + 508.0f, width - 56.0f, theme::kText);

        // A gem for each level: those you have, and the one this adds, pulsing.
        const int level = game_.level(perk);
        if (!mend) {
            const float step = std::min(44.0f, 300.0f / info.max);
            for (int n = 0; n < info.max; ++n) {
                const Vec2 at{cx + (n - (info.max - 1) * 0.5f) * step, card.y + 564.0f};
                diamond(r, at, 16.0f, 19.0f, n <= level ? kGilt : rgb(0x4A4458));
                diamond(r, at, 11.0f, 14.0f, n < level ? hue : kNight);
                if (n == level) {
                    const float pulse = 0.5f + 0.5f * std::sin(time_ * 6.0f);
                    r.glow(at, 30.0f, hue.alpha(0.4f + 0.5f * pulse));
                    diamond(r, at, 11.0f, 14.0f, mix(hue, theme::kText, pulse));
                }
            }
        }

        // The seal at the head: new, or the level it brings.
        const Vec2 seal{cx, card.y + 34.0f};
        if (!mend) {
            const bool fresh = level == 0;
            if (fresh) {
                r.glow(seal, 80.0f, theme::kGold.alpha(0.5f));
                for (int k = 0; k < 12; ++k) {
                    const float a = k * kTau / 12 - time_ * 0.6f;
                    r.triangle(seal + fromAngle(a - 0.3f) * 38.0f, seal + fromAngle(a) * 56.0f,
                               seal + fromAngle(a + 0.3f) * 38.0f, theme::kGold);
                }
            }
            r.circle(seal, 43.0f, fresh ? theme::kGold : kGilt);
            r.circle(seal, 37.0f, fresh ? theme::kGold : kNight);
            if (fresh) std::snprintf(text, sizeof(text), "NEW");
            else std::snprintf(text, sizeof(text), "LV %d", level + 1);
            fitted(r, TextStyle::Caption, text, seal.x, seal.y, 66.0f, fresh ? kNight : theme::kText);
        }

        if (f > 0.01f) {  // sparks rising around the one under the cursor
            for (int k = 0; k < 18; ++k) {
                const float t = std::fmod(time_ * (0.22f + 0.03f * (k % 4)) + k * 0.381f, 1.0f);
                const Vec2 at{card.x - 16.0f + std::fmod(k * 97.0f, width + 32.0f) + std::sin(time_ * 2.0f + k) * 10.0f,
                              card.bottom() - t * height * 0.9f};
                const float glint = f * std::sin(t * kPi);
                r.glow(at, 14.0f, hue.alpha(0.8f * glint));
                r.circle(at, 2.5f, theme::kText.alpha(glint));
            }
        }
        edge(r, card, 5.0f, kNight.alpha(0.3f * (1.0f - f)));  // the others wait in shadow

        std::snprintf(text, sizeof(text), "%d", i + 1);
        const Vec2 key{cx, card.bottom() + 2.0f};
        diamond(r, key, 36.0f, 34.0f, mix(rgb(0x5A5064), kGilt, f));
        diamond(r, key, 30.0f, 28.0f, kNight);
        r.text(TextStyle::Caption, text, key.x, key.y, theme::kText, Align::Center);
        r.pop();
    }
    ui::hints(r, 960.0f, 968.0f, {{"<>", "Choose"}, {"OK", "Take"}});
}
