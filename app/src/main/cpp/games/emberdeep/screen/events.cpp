// Turning what happened in the game into effects, toasts and sounds.
#include "games/emberdeep/screen/common.h"

using namespace screenparts;

EmberScreen::Effect& EmberScreen::effect(Cue cue, Vec2 at, float life) {
    Effect& e = effects_[nextEffect_];
    nextEffect_ = (nextEffect_ + 1) % kEffects;
    e = {cue, at, at, 0.0f, 0.0f, life};
    return e;
}

void EmberScreen::say(const char* text, Color color) {
    std::snprintf(toastText_, sizeof(toastText_), "%s", text);
    toast_ = toastText_;
    toastColor_ = color;
    toastTime_ = 2.6f;
}

void EmberScreen::react() {
    const bool live = phase_ == Phase::Playing;
    Rng& rng = app_.rng();
    // A little variety for sounds that come again and again.
    auto vary = [&] { return 0.93f + rng.unit() * 0.14f; };
    Events& events = game_.events();
    for (int i = 0; i < events.count; ++i) {
        const Event& ev = events.list[i];
        const Vec2 at = ember::px(ev.at);
        switch (ev.cue) {
            case Cue::Sound: {
                // Far things are faint, except across a guardian's arena.
                const float far = length(ev.at - game_.hero().center());
                const float volume = game_.boss().active() ? 1.0f : clampf(1.25f - far / 18.0f, 0.0f, 1.0f);
                sound(static_cast<Sfx>(static_cast<int>(ev.value)), volume, vary());
                break;
            }
            case Cue::Jump:
                sound(ev.value > 0.0f ? Sfx::EmberWingbeat : Sfx::EmberJump, 1.0f, vary());
                particles_.burst(rng, at, theme::kTextDim.alpha(0.6f), 3, 110.0f);
                squash_ = -0.22f;
                if (ev.value > 0.0f) {  // the wings, and a few sparks shaken off them
                    wings_ = 0.0f;
                    particles_.burst(rng, at, kFireHot, 12, 260.0f);
                }
                break;
            case Cue::Land:
                sound(Sfx::EmberLand, 1.0f, vary());
                particles_.burst(rng, at, theme::kTextDim.alpha(0.6f), 4, 140.0f);
                squash_ = 0.28f;
                break;
            case Cue::Dash: sound(Sfx::EmberDash); break;
            case Cue::Slam:
                if (ev.value == 0.0f) sound(Sfx::EmberSlam);  // guardians bring their own
                if (ev.value == 0.0f) {  // the hero's own slam erupts
                    particles_.burst(rng, at, theme::kTextDim, 22, 620.0f);
                    particles_.burst(rng, at, kFireHot, 18, 520.0f);
                    effect(Cue::Slam, at, 0.45f);
                    shake_ = std::max(shake_, 0.4f);
                    freeze_ = 0.07f;
                } else {
                    particles_.burst(rng, at, theme::kTextDim, 14, 420.0f);
                    effect(Cue::Slam, at, 0.3f).value = ev.value;
                    shake_ = std::max(shake_, 0.22f);
                }
                break;
            case Cue::Slash: {
                sound(Sfx::EmberSlash, 1.0f, vary());
                Effect& e = effect(Cue::Slash, at, 0.16f);
                e.value = ev.value;
                e.to = {ev.to.x * kTile, 0.0f};  // reach
                break;
            }
            case Cue::Shoot:
                sound(ev.value > 0.0f ? Sfx::EmberBombThrow : Sfx::EmberBolt, 1.0f, vary());
                break;
            case Cue::Zap: {
                sound(Sfx::EmberZap, 1.0f, vary());
                Effect& e = effect(Cue::Zap, at, 0.16f);
                e.to = ember::px(ev.to);
                break;
            }
            case Cue::Frost:
                sound(Sfx::EmberFrost);
                effect(Cue::Frost, at, 0.35f).value = ev.value * kTile;
                break;
            case Cue::Explode:
                effect(Cue::Explode, at, 0.3f).value = ev.value * kTile;
                particles_.burst(rng, at, kFire, 5, 260.0f);
                break;
            case Cue::Hit:
                if (ev.value > 0.0f) sound(Sfx::EmberBossHit, 1.0f, vary(), 0.12f);
                else sound(Sfx::EmberHit, 1.0f, vary(), 0.09f);
                break;
            case Cue::Kill: {
                // By creature: crawler, hopper, flyer, spitter, charger, wisp.
                static constexpr Sfx kDeaths[static_cast<int>(Foe::Count)] = {
                    Sfx::EmberDieBug, Sfx::EmberDieBug,  Sfx::EmberDieFlyer, Sfx::EmberDiePlant, Sfx::EmberDieBug,
                    Sfx::EmberDieWisp, Sfx::EmberDiePlant, Sfx::EmberDieBug, Sfx::EmberDieFlyer, Sfx::EmberDieWisp};
                const bool elite = ev.to.x > 0;
                sound(elite ? Sfx::EmberDieElite : kDeaths[static_cast<int>(ev.value)], 1.0f, vary());
                particles_.burst(rng, at, ember::biome(region_).detail, elite ? 18 : 9, 320.0f);
                break;
            }
            case Cue::Hurt:
                sound(Sfx::EmberHurt);
                particles_.burst(rng, at, kFire, 10, 380.0f);
                shake_ = std::max(shake_, 0.3f);
                flash_ = 0.3f;
                break;
            case Cue::Heal:
                sound(ev.value > 0.0f ? Sfx::EmberHeartPickup : Sfx::EmberHeal);
                particles_.burst(rng, at, kThreat, 8, 200.0f);
                break;
            case Cue::Flare:
                sound(Sfx::EmberFlare);
                effect(Cue::Flare, at, 0.55f);
                shake_ = std::max(shake_, 0.3f);
                break;
            case Cue::Glim:
                if (time_ - heard_[static_cast<int>(Sfx::EmberGlim)] > 0.6f) glimStreak_ = 0;
                if (time_ - heard_[static_cast<int>(Sfx::EmberGlim)] >= 0.06f) {
                    sound(Sfx::EmberGlim, 1.0f, 1.0f + 0.06f * std::min(glimStreak_++, 12), 0.06f);
                }
                break;
            case Cue::Recover:
                sound(Sfx::EmberRecover);
                particles_.burst(rng, at, kGlim, 20, 360.0f);
                say("Gems back!", kGlim);
                dirty_ = true;
                break;
            case Cue::Death:
                app_.mixer().stop(Sfx::Count);
                sound(Sfx::EmberDeath);
                particles_.burst(rng, at, kFire, 30, 480.0f);
                shake_ = 0.4f;
                dirty_ = true;
                break;
            case Cue::Respawn:
                sound(Sfx::EmberRespawn);
                follow(0.0f, true);
                dirty_ = true;
                break;
            case Cue::Lantern:
                sound(ev.value > 0.0f ? Sfx::EmberRest : Sfx::EmberLantern);
                particles_.burst(rng, at, kFireHot, 14, 220.0f);
                say(ev.value > 0.0f ? "Rested" : "Lantern lit", kFireHot);
                dirty_ = true;
                break;
            case Cue::Chest:
                sound(Sfx::EmberChest);
                particles_.burst(rng, at, theme::kGold, 16, 320.0f);
                dirty_ = true;
                break;
            case Cue::Ability:
                sound(Sfx::EmberAbility);
                particles_.burst(rng, at, kGlim, 30, 420.0f);
                if (live) {
                    banner_ = Banner{};
                    banner_.open = true;
                    banner_.ability = static_cast<int>(ev.value);
                    if (ev.to.y > 0.0f) banner_.art = static_cast<int>(ev.to.x);
                }
                dirty_ = true;
                break;
            case Cue::Relic:
                sound(Sfx::EmberAbility);
                particles_.burst(rng, at, theme::kGold, 30, 420.0f);
                if (live) {
                    banner_ = Banner{};
                    banner_.open = true;
                    banner_.relic = static_cast<int>(ev.value);
                }
                dirty_ = true;
                break;
            case Cue::MapFound: {
                sound(Sfx::EmberChest);
                particles_.burst(rng, at, theme::kGold, 14, 240.0f);
                char text[64];
                std::snprintf(text, sizeof(text), "Map of %s", ember::biome(static_cast<int>(ev.value)).name);
                say(text, theme::kGold);
                dirty_ = true;
                break;
            }
            case Cue::MapShort: {
                sound(Sfx::EmberDenied, 1.0f, 1.0f, 0.2f);
                char text[64];
                std::snprintf(text, sizeof(text), "The map costs %d gems", EmberGame::kMapCost);
                say(text, theme::kTextDim);
                break;
            }
            case Cue::Wick: {
                sound(Sfx::EmberHeartPickup);
                particles_.burst(rng, at, kFireHot, 22, 300.0f);
                char text[64];
                std::snprintf(text, sizeof(text), "Little flame saved!  %d of %d", static_cast<int>(ev.value),
                              game_.world().wickCount());
                say(text, kFireHot);
                dirty_ = true;
                break;
            }
            case Cue::Waystone:
                sound(Sfx::EmberRest);
                particles_.burst(rng, at, kGlim, 18, 260.0f);
                say(game_.waystonesLit() > 1 ? "Bell rung. Press DOWN to travel" : "Bell rung. Find another to travel",
                    kGlim);
                dirty_ = true;
                break;
            case Cue::Lever:
                sound(Sfx::EmberSeal);
                particles_.burst(rng, at, theme::kGold, 12, 220.0f);
                shake_ = std::max(shake_, 0.2f);
                say("A way opens nearby", theme::kGold);
                dirty_ = true;
                break;
            case Cue::Secret:
                sound(Sfx::EmberBreak);
                particles_.burst(rng, at, theme::kTextDim, 18, 260.0f);
                say("A hidden way!", theme::kGold);
                dirty_ = true;
                break;
            case Cue::Trial:
                if (ev.value == 0.0f) {
                    sound(Sfx::EmberSealed);
                    say("Trial! Stand your ground", kThreat);
                    shake_ = 0.4f;
                } else if (ev.value == 1.0f) {
                    sound(Sfx::EmberRumble);
                    for (int n = 0; n < EmberGame::kEnemies; ++n) {
                        const Enemy& e = game_.enemies()[n];
                        if (e.alive) particles_.burst(rng, ember::px(e.position), kThreat, 8, 200.0f);
                    }
                } else {
                    sound(Sfx::EmberVictory);
                    say("Trial won", theme::kGold);
                    dirty_ = true;
                }
                break;
            case Cue::Bounce:
                sound(Sfx::EmberHop, 1.0f, 0.8f);
                particles_.burst(rng, at, ember::biome(kFens).glow, 10, 260.0f);
                squash_ = -0.3f;
                break;
            case Cue::Splash:
                sound(Sfx::EmberSplat, 0.6f, 1.3f, 0.2f);
                particles_.burst(rng, at, rgb(0xB8F4FF), 10, 260.0f);
                break;
            case Cue::Travel:
                sound(Sfx::EmberRecall);
                particles_.burst(rng, at, kGlim, 24, 300.0f);
                follow(0.0f, true);
                break;
            case Cue::Break:
                particles_.burst(rng, at, theme::kTextDim, 7, 300.0f);
                sound(Sfx::EmberBreak, 1.0f, vary(), 0.2f);
                shake_ = std::max(shake_, 0.15f);
                dirty_ = true;
                break;
            case Cue::Choice:
                sound(Sfx::EmberChoice);
                choiceTime_ = 0.0f;
                for (float& f : cardFocus_) f = 0.0f;
                cursor_ = game_.choiceCount() / 2;  // the middle card, or the only one
                break;
            case Cue::BossStart: {
                static constexpr Sfx kRoars[World::kBosses] = {Sfx::EmberRoarBramble, Sfx::EmberRoarPrism,
                                                               Sfx::EmberRoarForge, Sfx::EmberRoarSnuffer,
                                                               Sfx::EmberRoarPrism};
                sound(kRoars[static_cast<int>(ev.value)]);
                say(EmberGame::bossName(static_cast<int>(ev.value)), theme::kText);  // a title card
                shake_ = 0.4f;
                break;
            }
            case Cue::Stagger:
                sound(Sfx::EmberBreak);
                sound(Sfx::EmberQuake);
                particles_.burst(rng, at, rgb(ember::kBossBlood[static_cast<int>(ev.value)]), 70, 800.0f);
                shake_ = 0.7f;
                break;
            case Cue::BossDown:  // the killing blow
                app_.mixer().stop(Sfx::Count);
                sound(Sfx::EmberBossDie);
                effect(Cue::Flare, at, 0.45f);
                shake_ = 0.6f;
                toastTime_ = 0.0f;
                dirty_ = true;
                break;
            case Cue::BossBurst: {
                const int index = static_cast<int>(ev.value);
                sound(Sfx::EmberQuake);
                if (index != World::kFinalBoss) sound(Sfx::EmberEmber);
                particles_.burst(rng, at, kFireHot, 60, 900.0f);
                shake_ = 0.8f;
                char text[64];
                std::snprintf(text, sizeof(text), "%s is beaten!", EmberGame::bossName(index));
                say(text, kFireHot);
                break;
            }
            case Cue::SealOpen:
                sound(Sfx::EmberSeal);
                say("The last door is open! Press DOWN", kFire);
                shake_ = 0.5f;
                dirty_ = true;
                break;
            case Cue::Sealed:
                sound(Sfx::EmberSealed);
                say("Locked. Beat 3 of the 4 bosses first", theme::kTextDim);
                break;
            case Cue::Ward: sound(Sfx::EmberWard); break;
            case Cue::WardBreak:
                sound(Sfx::EmberWardBreak);
                particles_.burst(rng, at, theme::kGold, 16, 380.0f);
                break;
            case Cue::Hush:
                sound(Sfx::EmberHush);
                effect(Cue::Frost, at, 0.5f).value = 14.0f * kTile;
                break;
            case Cue::Lance:
                sound(Sfx::EmberLance);
                effect(Cue::Lance, at, 0.35f).value = ev.value;
                shake_ = std::max(shake_, 0.25f);
                break;
            case Cue::Recall:
                sound(Sfx::EmberRecall);
                particles_.burst(rng, at, kGlim, 24, 300.0f);
                follow(0.0f, true);
                break;
            case Cue::Denied:
                sound(Sfx::EmberDenied, 1.0f, 1.0f, 0.2f);
                {
                    const Art art = static_cast<Art>(static_cast<int>(ev.value));
                    if (game_.charge() < artInfo(art).cost) say("Not enough energy", theme::kTextDim);
                }
                break;
            case Cue::Victory:
                sound(Sfx::EmberVictory);
                if (live) {
                    EmberGame::clearSave(app_.save());
                    app_.save().flush();
                    victoryTime_ = 1.5f;
                }
                break;
        }
    }
    events.count = 0;
}
