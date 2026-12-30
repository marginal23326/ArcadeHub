#pragma once

#include "gfx/renderer.h"
#include "storage/save_data.h"

// One mission: reach `target` of a per-run statistic.
struct Goal {
    int stat;
    int target;
    const char* text;
};

// A ladder of missions, three of them open at a time. Finished ones are kept as
// a bit set in the save file, and their number unlocks cosmetics.
class Goals {
public:
    static constexpr int kOpen = 3;

    Goals(const Goal* list, int count, const char* saveKey)
        : list_(list), count_(count), key_(saveKey) {}

    int completed(const SaveData& save) const;
    int count() const { return count_; }
    // Marks at most one open mission that `stats` satisfies and returns its
    // text, or null. Call every frame of a run.
    const char* check(const int* stats, SaveData& save) const;
    // The open missions with this run's (or no) progress.
    void draw(Renderer& r, const SaveData& save, float x, float y, float width, Color accent) const;

private:
    int open(const SaveData& save, int (&indices)[kOpen]) const;

    const Goal* list_;
    int count_;
    const char* key_;
};

namespace ui {
// The "mission complete" banner; `age` counts seconds since it appeared.
void goalToast(Renderer& r, const char* text, float age, Color accent);
constexpr float kToastSeconds = 2.6f;
}  // namespace ui
