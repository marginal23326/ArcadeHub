#include "ui/widgets.h"

#include <cstdio>
#include <cstring>

namespace ui {

void panel(Renderer& r, const Rect& area, Color fill) {
    r.roundRect(area, theme::kRadius, fill);
    r.roundRectOutline(area.inset(1.0f), theme::kRadius - 1.0f, 2.0f, theme::kStroke);
}

void chevron(Renderer& r, Vec2 center, float size, float angle, Color color) {
    const Vec2 forward = fromAngle(angle);
    const Vec2 side{-forward.y, forward.x};
    const Vec2 tip = center + forward * (size * 0.5f);
    const Vec2 back = center - forward * (size * 0.5f);
    r.triangle(tip, back + side * (size * 0.6f), back - side * (size * 0.6f), color);
}

namespace {

bool isArrowKey(const char* key) { return key[0] == '<' || key[0] == '^' || key[0] == 'v'; }

float keyCapWidth(const Renderer& r, const char* key) {
    if (isArrowKey(key)) return std::strlen(key) * 26.0f + 24.0f;
    return r.textWidth(TextStyle::Caption, key) + 32.0f;
}

void keyCap(Renderer& r, float x, float y, const char* key) {
    const float width = keyCapWidth(r, key);
    const Rect cap{x, y - 22.0f, width, 44.0f};
    r.roundRect(cap, 12.0f, theme::kSurfaceHigh);
    if (!isArrowKey(key)) {
        r.text(TextStyle::Caption, key, cap.cx(), y, theme::kText, Align::Center);
        return;
    }
    float cx = x + 12.0f + 13.0f;
    for (const char* c = key; *c; ++c, cx += 26.0f) {
        const float angle = *c == '<' ? kPi : *c == '>' ? 0.0f : *c == '^' ? -kPi * 0.5f : kPi * 0.5f;
        chevron(r, {cx, y}, 14.0f, angle, theme::kText);
    }
}

constexpr float kCapGap = 14.0f;
constexpr float kItemGap = 48.0f;

}  // namespace

void hints(Renderer& r, float centerX, float y, std::initializer_list<Hint> items, Color labelColor) {
    float total = 0.0f;
    for (const Hint& hint : items) {
        total += keyCapWidth(r, hint.key) + kCapGap + r.textWidth(TextStyle::Caption, hint.label);
    }
    total += kItemGap * (items.size() > 0 ? items.size() - 1 : 0);

    float x = centerX - total * 0.5f;
    for (const Hint& hint : items) {
        keyCap(r, x, y, hint.key);
        x += keyCapWidth(r, hint.key) + kCapGap;
        r.text(TextStyle::Caption, hint.label, x, y, labelColor);
        x += r.textWidth(TextStyle::Caption, hint.label) + kItemGap;
    }
}

void selector(Renderer& r, const Rect& area, std::string_view label, std::string_view value,
              bool focused, Color accent) {
    r.roundRect(area, 20.0f, focused ? theme::kSurfaceHigh : theme::kSurface);
    if (focused) r.roundRectOutline(area.inset(2.0f), 18.0f, 4.0f, accent);

    const float y = area.cy();
    r.text(TextStyle::Body, label, area.x + 32.0f, y, focused ? theme::kText : theme::kTextDim);

    const float valueCenter = area.right() - 190.0f;
    r.text(TextStyle::Label, value, valueCenter, y, theme::kText, Align::Center);
    const Color arrows = focused ? accent : theme::kTextFaint;
    chevron(r, {valueCenter - 140.0f, y}, 18.0f, kPi, arrows);
    chevron(r, {valueCenter + 140.0f, y}, 18.0f, 0.0f, arrows);
}

void stat(Renderer& r, std::string_view label, std::string_view value, float x, float y,
          Align align, Color valueColor, TextStyle style) {
    r.text(TextStyle::Caption, label, x, y, theme::kTextFaint, align);
    r.text(style, value, x, y + 52.0f, valueColor, align);
}

void stat(Renderer& r, std::string_view label, int value, float x, float y, Align align,
          Color valueColor, TextStyle style) {
    char text[16];
    std::snprintf(text, sizeof(text), "%d", value);
    stat(r, label, text, x, y, align, valueColor, style);
}

void clockText(char* out, size_t size, float seconds) {
    const int t = static_cast<int>(seconds);
    if (t >= 3600) std::snprintf(out, size, "%d:%02d:%02d", t / 3600, t / 60 % 60, t % 60);
    else std::snprintf(out, size, "%d:%02d", t / 60, t % 60);
}

void bestTimeText(char* out, size_t size, int milliseconds) {
    if (milliseconds > 0) clockText(out, size, milliseconds / 1000.0f);
    else std::snprintf(out, size, "--:--");
}

}  // namespace ui
