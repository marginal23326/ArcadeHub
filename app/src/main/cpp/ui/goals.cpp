#include "ui/goals.h"

#include <cstdio>

#include "ui/theme.h"

int Goals::completed(const SaveData& save) const {
    int bits = save.get(key_);
    int n = 0;
    for (int i = 0; i < count_; ++i) n += (bits >> i) & 1;
    return n;
}

int Goals::open(const SaveData& save, int (&indices)[kOpen]) const {
    const int bits = save.get(key_);
    int n = 0;
    for (int i = 0; i < count_ && n < kOpen; ++i) {
        if (!((bits >> i) & 1)) indices[n++] = i;
    }
    return n;
}

const char* Goals::check(const int* stats, SaveData& save) const {
    int indices[kOpen];
    const int n = open(save, indices);
    for (int k = 0; k < n; ++k) {
        const Goal& g = list_[indices[k]];
        if (stats[g.stat] < g.target) continue;
        save.set(key_, save.get(key_) | (1 << indices[k]));
        return g.text;
    }
    return nullptr;
}

void Goals::draw(Renderer& r, const SaveData& save, float x, float y, float width,
                 Color accent) const {
    char text[32];
    std::snprintf(text, sizeof(text), "%d / %d", completed(save), count_);
    r.text(TextStyle::Caption, "MISSIONS", x, y, theme::kTextFaint);
    r.text(TextStyle::Caption, text, x + width, y, accent, Align::Right);

    int indices[kOpen];
    const int n = open(save, indices);
    float row = y + 46.0f;
    for (int k = 0; k < n; ++k, row += 46.0f) {
        const Vec2 c{x + 10.0f, row};
        const Vec2 diamond[4] = {{c.x, c.y - 10}, {c.x + 10, c.y}, {c.x, c.y + 10}, {c.x - 10, c.y}};
        r.polygon(diamond, 4, accent.alpha(0.85f));
        r.text(TextStyle::Caption, list_[indices[k]].text, x + 36.0f, row, theme::kText);
    }
    if (n == 0) r.text(TextStyle::Caption, "All missions complete!", x, row, theme::kGold);
}

namespace ui {

void goalToast(Renderer& r, const char* text, float age, Color accent) {
    if (!text || age >= kToastSeconds) return;
    const float in = easeOutCubic(age * 4.0f) * easeOutCubic((kToastSeconds - age) * 4.0f);
    const float width = std::max(520.0f, r.textWidth(TextStyle::Body, text) + 96.0f);
    const Rect box{960.0f - width * 0.5f, 1080.0f - 170.0f * in, width, 104.0f};
    r.roundRect(box, 24.0f, theme::kSurface.alpha(0.94f));
    r.roundRectOutline(box.inset(2.0f), 22.0f, 3.0f, accent);
    r.text(TextStyle::Caption, "MISSION COMPLETE", box.cx(), box.y + 30.0f, theme::kGold, Align::Center);
    r.text(TextStyle::Body, text, box.cx(), box.y + 70.0f, theme::kText, Align::Center);
}

}  // namespace ui
