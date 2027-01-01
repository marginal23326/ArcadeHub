// Writing a run to the save file and reading it back.
#include "games/emberdeep/game/common.h"

using namespace gameparts;

uint32_t EmberGame::savedSeed(const SaveData& save) { return static_cast<uint32_t>(save.get("DEEP_SEED")); }

// A run saved before the mountain last changed shape cannot be carried over.
bool EmberGame::hasSave(const SaveData& save) { return save.get("DEEP_RUN") == 3; }

void EmberGame::clearSave(SaveData& save) { save.set("DEEP_RUN", 0); }

void EmberGame::store(SaveData& save) const {
    auto put = [&](const char* key, int value) { save.set(std::string("DEEP_") + key, value); };
    put("RUN", 3);
    put("SEED", static_cast<int>(seed_));
    put("ABILITIES", abilities_);
    put("ARTS", arts_);
    for (int i = 0; i < static_cast<int>(Perk::Count); ++i) {
        char key[16];
        std::snprintf(key, sizeof(key), "PERK%d", i);
        put(key, levels_[i]);
    }
    put("VIGOR", vigor_);
    put("HP", dead() ? maxHp() : hero_.hp);
    put("GLIM", glim_);
    put("BOUGHT", bought_);
    put("DEATHS", deaths_);
    put("PENDING", pending_);
    int offer = 0;  // the open choice, a hex digit per card
    for (int i = choiceCount_; i-- > 0;) offer = offer * 16 + static_cast<int>(choices_[i]) + 1;
    put("OFFER", offer);
    put("CHARGE", static_cast<int>(charge_ * 1000.0f));
    put("TIME", static_cast<int>(std::lround(time_ * 1000.0f)));
    put("CHESTS_LO", static_cast<int>(static_cast<uint32_t>(chests_)));
    put("CHESTS_HI", static_cast<int>(static_cast<uint32_t>(chests_ >> 32)));
    put("BROKEN_LO", static_cast<int>(static_cast<uint32_t>(broken_)));
    put("BROKEN_HI", static_cast<int>(static_cast<uint32_t>(broken_ >> 32)));
    put("LIT", static_cast<int>(lit_));
    put("BOSSES", static_cast<int>(bosses_));
    for (int i = 0; i < 8; ++i) {
        char key[8];
        std::snprintf(key, sizeof(key), "SEEN%d", i);
        put(key, static_cast<int>(seen_[i]));
    }
    put("RELICS", static_cast<int>(relics_));
    put("WAYS", static_cast<int>(waystones_));
    put("MAPPED", static_cast<int>(mapped_));
    put("LEVERS", static_cast<int>(levers_));
    put("SECRETS", static_cast<int>(secrets_));
    put("TRIALS", static_cast<int>(trials_));
    put("WICKS", wicks_);
    put("CHECKPOINT", checkpoint_);
    put("SEAL", sealOpen_ ? 1 : 0);
    put("SHADE_GLIM", shade_.glim);
    put("SHADE_X", static_cast<int>(shade_.position.x * 100.0f));
    put("SHADE_Y", static_cast<int>(shade_.position.y * 100.0f));
}

bool EmberGame::load(const SaveData& save) {
    if (!hasSave(save)) return false;
    auto get = [&](const char* key) { return save.get(std::string("DEEP_") + key); };
    resetRun(savedSeed(save));

    abilities_ = static_cast<uint8_t>(get("ABILITIES") & 31);
    arts_ = static_cast<uint8_t>(get("ARTS"));
    for (int i = 0; i < static_cast<int>(Perk::Count); ++i) {
        char key[16];
        std::snprintf(key, sizeof(key), "PERK%d", i);
        levels_[i] = static_cast<uint8_t>(std::max(0, std::min(get(key), 99)));
    }
    vigor_ = get("VIGOR");
    glim_ = get("GLIM");
    bought_ = get("BOUGHT");
    deaths_ = get("DEATHS");
    pending_ = std::max(0, std::min(get("PENDING"), 8));
    charge_ = clampf(get("CHARGE") / 1000.0f, 0.0f, static_cast<float>(kPips));
    time_ = get("TIME") / 1000.0f;
    auto pair = [&](const char* lo, const char* hi) {
        return static_cast<uint64_t>(static_cast<uint32_t>(get(lo))) |
               static_cast<uint64_t>(static_cast<uint32_t>(get(hi))) << 32;
    };
    chests_ = pair("CHESTS_LO", "CHESTS_HI");
    lit_ = static_cast<uint32_t>(get("LIT")) | 1u;
    bosses_ = static_cast<uint32_t>(get("BOSSES"));
    for (int i = 0; i < 8; ++i) {
        char key[8];
        std::snprintf(key, sizeof(key), "SEEN%d", i);
        seen_[i] = static_cast<uint32_t>(get(key));
    }
    relics_ = static_cast<uint32_t>(get("RELICS"));
    waystones_ = static_cast<uint32_t>(get("WAYS"));
    mapped_ = static_cast<uint32_t>(get("MAPPED"));
    levers_ = static_cast<uint32_t>(get("LEVERS"));
    secrets_ = static_cast<uint32_t>(get("SECRETS"));
    trials_ = static_cast<uint32_t>(get("TRIALS"));
    wicks_ = std::max(0, std::min(get("WICKS"), 99));
    for (int i = 0; i < static_cast<int>(world_.levers().size()); ++i) {
        if (!leverPulled(i)) continue;
        for (int index : world_.levers()[i].gate) world_.setIndex(index, Tile::Air);
    }
    for (int i = 0; i < static_cast<int>(world_.secrets().size()); ++i) {
        if (!((secrets_ >> i) & 1u)) continue;
        for (int index : world_.secrets()[i]) world_.setIndex(index, Tile::Air);
    }
    const uint64_t broken = pair("BROKEN_LO", "BROKEN_HI");
    for (int i = 0; i < static_cast<int>(world_.cracks().size()) && i < 64; ++i) {
        if ((broken >> i) & 1u) breakCrack(i);
    }
    if (get("SEAL")) openSeal();
    events_.count = 0;

    const int lanterns = static_cast<int>(world_.lanterns().size());
    checkpoint_ = std::max(0, std::min(get("CHECKPOINT"), lanterns - 1));
    const Lantern& at = world_.lanterns()[checkpoint_];
    hero_.position = safe_ = {at.x + 0.5f, at.y + 1.0f};
    hero_.hp = std::max(1, std::min(get("HP"), maxHp()));
    shade_.glim = std::max(0, get("SHADE_GLIM"));
    shade_.position = {get("SHADE_X") / 100.0f, get("SHADE_Y") / 100.0f};
    for (int offer = get("OFFER"); offer > 0 && choiceCount_ < 3; offer /= 16) {
        const int perk = offer % 16 - 1;
        if (perk >= 0 && perk < static_cast<int>(Perk::Count)) {
            choices_[choiceCount_++] = static_cast<Perk>(perk);
        }
    }
    if (choosing()) events_.add(Cue::Choice, hero_.center());
    return true;
}
