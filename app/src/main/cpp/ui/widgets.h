#pragma once

#include <initializer_list>
#include <string_view>

#include "gfx/renderer.h"
#include "ui/theme.h"

namespace ui {

// A remote button and what it does. Keys: "OK", "BACK", or the arrow sets
// "<>", "^v", "^", "v".
struct Hint {
    const char* key;
    const char* label;
};

void panel(Renderer& r, const Rect& area, Color fill = theme::kSurface);
void chevron(Renderer& r, Vec2 center, float size, float angle, Color color);
// Centred row of button hints.
void hints(Renderer& r, float centerX, float y, std::initializer_list<Hint> items,
           Color labelColor = theme::kTextDim);
// Label on the left, "< value >" on the right.
void selector(Renderer& r, const Rect& area, std::string_view label, std::string_view value,
              bool focused, Color accent);
// Small caption above a large value.
void stat(Renderer& r, std::string_view label, std::string_view value, float x, float y,
          Align align, Color valueColor = theme::kText, TextStyle style = TextStyle::Heading);
void stat(Renderer& r, std::string_view label, int value, float x, float y, Align align,
          Color valueColor = theme::kText, TextStyle style = TextStyle::Heading);

// A duration as m:ss, or h:mm:ss from an hour up.
void clockText(char* out, size_t size, float seconds);
// A best time saved in milliseconds; --:-- while there is none.
void bestTimeText(char* out, size_t size, int milliseconds);

}  // namespace ui
