#include "games/orbit_hop/orbit_hop_screen.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <iterator>

namespace {

constexpr float kDemoShift = 430.0f;  // keeps the demo clear of the title card
constexpr Color kWhite = rgb(0xFFFFFF);

using Game = OrbitHopGame;
using Type = OrbitEvent::Type;
using Cause = OrbitEvent::Cause;
using orbitart::kAim;
using orbitart::kPerfect;

enum Stat { kPlanet, kDust, kStreak, kBanks, kZone, kSkips, kWarps, kHypers, kScore, kStats };

constexpr Goal kGoals[] = {
    {kPlanet, 8, "Reach planet 8"},
    {kDust, 20, "Collect 20 stardust in one run"},
    {kStreak, 3, "Chain 3 perfect launches"},
    {kBanks, 1, "Land a bank shot off a side rail"},
    {kZone, 2, "Reach the Asteroid Belt"},
    {kSkips, 1, "Fly straight past a planet"},
    {kHypers, 1, "Ride the Hyperdrive"},
    {kScore, 80, "Score 80"},
    {kStreak, 6, "Chain 6 perfect launches"},
    {kZone, 3, "Reach the Nebula"},
    {kWarps, 1, "Fly through a wormhole"},
    {kBanks, 4, "Land 4 bank shots in one run"},
    {kScore, 250, "Score 250"},
    {kDust, 80, "Collect 80 stardust in one run"},
    {kZone, 4, "Reach the Event Horizon"},
    {kSkips, 4, "Skip 4 planets in one run"},
    {kHypers, 3, "Ride the Hyperdrive 3 times in a run"},
    {kZone, 5, "Reach the Galaxy Core"},
    {kStreak, 12, "Chain 12 perfect launches"},
    {kScore, 700, "Score 700"},
    {kPlanet, 80, "Reach planet 80"},
};

constexpr int kUnlockAt[orbitart::kShips] = {0, 3, 6, 10, 15};  // missions completed

}  // namespace

OrbitHopScreen::OrbitHopScreen(App& app)
    : GameScreen(app, "Orbit Hop", theme::kOrbitHop),
      goals_(kGoals, static_cast<int>(std::size(kGoals)), "ORBIT_GOALS") {
    showReady();
}

OrbitHopScreen::~OrbitHopScreen() { app_.mixer().music(Music::Count); }

int OrbitHopScreen::ship() const {
    return std::max(0, std::min(app_.save().get("ORBIT_SKIN"), orbitart::kShips - 1));
}

float OrbitHopScreen::demoShift() const { return phase_ == Phase::Ready ? kDemoShift : 0.0f; }

void OrbitHopScreen::restart() {
    game_.reset(app_.rng());
    fx_.clear();
    for (Vec2& p : trail_) p = game_.ship();
    wait_ = shake_ = flash_ = railFlash_[0] = railFlash_[1] = 0.0f;
    zone_ = zoneFrom_ = launches_ = 0;
    zoneFade_ = 1.0f;
    banner_ = toastAge_ = 99.0f;
    toast_ = nullptr;
}

void OrbitHopScreen::start() {
    app_.mixer().stop(Sfx::OrbitNova);
    app_.mixer().stop(Sfx::OrbitSwallow);
    app_.mixer().stop(Sfx::OrbitLost);
    restart();
}

void OrbitHopScreen::showReady() {
    restart();
    music(0.7f);
}

// Calm for the low skies, hollow out past the black holes: both tracks are Emberdeep's.
void OrbitHopScreen::music(float level) {
    app_.mixer().music(game_.zone() >= 3 ? Music::Heart : Music::Crystal, level);
}

void OrbitHopScreen::recordReach() {
    if (game_.height() > app_.save().get("ORBIT_HIGHEST")) app_.save().set("ORBIT_HIGHEST", game_.height());
}

void OrbitHopScreen::onPause() {
    checkGoals(true);  // the run may be quit from here
    recordReach();
    music(0.3f);
}

void OrbitHopScreen::readyKey(Key key) {
    if (key != Key::Left && key != Key::Right) return;
    const int done = goals_.completed(app_.save());
    int next = ship();
    for (int i = 0; i < orbitart::kShips; ++i) {
        next = (next + (key == Key::Right ? 1 : orbitart::kShips - 1)) % orbitart::kShips;
        if (done >= kUnlockAt[next]) break;
    }
    app_.mixer().play(next == ship() ? Sfx::Error : Sfx::Select);
    app_.save().set("ORBIT_SKIN", next);
}

void OrbitHopScreen::playKey(Key key, bool down) {
    if (!down) return;
    if (key == Key::Ok || key == Key::Up) {
        OrbitEvents events;
        game_.launch(events);
        handle(events, false);
    } else if (key == Key::Down && !game_.flying() && !game_.riding()) {
        game_.reverse();
        app_.mixer().play(Sfx::Select, 1.3f);
    }
}

void OrbitHopScreen::handle(const OrbitEvents& events, bool demo) {
    Mixer& mixer = app_.mixer();
    Rng& rng = app_.rng();
    char text[32];
    for (int i = 0; i < events.count; ++i) {
        const OrbitEvent& e = events.list[i];
        switch (e.type) {
            case Type::Launched:
                ++launches_;
                fx_.wave(e.at, kAim, 10.0f, 70.0f, 0.3f, 6.0f);
                if (!demo) mixer.play(Sfx::Swoosh, rng.range(0.9f, 1.1f), 0.8f);
                break;
            case Type::Captured:
                fx_.wave(e.at, e.perfect ? kPerfect : kAim, 60.0f, e.perfect ? 210.0f : 140.0f, 0.45f,
                         e.perfect ? 12.0f : 6.0f);
                fx_.burst(rng, game_.ship(), e.perfect ? kPerfect : kAim, e.perfect ? 20 : 8, 520.0f);
                if (e.points > 0) {
                    if (e.skipped > 0) {
                        std::snprintf(text, sizeof(text), "SKIP! +%d", e.points);
                    } else if (e.bank) {
                        std::snprintf(text, sizeof(text), "BANK SHOT +%d", e.points);
                    } else if (e.perfect) {
                        std::snprintf(text, sizeof(text), "PERFECT +%d", e.points);
                    } else {
                        std::snprintf(text, sizeof(text), "+%d", e.points);
                    }
                    fx_.popup(e.at + Vec2{0.0f, -110.0f}, text, e.perfect || e.bank ? kPerfect : kWhite);
                }
                if (!demo) {
                    if (e.perfect) {
                        mixer.play(Sfx::Perfect, 1.0f + std::min(game_.combo(), 8) * 0.07f);
                    } else {
                        mixer.play(Sfx::Attach);
                    }
                }
                break;
            case Type::Bounced:
                if (e.cause == Cause::Rail) {
                    railFlash_[e.at.x > 960.0f] = 1.0f;
                } else {
                    shake_ = std::max(shake_, 0.18f);
                }
                fx_.burst(rng, e.at, e.cause == Cause::Rail ? kAim : rgb(0xFFB07A), 10, 440.0f);
                if (!demo) mixer.play(Sfx::EmberHop, rng.range(1.2f, 1.5f), 0.8f);
                break;
            case Type::Dust:
                fx_.burst(rng, e.at, kPerfect, 5, 240.0f);
                if (!demo) mixer.play(Sfx::EmberGlim, 1.3f + rng.range(0.0f, 0.3f), 0.55f);
                break;
            case Type::Crumbled:
                fx_.burst(rng, e.at, rgb(0x9C8575), 26, 420.0f, 500.0f, true);
                shake_ = std::max(shake_, 0.2f);
                if (!demo) mixer.play(Sfx::EmberRumble, 1.2f);
                break;
            case Type::Reversed:
                if (!demo) mixer.play(Sfx::Select, 0.8f, 0.5f);
                break;
            case Type::Warp:
            case Type::Hyper:
                flash_ = 0.45f;
                fx_.wave(e.at, kWhite, 20.0f, 420.0f, 0.55f, 20.0f);
                std::snprintf(bannerTop_, sizeof(bannerTop_), "HOLD ON");
                bannerText_ = e.type == Type::Warp ? "WORMHOLE" : "HYPERDRIVE";
                banner_ = 0.0f;
                if (!demo) mixer.play(e.type == Type::Warp ? Sfx::EmberRecall : Sfx::EmberMagnetBurst);
                break;
            case Type::Zone:
                zoneFrom_ = zone_;
                zone_ = game_.zone();
                zoneFade_ = 0.0f;
                std::snprintf(bannerTop_, sizeof(bannerTop_), "ZONE %d", zone_ + 1);
                bannerText_ = orbitart::zoneName(zone_);
                banner_ = 0.0f;
                if (!demo) mixer.play(Sfx::EmberRegion, 1.0f, 0.8f);
                break;
            case Type::Died:
                if (!demo) {
                    mixer.play(e.cause == Cause::Supernova   ? Sfx::OrbitNova
                               : e.cause == Cause::Swallowed ? Sfx::OrbitSwallow
                                                             : Sfx::OrbitLost);
                }
                ending_ = e.cause == Cause::Supernova  ? "Caught by the Supernova"
                          : e.cause == Cause::Swallowed ? "Swallowed Whole"
                                                        : "Lost in Space";
                fx_.burst(rng, e.at, orbitart::trailColor(ship(), time_), 40, 900.0f, 0.0f, true);
                fx_.burst(rng, e.at, kWhite, 24, 600.0f);
                fx_.wave(e.at, kWhite, 20.0f, 300.0f, 0.6f, 18.0f);
                shake_ = 0.45f;
                break;
        }
    }
}

void OrbitHopScreen::checkGoals(bool all) {
    const OrbitStats& s = game_.stats();
    const int stats[kStats] = {game_.height(), s.dust,  s.bestStreak, s.banks,      game_.zone() + 1,
                               s.skips,        s.warps, s.hypers,     game_.score()};
    if (!all && toastAge_ < ui::kToastSeconds) return;
    const char* latest = nullptr;
    while (const char* done = goals_.check(stats, app_.save())) {
        latest = done;
        if (!all) break;
    }
    if (!latest) return;
    toast_ = latest;
    toastAge_ = 0.0f;
    app_.mixer().play(Sfx::EmberChoice);
}

void OrbitHopScreen::tick(float dt) {
    time_ += dt;
    toastAge_ += dt;
    banner_ += dt;
    fx_.update(dt);
    shake_ = std::max(0.0f, shake_ - dt);
    flash_ = std::max(0.0f, flash_ - dt * 1.6f);
    for (float& f : railFlash_) f = std::max(0.0f, f - dt * 3.0f);
    zoneFade_ = std::min(1.0f, zoneFade_ + dt * 0.6f);
    if (phase_ == Phase::Over) {
        music(0.35f);
        return;
    }

    const bool demo = phase_ == Phase::Ready;
    music(demo ? 0.7f : 1.0f);
    float thrust = 0.0f;
    if (!demo) thrust = (app_.held(Key::Right) ? 1.0f : 0.0f) - (app_.held(Key::Left) ? 1.0f : 0.0f);
    game_.setThrust(thrust);

    constexpr int kSteps = 2;
    for (int i = 0; i < kSteps; ++i) {
        if (demo && !game_.flying() && !game_.riding()) {
            wait_ += dt / kSteps;
            const Game::Shot shot = game_.aim();
            if (shot.hit && shot.level > game_.current() && (shot.perfect || wait_ > 2.0f)) {
                OrbitEvents launch;
                game_.launch(launch);
                handle(launch, true);
                wait_ = 0.0f;
            } else if (wait_ > 5.0f) {
                game_.reverse();
                wait_ = 2.0f;
            }
        }
        const OrbitEvents events = game_.update(dt / kSteps, app_.rng());
        handle(events, demo);
        if (events.has(Type::Died)) {
            if (demo) {
                restart();
            } else {
                checkGoals(true);
                recordReach();
                finishRun(false);  // the death sound stands in for the jingle
            }
            return;
        }
    }
    if (demo && game_.height() > 40) restart();

    const Vec2 ship = game_.ship();
    if (game_.thrust() != 0.0f) {
        fx_.emit(ship + Vec2{-game_.thrust() * 18.0f, 0.0f},
                 {-game_.thrust() * app_.rng().range(300.0f, 600.0f), app_.rng().range(-90.0f, 90.0f)},
                 rgb(0xFFB04A), 10.0f, 0.3f);
    }
    if (game_.riding()) {
        for (int i = 0; i < 2; ++i) {
            fx_.emit(ship + Vec2{app_.rng().range(-200.0f, 200.0f), app_.rng().range(-500.0f, 100.0f)},
                     {0.0f, 1400.0f}, hsv(app_.rng().range(180.0f, 320.0f), 0.45f, 1.0f), 7.0f, 0.25f);
        }
    }
    trail_[trailHead_] = ship;
    trailHead_ = (trailHead_ + 1) % kTrail;
    if (!demo) checkGoals();
}

void OrbitHopScreen::drawSpace(Renderer& r) {
    const float time = game_.time();
    const float camera = game_.cameraY();
    const int current = game_.current();
    const int last = std::min(game_.generated(), current + 4);
    const auto visible = [&](float y, float margin) {
        return y - camera > -margin && y - camera < Renderer::kHeight + margin;
    };
    for (int i = game_.oldest(); i <= last; ++i) {
        const Game::Level& level = game_.level(i);
        for (const OrbitHazard& h : level.hazards) {
            if (h.kind != OrbitHazard::Kind::None && visible(h.y, 220.0f)) orbitart::hazard(r, h, h.at(time), time);
        }
        for (const OrbitMote& m : level.motes) {
            if (m.active && visible(m.at.y, 40.0f)) orbitart::mote(r, m.at, time);
        }
        for (int slot = 0; slot < Game::kSlots; ++slot) {
            const OrbitPlanet& p = level.planets[slot];
            if (!p.active || !visible(p.y, 200.0f)) continue;
            const Vec2 at = game_.planetAt(i, slot);
            const bool here = i == current && slot == game_.currentSlot() && !game_.flying() && !game_.riding();
            const orbitart::Focus focus = here              ? orbitart::Focus::Current
                                          : i <= current ? orbitart::Focus::Passed
                                                         : orbitart::Focus::Ahead;
            const float crack = here && p.type == OrbitPlanet::Type::Crumble
                                    ? saturate(game_.dwell() / Game::kCrumbleSeconds)
                                    : 0.0f;
            orbitart::planet(r, p, at, focus, time, here ? game_.spin() : 1.0f, crack);
            if (p.moon) orbitart::moon(r, p, at, p.moonAt(time));
            // A reverser shows when it is about to turn.
            if (here && p.type == OrbitPlanet::Type::Reverser) {
                const float left = 1.0f - std::fmod(game_.dwell(), Game::kReverseSeconds) / Game::kReverseSeconds;
                r.arc(at, p.orbit + 14.0f, 5.0f, -kPi * 0.5f, kTau * left, rgb(0xFFD0FF).alpha(0.8f));
            }
        }
    }
}

void OrbitHopScreen::drawAim(Renderer& r) {
    const Game::Shot shot = game_.aim();
    // Higher up, less of the path is shown and only a perfect line lights up.
    const int height = game_.height();
    const bool sling = game_.level(game_.current()).planets[game_.currentSlot()].type == OrbitPlanet::Type::Sling;
    const int limit = (height < 10 ? Game::kDots : height < 24 ? 16 : height < 44 ? 11 : 8) + (sling ? 10 : 0);
    // Nothing past a rail is given away, so a bank shot never lights the line.
    const bool good = !shot.banked && shot.hit && shot.level > game_.current();
    const bool perfect = !shot.banked && shot.perfect;
    const Color color = perfect ? kPerfect
                        : good && height < 24 ? kAim
                                              : kWhite.alpha(0.45f);
    const int count = std::min(shot.count, limit);
    const float flow = std::fmod(time_ * 3.0f, 1.0f);
    for (int i = 1; i < count; ++i) {
        const Vec2 at = lerp(shot.dots[i - 1], shot.dots[i], flow);
        const float size = (perfect ? 7.0f : 5.0f) * (1.0f - 0.5f * i / count);
        r.ellipse(at, size, size, color);
    }
    if (perfect) {
        const OrbitPlanet& p = game_.level(shot.level).planets[shot.slot];
        const Vec2 at = game_.planetAt(shot.level, shot.slot);
        for (int i = 0; i < 4; ++i) {
            const float a = time_ * 2.0f + i * kPi * 0.5f;
            r.arc(at, p.orbit + 16.0f, 7.0f, a, 0.6f, kPerfect);
        }
    }
}

void OrbitHopScreen::drawShip(Renderer& r) {
    const Color color = orbitart::trailColor(ship(), time_);
    for (int i = 1; i < kTrail; ++i) {
        const Vec2 a = trail_[(trailHead_ + i - 1) % kTrail];
        const Vec2 b = trail_[(trailHead_ + i) % kTrail];
        const float t = static_cast<float>(i) / kTrail;
        if (std::fabs(a.y - b.y) > 200.0f) continue;
        r.line(a, b, 2.0f + t * (game_.riding() ? 30.0f : 14.0f), color.alpha(t * t * 0.7f));
    }
    const Vec2 at = game_.ship();
    orbitart::ship(r, ship(), at, game_.velocity(), time_, game_.riding() ? 1.5f : 1.1f);

    if (game_.flying() && phase_ == Phase::Playing && game_.fuel() < 0.995f) {
        r.arc(at, 40.0f, 5.0f, kPi * 0.2f, kPi * 0.6f, kWhite.alpha(0.15f));
        r.arc(at, 40.0f, 5.0f, kPi * 0.2f, kPi * 0.6f * game_.fuel(), rgb(0xFFB04A));
    }
}

void OrbitHopScreen::drawWorld(Renderer& r) {
    const float camera = game_.cameraY();
    const float shift = demoShift();
    orbitart::backdrop(r, zone_, zoneFrom_, zoneFade_, camera, time_);

    r.push();
    if (shake_ > 0.0f) {
        r.translate(app_.rng().range(-32.0f, 32.0f) * shake_, app_.rng().range(-32.0f, 32.0f) * shake_);
    }
    r.push();
    r.translate(shift, 0.0f);
    orbitart::rails(r, camera, time_, railFlash_[0], railFlash_[1]);
    r.translate(0.0f, -camera);
    drawSpace(r);
    if (phase_ != Phase::Over) {
        if (!game_.flying() && !game_.riding()) drawAim(r);
        drawShip(r);
    }
    fx_.draw(r);
    r.pop();
    orbitart::supernova(r, game_.supernova() - camera, time_);
    r.pop();

    if (flash_ > 0.0f) r.rect({0, 0, Renderer::kWidth, Renderer::kHeight}, kWhite.alpha(flash_ * 0.6f));
    r.push();
    r.translate(shift, -camera);
    fx_.drawPopups(r);
    r.pop();
}

void OrbitHopScreen::drawHud(Renderer& r) {
    char text[32];
    const Color dim = kWhite.alpha(0.6f);
    std::snprintf(text, sizeof(text), "%d", game_.score());
    r.text(TextStyle::Display, text, 48.0f, 100.0f, kWhite, Align::Left, 0.9f);
    std::snprintf(text, sizeof(text), "Planet %d", game_.height());
    r.text(TextStyle::Body, text, 52.0f, 190.0f, dim);
    if (game_.combo() > 1) {
        std::snprintf(text, sizeof(text), "PERFECT \xC3\x97%d", game_.combo());
        r.text(TextStyle::Label, text, 52.0f, 250.0f, kPerfect);
    }
    ui::stat(r, "BEST", std::max(best(), game_.score()), 1872.0f, 56.0f, Align::Right);
    r.text(TextStyle::Caption, orbitart::zoneName(game_.zone()), 1872.0f, 176.0f, dim, Align::Right);

    // The Hyperdrive charge, down the right edge.
    const bool ready = game_.meter() >= 1.0f;
    const Rect tube{1842.0f, 420.0f, 22.0f, 360.0f};
    r.roundRect(tube, 11.0f, kWhite.alpha(0.12f));
    const float fill = tube.h * game_.meter();
    if (fill > 4.0f) {
        r.roundRect({tube.x, tube.bottom() - fill, tube.w, fill}, 11.0f,
                    ready ? hsv(time_ * 240.0f, 0.55f, 1.0f) : mix(kAim, kPerfect, game_.meter()));
    }
    r.text(TextStyle::Caption, "HYPER", tube.cx(), tube.bottom() + 34.0f, ready ? kPerfect : dim, Align::Center);
    if (ready && phase_ == Phase::Playing) {
        // Steps up while the mission banner has the bottom of the screen.
        const float y = toast_ && toastAge_ < ui::kToastSeconds ? 870.0f : 970.0f;
        r.text(TextStyle::Label, "HYPERDRIVE READY \xC2\xB7 press OK", 960.0f, y,
               kPerfect.alpha(0.7f + 0.3f * std::sin(time_ * 8.0f)), Align::Center);
    }

    if (banner_ < 2.2f && phase_ == Phase::Playing) {
        const float alpha = saturate(banner_ * 5.0f) * saturate((2.2f - banner_) * 3.0f);
        const float slide = (1.0f - easeOutCubic(banner_ * 3.0f)) * 120.0f;
        r.text(TextStyle::Caption, bannerTop_, 960.0f - slide, 150.0f, kPerfect.alpha(alpha), Align::Center);
        r.text(TextStyle::Title, bannerText_, 960.0f + slide, 206.0f, kWhite.alpha(alpha), Align::Center);
    }
    ui::goalToast(r, toast_, toastAge_, accent_);
    if (phase_ == Phase::Playing && launches_ < 4 && toastAge_ >= ui::kToastSeconds) {
        ui::hints(r, 960.0f, 1030.0f, {{"OK", "Launch"}, {"<>", "Thrust in flight"}, {"v", "Reverse orbit"}}, kWhite);
    }
}

void OrbitHopScreen::drawReady(Renderer& r) {
    const Rect card = drawTitleCard(r, "Sling between worlds. Outrun the sun.");
    const float x = card.x + 56.0f;
    drawBest(r, card, card.y + 298.0f);
    char text[48];
    std::snprintf(text, sizeof(text), "%d", app_.save().get("ORBIT_HIGHEST"));
    ui::stat(r, "TOP PLANET", text, x + 320.0f, card.y + 298.0f, Align::Left, theme::kText, TextStyle::Title);

    goals_.draw(r, app_.save(), x, card.y + 436.0f, card.w - 112.0f, accent_);

    // Choosing a ship, with the next one to unlock.
    const int done = goals_.completed(app_.save());
    const Rect box{x, card.y + 612.0f, card.w - 112.0f, 108.0f};
    r.roundRect(box, 20.0f, theme::kSurfaceHigh);
    orbitart::ship(r, ship(), {box.x + 76.0f, box.cy()}, fromAngle(-0.5f + std::sin(time_ * 1.5f) * 0.25f), time_, 1.6f);
    r.text(TextStyle::Label, orbitart::shipName(ship()), box.x + 160.0f, box.y + 38.0f, theme::kText);
    int next = 0;
    while (next < orbitart::kShips && done >= kUnlockAt[next]) ++next;
    if (next < orbitart::kShips) {
        std::snprintf(text, sizeof(text), "%s: %d more missions", orbitart::shipName(next), kUnlockAt[next] - done);
    } else {
        std::snprintf(text, sizeof(text), "Every ship unlocked");
    }
    r.text(TextStyle::Caption, text, box.x + 160.0f, box.y + 78.0f, theme::kTextDim);
    ui::chevron(r, {box.right() - 78.0f, box.cy()}, 18.0f, kPi, accent_);
    ui::chevron(r, {box.right() - 36.0f, box.cy()}, 18.0f, 0.0f, accent_);

    drawTitleFooter(r, card, "<>", "Ship");
}

void OrbitHopScreen::drawOver(Renderer& r) {
    // Let the wreck be seen before the card covers it.
    if (phaseTime_ < 0.4f) return;
    const Rect card = drawModal(r, 800.0f, 720.0f);
    char text[48];
    r.text(TextStyle::Heading, ending_, card.cx(), card.y + 92.0f, theme::kText, Align::Center);
    const float count = easeOutCubic((phaseTime_ - 0.4f) * 1.6f);
    std::snprintf(text, sizeof(text), "%d", static_cast<int>(game_.score() * count + 0.5f));
    r.text(TextStyle::Display, text, card.cx(), card.y + 204.0f, accent_, Align::Center);
    if (newBest_) {
        r.text(TextStyle::Body, "NEW BEST", card.cx(), card.y + 300.0f, theme::kGold, Align::Center);
    } else {
        std::snprintf(text, sizeof(text), "Best %d", best());
        r.text(TextStyle::Body, text, card.cx(), card.y + 300.0f, theme::kTextDim, Align::Center);
    }
    const float left = card.x + 80.0f, third = (card.w - 160.0f) / 3.0f;
    ui::stat(r, "PLANET", game_.height(), left + third * 0.5f, card.y + 354.0f, Align::Center);
    ui::stat(r, "STARDUST", game_.stats().dust, left + third * 1.5f, card.y + 354.0f, Align::Center);
    ui::stat(r, "BEST CHAIN", game_.stats().bestStreak, left + third * 2.5f, card.y + 354.0f, Align::Center);
    goals_.draw(r, app_.save(), left, card.y + 472.0f, card.w - 160.0f, accent_);
    ui::goalToast(r, toast_, toastAge_, accent_);
    if (phaseTime_ >= kRetryDelay) {
        ui::hints(r, card.cx(), card.bottom() - 52.0f, {{"OK", "Launch again"}, {"BACK", "Title"}});
    }
}
