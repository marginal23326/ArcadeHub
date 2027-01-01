#pragma once

#include "games/emberdeep/ember_game.h"
#include "gfx/renderer.h"

// Pictures for everything the hero can find. Each one shows what the thing does,
// so it can be understood without reading: the little candle is "you", a green
// badge means "more of it". `size` is the width the picture covers.
namespace ember {

Color artColor(Art art);

void drawPerkIcon(Renderer& r, Perk perk, Vec2 center, float size, float time);
void drawArtIcon(Renderer& r, Art art, Vec2 center, float size, float time);
void drawAbilityIcon(Renderer& r, Ability ability, Vec2 center, float size, float time);
// What a chest or shrine holds. Loot::Perk is the "pick an upgrade" badge.
void drawLootIcon(Renderer& r, Loot loot, Vec2 center, float size, float time);
void drawRelicIcon(Renderer& r, Relic relic, Vec2 center, float size, float time);
void drawWickIcon(Renderer& r, Vec2 center, float size, float time);

void drawUpBadge(Renderer& r, Vec2 center, float radius);
void drawLanternIcon(Renderer& r, Vec2 center, float size, float time);
void drawChestIcon(Renderer& r, Vec2 center, float size);
void drawGuardianIcon(Renderer& r, Vec2 center, float size, float time);
void drawGem(Renderer& r, Vec2 center, float size);

// A row of remote buttons to press. In `keys`: < > ^ v are the arrows, O is OK,
// a digit is that number key and / means "or". Each button is `size` tall.
void drawKeys(Renderer& r, Vec2 center, const char* keys, float size);

}  // namespace ember
