#include "games/emberdeep/ember_screen.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "games/emberdeep/ember_art.h"
#include "games/emberdeep/ember_icons.h"

namespace {

using ember::artColor;
using ember::kTile;

constexpr float kViewW = Renderer::kWidth / kTile;
constexpr float kViewH = Renderer::kHeight / kTile;
constexpr float kDemoX = 1390.0f, kDemoY = 640.0f;  // where the title screen puts the hero
constexpr Color kGlim = rgb(0x8FF3E0);
constexpr Color kFire = rgb(0xFF7A45);
constexpr Color kFireHot = rgb(0xFFD36B);
constexpr Color kFrost = rgb(0x9FE3FF);
constexpr Color kThreat = rgb(0xFF5C74);

struct Move {
    Ability ability;
    const char* name;
    const char* how;
    const char* keys;  // see drawKeys
};

constexpr Move kMoves[] = {
    {kSlam, "Smash Down", "Jump, then press DOWN to break floors", "O v"},
    {kDash, "Dash", "Press LEFT or RIGHT twice", "> >"},
    {kWings, "Double Jump", "Press OK again in the air", "O O"},
    {kClaws, "Wall Climb", "Push into a wall and press OK", "> O"},
};

const Move& moveFor(int bit) {
    for (const Move& move : kMoves) {
        if (move.ability == bit) return move;
    }
    return kMoves[0];
}

void clockText(char* out, size_t size, float seconds) {
    const int t = static_cast<int>(seconds);
    if (t >= 3600) std::snprintf(out, size, "%d:%02d:%02d", t / 3600, t / 60 % 60, t % 60);
    else std::snprintf(out, size, "%d:%02d", t / 60, t % 60);
}

}  // namespace

EmberScreen::EmberScreen(App& app)
    : GameScreen(app, "Emberdeep", theme::kEmberdeep), toastColor_(theme::kText) {
    startDemo();
}

EmberScreen::~EmberScreen() { app_.mixer().music(Music::Count); }

// --- Run control ---------------------------------------------------------------

void EmberScreen::reset() {
    particles_.clear();
    for (Effect& e : effects_) e.life = 0.0f;
    banner_ = Banner{};
    shake_ = flash_ = freeze_ = run_ = squash_ = trailAlpha_ = toastTime_ = victoryTime_ = 0.0f;
    for (float& t : heard_) t = -100.0f;
    stride_ = glimStreak_ = 0;
    wasHealing_ = wasRecalling_ = wasHushed_ = 0.0f;
    choiceTime_ = 0.0f;
    dirty_ = false;
}

void EmberScreen::startDemo() {
    reset();
    game_.newRun(app_.rng().next() & 0x7FFFFFFF);
    demoTime_ = demoTurn_ = 0.0f;
    demoDirection_ = 1;
    menu_ = EmberGame::hasSave(app_.save()) ? 0 : 1;
    confirmErase_ = false;
    follow(0.0f, true);
    region_ = lastRegion_ = 0;
    regionBlend_ = 1.0f;
}

void EmberScreen::showReady() { startDemo(); }

bool EmberScreen::mayStart() {
    // Starting over throws a saved run away, so it takes a second press.
    if (menu_ == 1 && EmberGame::hasSave(app_.save()) && !confirmErase_) {
        confirmErase_ = true;
        app_.mixer().play(Sfx::Error, 1.0f, 0.6f);
        return false;
    }
    return true;
}

void EmberScreen::start() {
    reset();
    const bool resumed = menu_ == 0 && game_.load(app_.save());
    if (!resumed) {
        game_.newRun(app_.rng().next() & 0x7FFFFFFF);
        store();
    }
    menu_ = 0;
    confirmErase_ = false;
    follow(0.0f, true);
    region_ = lastRegion_ = World::regionOfTile(static_cast<int>(game_.hero().position.y - 0.5f));
    regionBlend_ = 1.0f;
    say(ember::biome(region_).name, ember::biome(region_).detail);
}

void EmberScreen::store() {
    if (game_.won()) return;
    game_.store(app_.save());
    app_.save().flush();
    dirty_ = false;
}

void EmberScreen::onPause() {
    store();
    app_.mixer().stop(Sfx::Count);
    updateMusic(0.35f);
}

void EmberScreen::readyKey(Key key) {
    if (!EmberGame::hasSave(app_.save()) || (key != Key::Up && key != Key::Down)) return;
    const int next = key == Key::Up ? 0 : 1;
    if (next != menu_) app_.mixer().play(Sfx::Select);
    menu_ = next;
    confirmErase_ = false;
}

void EmberScreen::playKey(Key key, bool down) {
    if (!down) return;
    if (banner_.open) {
        if (key == Key::Ok && banner_.age > 0.7f) {
            banner_.open = false;
            app_.mixer().play(Sfx::Select);
        }
        return;
    }
    const int number = static_cast<int>(key) - static_cast<int>(Key::Num0);
    if (game_.choosing()) {
        const int count = game_.choiceCount();
        int pick = -1;
        if (key == Key::Left || key == Key::Right) {
            cursor_ = (cursor_ + (key == Key::Left ? count - 1 : 1)) % count;
            app_.mixer().play(Sfx::Select);
        } else if (key == Key::Ok) {
            pick = cursor_;
        } else if (number >= 1 && number <= count) {
            pick = number - 1;
        }
        // A moment's grace, so a jump pressed late does not choose for you.
        if (pick >= 0 && choiceTime_ > 0.45f) {
            game_.choose(pick);
            choiceTime_ = 0.0f;
            app_.mixer().play(Sfx::EmberPick);
            react();
            store();
        }
        return;
    }

    switch (key) {
        case Key::Left: game_.press(-1); break;
        case Key::Right: game_.press(1); break;
        case Key::Ok:
        case Key::Up: game_.jump(); break;
        case Key::Down: game_.down(); break;
        case Key::Num0: pause(); break;
        default:
            // A key for a power not yet found does nothing at all.
            if (number >= 1 && number <= static_cast<int>(Art::Count) && game_.owns(static_cast<Art>(number - 1))) {
                game_.cast(static_cast<Art>(number - 1));
            }
            break;
    }
    react();
}

// --- Events --------------------------------------------------------------------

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

void EmberScreen::sound(Sfx id, float volume, float pitch, float gap) {
    float& last = heard_[static_cast<int>(id)];
    if (phase_ != Phase::Playing || volume <= 0.05f || time_ - last < gap) return;
    last = time_;
    app_.mixer().play(id, pitch, std::min(volume, 1.0f));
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
                static constexpr Sfx kDeaths[] = {Sfx::EmberDieBug,   Sfx::EmberDieBug, Sfx::EmberDieFlyer,
                                                  Sfx::EmberDiePlant, Sfx::EmberDieBug, Sfx::EmberDieWisp};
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
            case Cue::Break:
                particles_.burst(rng, at, theme::kTextDim, 7, 300.0f);
                sound(Sfx::EmberBreak, 1.0f, vary(), 0.2f);
                shake_ = std::max(shake_, 0.15f);
                dirty_ = true;
                break;
            case Cue::Choice:
                sound(Sfx::EmberChoice);
                choiceTime_ = 0.0f;
                cursor_ = game_.choiceCount() / 2;  // the middle card, or the only one
                break;
            case Cue::BossStart: {
                static constexpr Sfx kRoars[World::kBosses] = {Sfx::EmberRoarBramble, Sfx::EmberRoarPrism,
                                                               Sfx::EmberRoarForge, Sfx::EmberRoarSnuffer};
                sound(kRoars[static_cast<int>(ev.value)]);
                toastTime_ = 0.0f;  // the health bar carries the name
                shake_ = 0.4f;
                break;
            }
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
                if (index == World::kRegions - 1) sound(Sfx::EmberEmber);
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
                say("Locked. Beat 3 bosses first", theme::kTextDim);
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

// Sounds that follow what the hero is doing rather than a single moment.
void EmberScreen::heroSounds() {
    const Hero& hero = game_.hero();
    const int stride = static_cast<int>(run_ / kPi);
    if (stride != stride_ && run_ > 0.0f && hero.dashTime <= 0.0f) {
        static constexpr Sfx kSteps[] = {Sfx::EmberStep1, Sfx::EmberStep2, Sfx::EmberStep3};
        sound(kSteps[app_.rng().below(3)], 0.9f, 1.0f, 0.1f);
    }
    stride_ = stride;
    if (hero.wall != 0 && !hero.grounded && hero.velocity.y > 1.0f) sound(Sfx::EmberSlide, 1.0f, 1.0f, 0.2f);

    if (hero.healing > 0.0f && wasHealing_ <= 0.0f) sound(Sfx::EmberHealCharge);
    if (hero.healing <= 0.0f && wasHealing_ > 0.0f) app_.mixer().stop(Sfx::EmberHealCharge);
    if (hero.recalling <= 0.0f && wasRecalling_ > 0.0f) app_.mixer().stop(Sfx::EmberRecallCharge);
    if (game_.hushed() <= 0.0f && wasHushed_ > 0.0f) sound(Sfx::EmberHushEnd);
    wasHealing_ = hero.healing;
    wasRecalling_ = hero.recalling;
    wasHushed_ = game_.hushed();
}

// The region's theme, or the guardian's while one is awake.
void EmberScreen::updateMusic(float level) {
    static constexpr Music kRegionMusic[] = {Music::Moss, Music::Crystal, Music::Forge, Music::Heart};
    Music track = Music::Moss;  // also the title screen
    if (phase_ != Phase::Ready) {
        if (game_.won()) track = Music::Count;  // the fanfare has the floor
        else if (game_.boss().beaten()) track = Music::Count;  // let it die in peace
        else if (!game_.boss().active()) track = kRegionMusic[region_];
        else track = game_.boss().index == World::kBosses - 1 ? Music::Final : Music::Boss;
    }
    app_.mixer().music(track, level);
}

// --- Frame -----------------------------------------------------------------------

void EmberScreen::follow(float dt, bool snap) {
    const Hero& hero = game_.hero();
    const Vec2 at = hero.center();
    // See where a fall is going, but only once it drops below where the hero last
    // stood, so an ordinary jump never moves the view for it.
    if (snap || hero.grounded || hero.wall != 0) footing_ = hero.position.y;
    const float fallen = clampf(hero.position.y - footing_ - 0.5f, 0.0f, 3.0f);
    lookDown_ = snap ? fallen : approach(lookDown_, fallen, 6.0f, dt);

    Vec2 goal{at.x - kViewW * 0.5f + hero.facing * 2.0f, at.y - kViewH * 0.54f + lookDown_};
    if (phase_ == Phase::Ready) {
        goal = {at.x - kDemoX / kTile, at.y - kDemoY / kTile};
    } else if (game_.boss().active()) {  // the whole arena, held still
        const BossRoom& room = game_.world().boss(game_.boss().index);
        // The floor clear of the hotbar, even if that looks past the bottom of the world.
        goal = {static_cast<float>(room.x), room.y + 3.0f};
    } else {
        goal.x = clampf(goal.x, 0.0f, World::kWidth - kViewW);
        goal.y = clampf(goal.y, 0.0f, World::kHeight - kViewH);
    }
    camera_.x = snap ? goal.x : approach(camera_.x, goal.x, 5.0f, dt);
    camera_.y = snap ? goal.y : approach(camera_.y, goal.y, 8.0f, dt);
}

// The title screen: the little flame wanders about the first cave.
void EmberScreen::demo(float dt) {
    demoTime_ += dt;
    demoTurn_ -= dt;
    if (demoTurn_ <= 0.0f) {
        demoTurn_ = app_.rng().range(0.5f, 2.2f);
        const float home = game_.world().startX();
        const float x = game_.hero().position.x;
        demoDirection_ = x > home + 6.0f ? -1 : x < home - 6.0f ? 1 : app_.rng().below(3) - 1;
        if (app_.rng().chance(0.5f)) game_.jump();
    }
    if (game_.choosing()) game_.choose(0);
    game_.update(dt, demoDirection_, false);
    if (demoTime_ > 40.0f || game_.dead()) {
        startDemo();
        return;
    }
    react();
}

void EmberScreen::tick(float dt) {
    time_ += dt;
    toastTime_ = std::max(0.0f, toastTime_ - dt);
    shake_ = std::max(0.0f, shake_ - dt);
    flash_ = std::max(0.0f, flash_ - dt);
    squash_ = approach(squash_, 0.0f, 10.0f, dt);
    particles_.update(dt);
    for (Effect& e : effects_) e.age += dt;
    if (banner_.open) banner_.age += dt;
    if (game_.choosing() && !banner_.open) choiceTime_ += dt;

    if (phase_ == Phase::Ready) {
        demo(dt);
    } else if (phase_ == Phase::Playing && !banner_.open && freeze_ > 0.0f) {
        freeze_ -= dt;
    } else if (phase_ == Phase::Playing && !banner_.open) {
        const int direction = (app_.held(Key::Right) ? 1 : 0) - (app_.held(Key::Left) ? 1 : 0);
        game_.update(dt, direction, app_.held(Key::Down));
        react();
        if (const Boss& boss = game_.boss(); boss.beaten() && boss.fall < Boss::kBurst) {
            shake_ = std::max(shake_, 0.08f + 0.2f * boss.fall / Boss::kBurst);
        }
        if (dirty_) store();
        if (victoryTime_ > 0.0f) {
            victoryTime_ -= dt;
            if (victoryTime_ <= 0.0f) finishRun(false);
        }
    }

    const Hero& hero = game_.hero();
    if (hero.grounded && std::fabs(hero.velocity.x) > 0.5f) run_ += std::fabs(hero.velocity.x) * dt * 1.9f;
    else run_ = 0.0f;
    if (phase_ == Phase::Playing && !banner_.open) heroSounds();
    if (length(hero.position - trail_[0]) > 2.0f) {  // warped: leave no streak behind
        for (Vec2& t : trail_) t = hero.position;
        trailAlpha_ = 0.0f;
    }
    if (hero.dashTime > 0.0f) trailAlpha_ = 1.0f;
    else trailAlpha_ = std::max(0.0f, trailAlpha_ - dt * 5.0f);
    for (int i = 4; i > 0; --i) trail_[i] = trail_[i - 1];
    trail_[0] = hero.position;
    follow(dt, false);

    const int region = World::regionOfTile(static_cast<int>(std::max(0.0f, hero.position.y - 0.5f)));
    if (region != region_) {
        lastRegion_ = region_;
        region_ = region;
        regionBlend_ = 0.0f;
        if (phase_ == Phase::Playing) {
            say(ember::biome(region).name, ember::biome(region).detail);
            sound(Sfx::EmberRegion, 1.0f, 1.0f, 8.0f);
        }
    }
    regionBlend_ = std::min(1.0f, regionBlend_ + dt * 1.5f);

    // The music steps back for moments that matter.
    updateMusic(game_.hushed() > 0.0f ? 0.2f : game_.dead() || banner_.open ? 0.35f
                                           : game_.choosing()                ? 0.6f
                                                                             : 1.0f);
}

// --- World drawing -----------------------------------------------------------------

void EmberScreen::drawHeroAndAllies(Renderer& r) {
    const Hero& hero = game_.hero();
    if (game_.dead()) return;
    const Vec2 feet = ember::px(hero.position);
    const Vec2 mid = ember::px(hero.center());
    r.light(mid, 230.0f, 230.0f, kFire.alpha(0.11f));

    ember::HeroPose pose;
    pose.facing = hero.facing;
    pose.grounded = hero.grounded;
    pose.run = run_;
    pose.squash = hero.slamming || hero.dashTime > 0.0f ? -0.25f : squash_;
    pose.flare = game_.charge() >= EmberGame::kPips;
    if (hero.wall != 0) pose.facing = -hero.wall;
    pose.rise = hero.velocity.y;
    pose.content = hero.healing > 0.0f || hero.recalling > 0.0f;
    pose.hurt = flash_ > 0.0f;
    pose.dashing = hero.dashTime > 0.0f;

    if (trailAlpha_ > 0.0f) {
        ember::HeroPose ghost = pose;
        ghost.ghost = true;
        for (int i = 4; i >= 1; --i) {
            ghost.opacity = trailAlpha_ * (0.35f - i * 0.06f);
            ember::drawHero(r, ember::px(trail_[i]), ghost, time_);
        }
    }
    // Blink while untouchable.
    pose.opacity = hero.invulnerable > 0.0f && std::fmod(time_, 0.14f) < 0.07f ? 0.35f : 1.0f;
    if (!hero.grounded && game_.has(kWings) && hero.velocity.y < -6.0f) {
        const float flap = std::sin(time_ * 30.0f) * 12.0f;
        for (float side : {-1.0f, 1.0f}) {
            const Vec2 pts[3] = {{mid.x + side * 14.0f, mid.y}, {mid.x + side * 56.0f, mid.y - 20.0f + flap},
                                 {mid.x + side * 20.0f, mid.y + 20.0f}};
            r.polygon(pts, 3, theme::kText.alpha(0.8f));
        }
    }
    if (hero.slamming) {  // falling like a meteor
        r.glow(feet, 100.0f, kFire.alpha(0.7f));
        for (int i = -1; i <= 1; ++i) {
            const float flicker = 26.0f * std::sin(time_ * 40.0f + i * 2.1f);
            const Vec2 from{feet.x + i * 24.0f, feet.y - 40.0f};
            const float length = (i == 0 ? 170.0f : 110.0f) + flicker;
            r.line(from, {from.x, from.y - length}, i == 0 ? 20.0f : 10.0f, kFire.alpha(0.6f));
            r.line(from, {from.x, from.y - length * 0.55f}, i == 0 ? 9.0f : 4.0f, kFireHot);
        }
    }
    ember::drawHero(r, feet, pose, time_);
    if (hero.slamming) r.arc({feet.x, feet.y - 22.0f}, 44.0f, 9.0f, 0.25f, kPi - 0.5f, kFireHot, true);
    // Over the head while the slam gathers strength: a down arrow in a filling ring.
    if (game_.has(kSlam) && !hero.slamming && game_.slamWait() > 0.0f) {
        const Vec2 at{feet.x, feet.y - 122.0f};
        r.ellipse(at, 19.0f, 19.0f, theme::kBackground.alpha(0.75f));
        r.arc(at, 16.0f, 5.0f, -kPi * 0.5f, kTau * (1.0f - game_.slamWait()), kFireHot, true);
        r.line({at.x - 6.0f, at.y - 3.0f}, {at.x, at.y + 4.0f}, 4.0f, theme::kTextDim);
        r.line({at.x + 6.0f, at.y - 3.0f}, {at.x, at.y + 4.0f}, 4.0f, theme::kTextDim);
    }

    if (game_.warded() > 0.0f) {
        const float fade = game_.warded() < 2.0f && std::fmod(time_, 0.3f) < 0.15f ? 0.35f : 1.0f;
        r.glow(mid, 80.0f, theme::kGold.alpha(0.3f * fade));
        r.ring(mid, 54.0f + std::sin(time_ * 5.0f) * 2.0f, 5.0f, theme::kGold.alpha(0.85f * fade));
    }
    const float channel = std::max(hero.healing, hero.recalling);
    if (channel > 0.0f) {
        r.arc(mid, 66.0f, 8.0f, -kPi * 0.5f, kTau * saturate(channel),
              hero.healing > 0.0f ? kThreat : kGlim, true);
    }
    for (int i = 0; i < game_.fireflyCount(); ++i) {
        const Vec2 p = mid + fromAngle(game_.orbit() + kTau * i / game_.fireflyCount()) *
                                 (EmberGame::kOrbitRadius * kTile);
        r.glow(p, 34.0f, kFireHot.alpha(0.7f));
        r.ellipse(p, 8.0f, 8.0f, kFireHot);
    }
}

void EmberScreen::drawEffects(Renderer& r) {
    for (const Effect& e : effects_) {
        if (e.age >= e.life) continue;
        const float t = e.age / e.life, left = 1.0f - t;
        switch (e.cue) {
            case Cue::Slash: {
                const float reach = e.to.x;
                r.arc(e.at, reach * 0.8f, 16.0f * left + 3.0f, e.value - 1.1f + t * 0.5f, 1.8f,
                      kFireHot.alpha(left), true);
                r.arc(e.at, reach * 0.62f, 7.0f * left, e.value - 0.8f + t * 0.5f, 1.3f,
                      theme::kText.alpha(left), true);
                break;
            }
            case Cue::Zap: {
                Vec2 from = e.at;
                const Vec2 d = e.to - e.at;
                const Vec2 side = normalize({-d.y, d.x});
                for (int i = 1; i <= 4; ++i) {
                    const float jag = i == 4 ? 0.0f : ((i % 2) * 2 - 1) * 18.0f;
                    const Vec2 next = e.at + d * (i / 4.0f) + side * jag;
                    r.line(from, next, 6.0f, rgb(0xFFE45C).alpha(left));
                    from = next;
                }
                break;
            }
            case Cue::Frost:
                r.ring(e.at, e.value * easeOutCubic(t), 9.0f * left + 1.0f, kFrost.alpha(left));
                break;
            case Cue::Explode:
                r.glow(e.at, e.value * 1.3f, kFire.alpha(left * 0.9f));
                r.ring(e.at, e.value * easeOutCubic(t), 7.0f, kFireHot.alpha(left));
                break;
            case Cue::Slam: {
                const float reach = 190.0f * easeOutCubic(t);
                if (e.value != 0.0f) {  // a guardian's
                    r.ellipse(e.at, reach, 22.0f, theme::kText.alpha(0.4f * left));
                    break;
                }
                r.glow(e.at, 90.0f + reach, kFire.alpha(0.85f * left));
                r.glow(e.at, 110.0f, theme::kText.alpha(saturate(1.0f - t * 3.0f)));
                r.ellipse(e.at, reach * 1.1f, 26.0f, theme::kText.alpha(0.55f * left));
                r.arc(e.at, reach, 18.0f * left + 2.0f, kPi, kPi, kFireHot.alpha(left), true);
                // Fire bursts out of the ground in a wave to either side.
                for (float side : {-1.0f, 1.0f}) {
                    for (int i = 0; i < 4; ++i) {
                        const float local = saturate((t - i * 0.12f) / 0.55f);
                        if (local <= 0.0f || local >= 1.0f) continue;
                        const float x = e.at.x + side * (30.0f + i * 46.0f);
                        const float tall = (100.0f - i * 16.0f) * std::sin(local * kPi);
                        const Vec2 outer[3] = {{x - 18.0f, e.at.y}, {x + side * 14.0f, e.at.y - tall}, {x + 18.0f, e.at.y}};
                        const Vec2 inner[3] = {{x - 9.0f, e.at.y}, {x + side * 8.0f, e.at.y - tall * 0.6f}, {x + 9.0f, e.at.y}};
                        r.polygon(outer, 3, kFire);
                        r.polygon(inner, 3, kFireHot);
                    }
                }
                break;
            }
            case Cue::Flare:
                r.glow(e.at, 200.0f + 900.0f * easeOutCubic(t), kFireHot.alpha(left * 0.8f));
                r.ring(e.at, 1000.0f * easeOutCubic(t), 24.0f * left + 2.0f, theme::kText.alpha(left));
                break;
            case Cue::Lance: {
                const Vec2 end{e.at.x + e.value * 24.0f * kTile, e.at.y};
                r.line(e.at, end, 110.0f * left, kFire.alpha(0.45f * left));
                r.line(e.at, end, 56.0f * left, kFireHot);
                r.line(e.at, end, 20.0f * left, theme::kText);
                break;
            }
            default: break;
        }
    }
}

void EmberScreen::drawWorld(Renderer& r) {
    const ember::Biome& from = ember::biome(lastRegion_);
    const ember::Biome& to = ember::biome(region_);
    ember::drawBackdrop(r, camera_, from, to, regionBlend_, time_);

    Vec2 camera = camera_;
    if (shake_ > 0.0f) {
        camera.x += std::sin(time_ * 61.0f) * shake_ * 0.5f;
        camera.y += std::cos(time_ * 47.0f) * shake_ * 0.4f;
    }
    r.push();
    r.translate(-camera.x * kTile, -camera.y * kTile);
    ember::drawTiles(r, game_.world(), camera, game_.hero().position, time_, game_.embers());
    ember::drawFeatures(r, game_, camera, time_);

    auto visible = [&](Vec2 p, float margin) {
        return p.x > camera.x - margin && p.x < camera.x + kViewW + margin && p.y > camera.y - margin &&
               p.y < camera.y + kViewH + margin;
    };
    for (int i = 0; i < EmberGame::kPickups; ++i) {
        const Pickup& p = game_.pickups()[i];
        if (p.alive && visible(p.position, 1.0f)) ember::drawPickup(r, p, time_);
    }
    for (int i = 0; i < EmberGame::kEnemies; ++i) {
        const Enemy& e = game_.enemies()[i];
        if (e.alive && visible(e.position, 3.0f)) {
            ember::drawFoe(r, e, World::regionOfTile(static_cast<int>(e.home.y)), time_);
        }
    }
    if (game_.boss().active()) {
        const BossRoom& room = game_.world().boss(game_.boss().index);
        const float floor = static_cast<float>(room.y + World::kArenaH - 2);
        ember::drawBoss(r, game_.boss(), game_.hero().center(), floor, time_);
    }
    for (int i = 0; i < EmberGame::kHazards; ++i) ember::drawHazard(r, game_.hazards()[i], time_);
    for (int i = 0; i < EmberGame::kProjectiles; ++i) {
        const Projectile& p = game_.projectiles()[i];
        if (p.alive && visible(p.position, 2.0f)) ember::drawProjectile(r, p, time_);
    }
    drawHeroAndAllies(r);
    ember::drawUndergrowth(r, game_.world(), camera, game_.hero().position, time_);
    drawEffects(r);
    particles_.draw(r);
    r.pop();
    ember::drawForeground(r, camera, from, to, regionBlend_, time_);

    const Rect screen{-400.0f, -400.0f, Renderer::kWidth + 800.0f, Renderer::kHeight + 800.0f};
    if (game_.hushed() > 0.0f) r.rect(screen, rgb(0x3A6FB0).alpha(0.22f * saturate(game_.hushed() * 3.0f)));
    if (flash_ > 0.0f) r.rect(screen, kThreat.alpha(flash_));
}

// --- Map -------------------------------------------------------------------------

// Chunks already visited, the ways out of them, and what is worth going back for.
void EmberScreen::drawMap(Renderer& r, Vec2 origin, Vec2 cell, int firstRow, int rows, bool full) {
    const World& world = game_.world();
    const float gap = full ? 8.0f : 4.0f;
    const int lastRow = firstRow + rows;
    auto corner = [&](int chunk) {
        return Vec2{origin.x + (chunk % World::kCols) * cell.x,
                    origin.y + (chunk / World::kCols - firstRow) * cell.y};
    };
    auto inRows = [&](int chunk) {
        const int row = chunk / World::kCols;
        return row >= firstRow && row < lastRow;
    };
    for (int c = 0; c < World::kChunks; ++c) {
        if (!inRows(c) || !game_.seen(c)) continue;
        const ember::Biome& b = ember::biome(World::regionOfRow(c / World::kCols));
        const Vec2 p = corner(c);
        const Color fill = mix(b.rock, b.edge, 0.45f);
        const uint8_t links = world.links(c);
        r.rect({p.x + gap * 0.5f, p.y + gap * 0.5f, cell.x - gap, cell.y - gap}, fill);
        // Stubs toward rooms not yet seen say where to look next.
        if (links & World::kLeft) r.rect({p.x - gap * 0.5f, p.y + cell.y * 0.55f, gap, cell.y * 0.28f}, b.edge);
        if (links & World::kRight) r.rect({p.x + cell.x - gap * 0.5f, p.y + cell.y * 0.55f, gap, cell.y * 0.28f}, b.edge);
        if (links & World::kUp) r.rect({p.x + cell.x * 0.38f, p.y - gap * 0.5f, cell.x * 0.24f, gap}, b.edge);
        if (links & World::kDown) r.rect({p.x + cell.x * 0.38f, p.y + cell.y - gap * 0.5f, cell.x * 0.24f, gap}, b.edge);
    }

    const float dot = full ? 9.0f : 4.5f;
    for (int i = 0; i < static_cast<int>(world.lanterns().size()); ++i) {
        const Lantern& l = world.lanterns()[i];
        const int c = World::chunkAt(l.x, l.y);
        if (!inRows(c) || !game_.seen(c)) continue;
        const Vec2 p = corner(c) + Vec2{cell.x * 0.28f, cell.y * 0.5f};
        if (!full) {
            r.ellipse(p, dot, dot * 1.2f, game_.lanternLit(i) ? kFire : theme::kTextFaint);
            continue;
        }
        r.push();
        r.fade(game_.lanternLit(i) ? 1.0f : 0.45f);
        ember::drawLanternIcon(r, p, 34.0f, time_);
        r.pop();
    }
    for (int i = 0; i < static_cast<int>(world.chests().size()); ++i) {
        const Chest& chest = world.chests()[i];
        const int c = World::chunkAt(chest.x, chest.y);
        if (!inRows(c) || !game_.seen(c) || game_.chestOpen(i)) continue;
        const Vec2 p = corner(c) + Vec2{cell.x * 0.72f, cell.y * 0.5f};
        if (chest.loot == Loot::Vigor) {
            ember::drawHeart(r, p, dot * (full ? 3.4f : 2.8f), kThreat);
        } else if (chest.loot == Loot::Perk) {
            ember::drawChestIcon(r, p, dot * (full ? 3.4f : 2.8f));
        } else if (full) {
            ember::drawLootIcon(r, chest.loot, p, 40.0f, time_);
        } else {
            r.quad({p.x, p.y - dot * 1.4f}, {p.x + dot, p.y}, {p.x, p.y + dot * 1.4f}, {p.x - dot, p.y}, kGlim);
        }
    }
    // The guardians' halls, drawn once the region has been entered.
    for (int i = 0; i < World::kBosses; ++i) {
        const BossRoom& room = world.boss(i);
        const int c = World::chunkAt(room.x + 1.0f, room.y + 1.0f);
        const int regionStart = (i < World::kRegions ? i : World::kRegions) * World::kRegionRows * World::kCols;
        bool entered = false;
        for (int j = regionStart; j < std::min(regionStart + World::kRegionRows * World::kCols, World::kChunks); ++j) {
            entered |= game_.seen(j);
        }
        // Two rows tall, of which the minimap may show only one.
        const int top = std::max(c / World::kCols, firstRow);
        const int shown = std::min(c / World::kCols + 2, lastRow) - top;
        if (!entered || shown <= 0) continue;
        const Vec2 p{corner(c).x, origin.y + (top - firstRow) * cell.y};
        r.roundRect({p.x + gap * 0.5f, p.y + gap * 0.5f, cell.x * 2.0f - gap, cell.y * shown - gap}, full ? 14.0f : 6.0f,
                    game_.bossDown(i) ? theme::kSurfaceHigh : mix(theme::kSurface, kThreat, 0.4f));
        const Vec2 m{p.x + cell.x, p.y + cell.y * shown * 0.5f};
        const float s = dot * 2.2f;
        if (game_.bossDown(i)) {
            r.ellipse(m, s * 0.6f, s * 0.6f, theme::kTextFaint);
        } else {
            ember::drawGuardianIcon(r, m, s * 2.0f, time_);
        }
    }
    if (game_.shade().glim > 0) {
        const Vec2 s = game_.shade().position;
        const int c = World::chunkAt(s.x, s.y - 0.5f);
        if (inRows(c)) {
            const Vec2 p = corner(c) + cell * 0.5f;
            r.ring(p, dot * 1.6f, full ? 5.0f : 3.0f, kGlim);
        }
    }
    const Vec2 at = game_.hero().center();
    const int here = World::chunkAt(at.x, at.y);
    if (inRows(here)) {
        const Vec2 p{origin.x + at.x / World::kChunkW * cell.x,
                     origin.y + (at.y / World::kChunkH - firstRow) * cell.y};
        const float pulse = 1.0f + 0.3f * std::sin(time_ * 6.0f);
        r.ellipse(p, dot * pulse, dot * pulse, theme::kText);
    }
}

// --- HUD -------------------------------------------------------------------------

void EmberScreen::drawHotbar(Renderer& r) {
    constexpr float size = 92.0f, step = 104.0f;
    const float top = 956.0f;
    // Only the powers held, packed together: no gaps to hint at the others.
    int shown = 0;
    for (int i = 0; i < static_cast<int>(Art::Count); ++i) {
        const Art art = static_cast<Art>(i);
        if (!game_.owns(art)) continue;
        const Rect slot{40.0f + shown++ * step, top, size, size};
        const bool ready = game_.canCast(art);
        r.roundRect(slot, 20.0f, theme::kBackground.alpha(0.78f));
        r.roundRectOutline(slot.inset(1.0f), 19.0f, ready ? 4.0f : 2.0f,
                           ready ? artColor(art) : theme::kStroke);
        r.push();
        r.fade(ready ? 1.0f : 0.38f);
        ember::drawArtIcon(r, art, {slot.cx(), slot.cy() - 5.0f}, 56.0f, time_);
        r.pop();
        const int cost = artInfo(art).cost;
        for (int p = 0; p < cost; ++p) {
            r.roundRect({slot.cx() + (p - cost * 0.5f) * 22.0f + 2.0f, slot.bottom() - 15.0f, 18.0f, 8.0f}, 4.0f,
                        ready ? kFire : theme::kTextFaint);
        }
        char key[2] = {static_cast<char>('1' + i), '\0'};
        r.ellipse({slot.x + 12.0f, slot.y + 4.0f}, 18.0f, 18.0f, theme::kSurfaceHigh);
        r.text(TextStyle::Caption, key, slot.x + 12.0f, slot.y + 4.0f, theme::kText, Align::Center);
    }
}

void EmberScreen::drawHud(Renderer& r) {
    if (phase_ == Phase::Over) return;
    char text[64];
    const Hero& hero = game_.hero();

    for (int i = 0; i < game_.maxHp(); ++i) {
        const Vec2 at{62.0f + i * 50.0f, 74.0f};
        ember::drawHeart(r, at + Vec2{0.0f, 3.0f}, 46.0f, theme::kBackground.alpha(0.7f));
        ember::drawHeart(r, at, 40.0f, i < hero.hp ? kThreat : theme::kSurfaceHigh);
    }
    for (int i = 0; i < EmberGame::kPips; ++i) {
        const Rect pip{40.0f + i * 82.0f, 112.0f, 74.0f, 20.0f};
        const float fill = saturate(game_.charge() - i);
        r.roundRect(pip.inset(-3.0f), 13.0f, theme::kBackground.alpha(0.75f));
        r.roundRect(pip, 10.0f, theme::kSurfaceHigh);
        if (fill > 0.05f) {
            r.roundRect({pip.x, pip.y, std::max(20.0f, pip.w * fill), pip.h}, 10.0f,
                        fill >= 1.0f ? kFire : kFire.alpha(0.55f));
        }
    }
    ember::drawGem(r, {52.0f, 170.0f}, 34.0f);
    std::snprintf(text, sizeof(text), "%d", game_.glim());
    r.text(TextStyle::Label, text, 78.0f, 170.0f, theme::kText);
    for (int i = 0; i < World::kRegions; ++i) {
        const Vec2 at{226.0f + i * 34.0f, 170.0f};
        r.ellipse(at, 15.0f, 15.0f, theme::kBackground.alpha(0.8f));
        if (i < game_.embers()) ember::drawFlame(r, {at.x, at.y + 10.0f}, 18.0f, time_ + i, kFire, kFireHot);
        else r.ring(at, 10.0f, 3.0f, theme::kStroke);
    }

    // Minimap: a few rows around the hero.
    constexpr int kRows = 6;
    const int row = static_cast<int>(hero.position.y - 0.5f) / World::kChunkH;
    const int first = std::max(0, std::min(row - 2, World::kRows - kRows));
    const Vec2 cell{34.0f, 22.0f};
    const Rect panel{Renderer::kWidth - 40.0f - cell.x * World::kCols - 20.0f, 40.0f,
                     cell.x * World::kCols + 20.0f, cell.y * kRows + 20.0f};
    r.roundRect(panel, 16.0f, theme::kBackground.alpha(0.72f));
    drawMap(r, {panel.x + 10.0f, panel.y + 10.0f}, cell, first, kRows, false);
    r.text(TextStyle::Caption, "0 Map", panel.right(), panel.bottom() + 28.0f, theme::kTextDim, Align::Right);

    drawHotbar(r);

    const Boss& boss = game_.boss();
    if (boss.fighting()) {
        const Rect bar{560.0f, 96.0f, 800.0f, 24.0f};
        r.text(TextStyle::Label, EmberGame::bossName(boss.index), bar.cx(), 58.0f, theme::kText, Align::Center);
        r.roundRect(bar.inset(-4.0f), 16.0f, theme::kBackground.alpha(0.8f));
        r.roundRect(bar, 12.0f, theme::kSurfaceHigh);
        const float left = saturate(boss.hp / boss.maxHp);
        if (left > 0.0f) r.roundRect({bar.x, bar.y, std::max(bar.h, bar.w * left), bar.h}, 12.0f, kThreat);
    }

    if (toastTime_ > 0.0f && !banner_.open && !game_.choosing()) {
        const float alpha = saturate(toastTime_ * 2.0f) * saturate((2.6f - toastTime_) * 6.0f);
        const float y = boss.active() ? 184.0f : 232.0f;
        r.text(TextStyle::Heading, toast_, 963.0f, y + 3.0f, theme::kBackground.alpha(alpha * 0.85f), Align::Center);
        r.text(TextStyle::Heading, toast_, 960.0f, y, toastColor_.alpha(alpha), Align::Center);
    }

    // What the buttons do here.
    constexpr float kHintX = 1320.0f, kHintY = 1016.0f;
    if (!banner_.open && !game_.choosing() && !boss.active() && !game_.dead()) {
        if (game_.atLantern()) {
            std::snprintf(text, sizeof(text), "Upgrade (%d gems)", game_.kindleCost());
            if (game_.glim() < game_.kindleCost()) {
                std::snprintf(text, sizeof(text), "Rest (upgrade: %d gems)", game_.kindleCost());
            }
            if (!game_.canUpgrade()) std::snprintf(text, sizeof(text), "Rest");
            ui::hints(r, kHintX, kHintY, {{"v", text}}, theme::kText);
        } else if (game_.time() < 25.0f) {
            ui::hints(r, kHintX, kHintY, {{"<>", "Walk"}, {"OK", "Jump"}, {"v", "Drop"}, {"BACK", "Map"}}, theme::kText);
        }
    }

    if (game_.dead()) {
        r.rect({-400.0f, -400.0f, Renderer::kWidth + 800.0f, Renderer::kHeight + 800.0f}, theme::kBackground.alpha(0.6f));
        r.text(TextStyle::Title, "Your flame went out", 960.0f, 480.0f, kThreat, Align::Center);
        if (game_.shade().glim > 0) {
            std::snprintf(text, sizeof(text), "Your %d gems wait where you fell", game_.shade().glim);
            r.text(TextStyle::Body, text, 960.0f, 570.0f, kGlim, Align::Center);
        }
    }
    if (banner_.open) drawBanner(r);
    else if (game_.choosing()) drawChoices(r);
}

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
    if (banner_.art >= 0) {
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

void EmberScreen::drawChoices(Renderer& r) {
    r.rect({-400.0f, -400.0f, Renderer::kWidth + 800.0f, Renderer::kHeight + 800.0f}, theme::kBackground.alpha(0.72f));
    r.text(TextStyle::Title, "Pick one upgrade", 960.0f, 210.0f, theme::kText, Align::Center);
    const int count = game_.choiceCount();
    constexpr float width = 440.0f, height = 500.0f, gap = 40.0f;
    float x = 960.0f - (count * width + (count - 1) * gap) * 0.5f;
    char text[32];
    for (int i = 0; i < count; ++i, x += width + gap) {
        const Perk perk = game_.choice(i);
        const PerkInfo& info = perkInfo(perk);
        const bool focused = i == cursor_;
        const Rect card{x, focused ? 296.0f : 320.0f, width, height};
        ui::panel(r, card, focused ? theme::kSurfaceHigh : theme::kSurface);
        if (focused) r.roundRectOutline(card.inset(2.0f), theme::kRadius - 2.0f, 5.0f, accent_);
        const Vec2 icon{card.cx(), card.y + 140.0f};
        r.ellipse(icon, 102.0f, 102.0f, theme::kBackground);
        ember::drawPerkIcon(r, perk, icon, 144.0f, time_);
        r.text(TextStyle::Label, info.name, card.cx(), card.y + 280.0f, theme::kText, Align::Center);
        // A dot for each level: the ones you have, and the one this adds, blinking.
        const int level = game_.level(perk);
        if (perk != Perk::Mend) {
            for (int n = 0; n < info.max; ++n) {
                const Vec2 at{card.cx() + (n - (info.max - 1) * 0.5f) * 34.0f, card.y + 334.0f};
                if (n < level) r.ellipse(at, 11.0f, 11.0f, accent_);
                else if (n == level) r.ellipse(at, 11.0f, 11.0f, theme::kGold.alpha(0.65f + 0.35f * std::sin(time_ * 7.0f)));
                else r.ring(at, 11.0f, 3.0f, theme::kStroke);
            }
        }
        if (perk != Perk::Mend && level == 0) {
            const Rect tag{card.x + 24.0f, card.y + 24.0f, 96.0f, 44.0f};
            r.roundRect(tag, 22.0f, theme::kGold);
            r.text(TextStyle::Caption, "NEW", tag.cx(), tag.cy(), theme::kBackground, Align::Center);
        }
        r.text(TextStyle::Caption, info.text, card.cx(), card.y + 392.0f, theme::kTextDim, Align::Center);
        std::snprintf(text, sizeof(text), "%d", i + 1);
        r.ellipse({card.cx(), card.bottom() - 46.0f}, 24.0f, 24.0f, theme::kBackground);
        r.text(TextStyle::Caption, text, card.cx(), card.bottom() - 46.0f, theme::kText, Align::Center);
    }
    ui::hints(r, 960.0f, 896.0f, {{"<>", "Choose"}, {"OK", "Take"}});
}

void EmberScreen::drawPause(Renderer& r) {
    r.rect({-400.0f, -400.0f, Renderer::kWidth + 800.0f, Renderer::kHeight + 800.0f}, theme::kBackground);
    const Vec2 cell{96.0f, 62.0f};
    const Rect map{120.0f, 70.0f, cell.x * World::kCols + 40.0f, cell.y * World::kRows + 40.0f};
    ui::panel(r, map);
    drawMap(r, {map.x + 20.0f, map.y + 20.0f}, cell, 0, World::kRows, true);

    const float x = 1060.0f;
    char text[64];
    r.text(TextStyle::Title, "Paused", x, 100.0f, theme::kText);
    r.text(TextStyle::Body, ember::biome(region_).name, x, 166.0f, ember::biome(region_).detail);

    clockText(text, sizeof(text), game_.time());
    ui::stat(r, "TIME", text, x, 226.0f, Align::Left);
    ui::stat(r, "DEATHS", game_.deaths(), x + 220.0f, 226.0f, Align::Left);
    ui::stat(r, "SCORE", game_.score(), x + 420.0f, 226.0f, Align::Left, accent_);

    r.text(TextStyle::Caption, "YOUR UPGRADES", x, 356.0f, theme::kTextFaint);
    int shown = 0;
    for (int i = 0; i < static_cast<int>(Perk::Mend); ++i) {
        const Perk perk = static_cast<Perk>(i);
        if (game_.level(perk) == 0) continue;
        const Vec2 at{x + 42.0f + (shown % 7) * 112.0f, 414.0f + (shown / 7) * 94.0f};
        r.ellipse(at, 43.0f, 43.0f, theme::kSurface);
        ember::drawPerkIcon(r, perk, at, 64.0f, time_);
        std::snprintf(text, sizeof(text), "%d", game_.level(perk));
        r.ellipse({at.x + 34.0f, at.y + 28.0f}, 17.0f, 17.0f, theme::kSurfaceHigh);
        r.text(TextStyle::Caption, text, at.x + 34.0f, at.y + 28.0f, theme::kText, Align::Center);
        ++shown;
    }

    r.text(TextStyle::Caption, "YOUR POWERS", x, 578.0f, theme::kTextFaint);
    int column = 0;
    for (int i = 0; i < static_cast<int>(Art::Count); ++i) {
        const Art art = static_cast<Art>(i);
        if (!game_.owns(art)) continue;
        const float cx = x + 58.0f + column++ * 142.0f;
        r.ellipse({cx, 640.0f}, 43.0f, 43.0f, theme::kSurface);
        ember::drawArtIcon(r, art, {cx, 640.0f}, 64.0f, time_);
        const char key[2] = {static_cast<char>('1' + i), '\0'};
        ember::drawKeys(r, {cx - 34.0f, 610.0f}, key, 36.0f);
        r.text(TextStyle::Caption, artInfo(art).name, cx, 706.0f, theme::kText, Align::Center, 0.86f);
    }

    r.text(TextStyle::Caption, "YOUR MOVES", x, 758.0f, theme::kTextFaint);
    for (int i = 0; i < 4; ++i) {
        const Move& move = kMoves[i];
        const bool have = (game_.abilities() & move.ability) != 0;
        const float cx = x + 90.0f + i * 204.0f;
        r.ellipse({cx, 822.0f}, 45.0f, 45.0f, theme::kSurface);
        if (!have) {
            r.text(TextStyle::Label, "?", cx, 822.0f, theme::kTextFaint, Align::Center);
            continue;
        }
        ember::drawAbilityIcon(r, move.ability, {cx, 822.0f}, 68.0f, time_);
        r.text(TextStyle::Caption, move.name, cx, 888.0f, theme::kText, Align::Center);
        ember::drawKeys(r, {cx, 934.0f}, move.keys, 36.0f);
    }

    // What the pictures on the map are.
    const float ly = 990.0f;
    ember::drawLanternIcon(r, {x + 18.0f, ly}, 40.0f, time_);
    r.text(TextStyle::Caption, "Rest", x + 44.0f, ly, theme::kTextDim);
    ember::drawChestIcon(r, {x + 162.0f, ly}, 38.0f);
    r.text(TextStyle::Caption, "Chest", x + 190.0f, ly, theme::kTextDim);
    ember::drawHeart(r, {x + 324.0f, ly}, 36.0f, kThreat);
    r.text(TextStyle::Caption, "Heart", x + 350.0f, ly, theme::kTextDim);
    ember::drawGuardianIcon(r, {x + 484.0f, ly - 4.0f}, 46.0f, time_);
    r.text(TextStyle::Caption, "Boss", x + 510.0f, ly, theme::kTextDim);
    r.ellipse({x + 622.0f, ly}, 11.0f, 11.0f, theme::kText);
    r.text(TextStyle::Caption, "You", x + 644.0f, ly, theme::kTextDim);
    ui::hints(r, x + 360.0f, 1044.0f, {{"OK", "Resume"}, {"BACK", "Save and quit"}});
}

void EmberScreen::drawReady(Renderer& r) {
    const Rect card = drawTitleCard(r, "Bring the fire back to the mountain.");
    drawBest(r, card, card.y + 300.0f);

    const char* rows[5] = {"You attack all by yourself",
                           "OK jumps, DOWN drops down",
                           "Rest at lanterns to get stronger",
                           "Number keys use your powers",
                           "Beat 3 bosses to open the last door"};
    float y = card.y + 448.0f;
    for (int i = 0; i < 5; ++i, y += 52.0f) {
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

    const bool saved = EmberGame::hasSave(app_.save());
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
    std::snprintf(text, sizeof(text), "%d", score());
    r.text(TextStyle::Display, text, card.cx(), card.y + 346.0f, accent_, Align::Center);
    if (newBest_) {
        r.text(TextStyle::Body, "NEW BEST", card.cx(), card.y + 436.0f, theme::kGold, Align::Center);
    } else {
        std::snprintf(text, sizeof(text), "Best %d", best());
        r.text(TextStyle::Body, text, card.cx(), card.y + 436.0f, theme::kTextDim, Align::Center);
    }
    char clock[24];
    clockText(clock, sizeof(clock), game_.time());
    std::snprintf(text, sizeof(text), "Time %s    Deaths %d", clock, game_.deaths());
    r.text(TextStyle::Body, text, card.cx(), card.y + 496.0f, theme::kTextDim, Align::Center);
    if (phaseTime_ >= kRetryDelay) {
        ui::hints(r, card.cx(), card.bottom() - 56.0f, {{"OK", "New game"}, {"BACK", "Title"}});
    }
}
