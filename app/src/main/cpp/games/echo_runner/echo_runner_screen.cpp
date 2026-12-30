#include "games/echo_runner/echo_runner_screen.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <iterator>

namespace {

constexpr float kDemoShift = 700.0f;  // the demo runs clear of the title card
constexpr Color kWhite = rgb(0xFFFFFF);

using Game = EchoRunnerGame;
using Kind = EchoObstacle::Kind;
using Type = EchoEvent::Type;
using echoart::kEcho;
using echoart::kReal;
using echoart::kSolid;
using echoart::worldColor;

enum Stat { kMetres, kShards, kCloses, kZone, kJumps, kMult, kOverdrives, kSmashes, kScore, kPowers, kStats };

constexpr Goal kGoals[] = {
    {kMetres, 400, "Run 400 metres"},
    {kShards, 15, "Grab 15 shards in one run"},
    {kCloses, 3, "Make 3 close shifts in one run"},
    {kZone, 2, "Reach the Crystal Caves"},
    {kJumps, 20, "Jump 20 times in one run"},
    {kMult, 3, "Build a \xC3\x97" "3 multiplier"},
    {kOverdrives, 1, "Trigger Overdrive"},
    {kSmashes, 6, "Smash 6 things in one run"},
    {kZone, 3, "Reach the Ember Dunes"},
    {kScore, 2000, "Score 2,000"},
    {kPowers, 3, "Collect 3 power-ups in one run"},
    {kShards, 60, "Grab 60 shards in one run"},
    {kMult, 5, "Build a \xC3\x97" "5 multiplier"},
    {kCloses, 10, "Make 10 close shifts in one run"},
    {kZone, 4, "Reach the Storm Spires"},
    {kOverdrives, 2, "Trigger Overdrive twice in a run"},
    {kScore, 6000, "Score 6,000"},
    {kZone, 5, "Reach The Void"},
    {kSmashes, 25, "Smash 25 things in one run"},
    {kMetres, 4000, "Run 4,000 metres"},
    {kScore, 15000, "Score 15,000"},
};

constexpr int kUnlockAt[echoart::kSkins] = {0, 3, 6, 10, 15};  // missions completed

void pill(Renderer& r, const char* text, float x, float y, Color color) {
    const float width = r.textWidth(TextStyle::Caption, text) + 40.0f;
    x = std::min(x, Renderer::kWidth - width * 0.5f - 16.0f);  // whole, as soon as its cause shows
    const Rect box{x - width * 0.5f, y - 24.0f, width, 48.0f};
    r.roundRect(box, 24.0f, rgb(0x0B0A18).alpha(0.85f));
    r.roundRectOutline(box.inset(1.5f), 22.0f, 3.0f, color);
    r.text(TextStyle::Caption, text, x, y, kWhite, Align::Center);
}

}  // namespace

EchoRunnerScreen::EchoRunnerScreen(App& app)
    : GameScreen(app, "Echo Runner", theme::kEchoRunner),
      goals_(kGoals, static_cast<int>(std::size(kGoals)), "ECHO_GOALS") {
    showReady();
}

EchoRunnerScreen::~EchoRunnerScreen() { app_.mixer().music(Music::Count); }

int EchoRunnerScreen::skin() const {
    return std::max(0, std::min(app_.save().get("ECHO_SKIN"), echoart::kSkins - 1));
}

void EchoRunnerScreen::start() {
    app_.mixer().stop(Sfx::EchoShatter);
    app_.mixer().stop(Sfx::EchoFall);
    game_.reset();
    fx_.clear();
    shake_ = flash_ = blend_ = 0.0f;
    zone_ = zoneFrom_ = 0;
    zoneFade_ = 1.0f;
    banner_ = toastAge_ = 99.0f;
    toast_ = nullptr;
    wasEcho_ = false;
    for (echoart::Pose& p : history_) p = {Game::kRunnerX, Game::kGround, 0.0f, 0.0f, false, false};
}

void EchoRunnerScreen::showReady() {
    start();
    music(0.55f);
}

void EchoRunnerScreen::music(float level) { app_.mixer().music(Music::EchoNeon, level); }

void EchoRunnerScreen::recordReach() {
    if (game_.metres() > app_.save().get("ECHO_FARTHEST")) app_.save().set("ECHO_FARTHEST", game_.metres());
}

void EchoRunnerScreen::onPause() {
    checkGoals(true);  // the run may be quit from here
    recordReach();
    music(0.25f);
}

void EchoRunnerScreen::readyKey(Key key) {
    if (key != Key::Left && key != Key::Right) return;
    const int done = goals_.completed(app_.save());
    int next = skin();
    for (int i = 0; i < echoart::kSkins; ++i) {
        next = (next + (key == Key::Right ? 1 : echoart::kSkins - 1)) % echoart::kSkins;
        if (done >= kUnlockAt[next]) break;
    }
    app_.mixer().play(next == skin() ? Sfx::Error : Sfx::Select);
    app_.save().set("ECHO_SKIN", next);
}

void EchoRunnerScreen::playKey(Key key, bool down) {
    // OK shifts worlds while held; that is read in tick().
    if (key == Key::Up && down) {
        const int jumps = game_.stats().jumps;
        game_.jump();
        if (game_.stats().jumps != jumps) {
            app_.mixer().play(Sfx::EmberJump, app_.rng().range(0.95f, 1.08f), 0.7f);
        }
    } else if (key == Key::Down) {
        if (down && game_.airborne()) app_.mixer().play(Sfx::EmberDash, 1.4f, 0.5f);
        game_.setSlide(down);
    }
}

// Plays the title-screen demo.
void EchoRunnerScreen::autopilot() {
    const float speed = game_.speed();
    const float centre = Game::kRunnerX + Game::kRunnerSize * 0.5f;
    bool echo = game_.echo(), jump = false, slide = false, bridged = false;
    float nearest = 1e9f;
    for (int i = 0; i < Game::kMaxObstacles; ++i) {
        const EchoObstacle& o = game_.obstacles()[i];
        if (!o.active || o.x + o.width < Game::kRunnerX) continue;
        const float away = o.x - (Game::kRunnerX + Game::kRunnerSize);
        switch (o.kind) {
            case Kind::Wall:
            case Kind::Glitch:
                if (away < speed * 0.3f && away < nearest) {
                    nearest = away;
                    echo = o.finalWorld == 0 && o.kind == Kind::Glitch ? true : o.world == 0;
                }
                break;
            case Kind::Bridge:
                if (o.x < centre + speed * 0.07f && o.x + o.width > centre + speed * 0.02f) {
                    echo = o.world == 1;
                    bridged = true;
                }
                break;
            case Kind::Platform:
                if (o.world != EchoObstacle::kBoth && away < speed * 0.2f) echo = o.world == 1;
                break;
            case Kind::Hurdle:
            case Kind::Saw: jump |= away < speed * 0.13f && away > -20.0f; break;
            case Kind::Beam: slide |= away < speed * 0.09f; break;
            case Kind::Pit: jump |= away < 0.0f && o.x > centre - 30.0f && !bridged; break;
            default: break;
        }
    }
    game_.setEcho(echo);
    game_.setSlide(slide);
    if (jump && !bridged && !game_.airborne()) game_.jump();
}

void EchoRunnerScreen::handle(const EchoEvents& events, bool demo) {
    Mixer& mixer = app_.mixer();
    Rng& rng = app_.rng();
    char text[28];
    for (int i = 0; i < events.count; ++i) {
        const EchoEvent& e = events.list[i];
        const bool sound = !demo;
        switch (e.type) {
            case Type::Jumped:
                if (sound) mixer.play(Sfx::EmberJump, 1.0f, 0.7f);
                break;
            case Type::Landed:
                for (int k = 0; k < 5; ++k) {
                    fx_.emit(e.at + Vec2{rng.range(-30.0f, 30.0f), 0.0f},
                             {rng.range(-260.0f, 60.0f), rng.range(-140.0f, -30.0f)},
                             kWhite.alpha(0.6f), 7.0f, 0.3f, 500.0f);
                }
                if (sound) mixer.play(Sfx::EmberLand, rng.range(0.9f, 1.1f), 0.45f);
                break;
            case Type::Slid:
                if (sound) mixer.play(Sfx::EmberSlide, 1.0f, 0.65f);
                break;
            case Type::Shard:
                fx_.burst(rng, e.at, worldColor(e.world), 7, 380.0f, 0.0f, true);
                if (sound) {
                    mixer.play(Sfx::EmberGlim, 1.0f + (game_.multiplier() - 1) * 0.09f + rng.range(0.0f, 0.04f), 0.6f);
                }
                break;
            case Type::Close:
                std::snprintf(text, sizeof(text), "CLOSE SHIFT +%d", e.value);
                fx_.popup(e.at, text, kSolid);
                fx_.wave({Game::kRunnerX + 36.0f, e.at.y + 60.0f}, kWhite, 30.0f, 170.0f);
                if (sound) mixer.play(Sfx::Perfect, 1.35f);
                break;
            case Type::Smashed:
                std::snprintf(text, sizeof(text), "+%d", e.value);
                fx_.popup(e.at + Vec2{40.0f, -40.0f}, text, kWhite, 0.9f);
                fx_.burst(rng, e.at, e.world < 2 ? worldColor(e.world) : kSolid, 22, 900.0f, 1500.0f, true);
                shake_ = std::max(shake_, 0.14f);
                if (sound) mixer.play(Sfx::EmberBreak, rng.range(0.9f, 1.15f), 0.8f);
                break;
            case Type::ShieldBroke:
                fx_.popup(e.at + Vec2{0.0f, -90.0f}, "SHIELD SAVED YOU", kReal);
                fx_.wave(e.at, kWhite, 40.0f, 260.0f, 0.5f, 14.0f);
                shake_ = 0.3f;
                if (sound) mixer.play(Sfx::EmberWardBreak);
                break;
            case Type::Power: {
                static constexpr const char* kNames[3] = {"SHIELD", "MAGNET", "ECHO TWIN"};
                fx_.popup({Game::kRunnerX + 60.0f, e.at.y - 80.0f}, kNames[e.value], kWhite);
                fx_.wave(e.at, kWhite, 20.0f, 190.0f);
                if (sound) mixer.play(Sfx::EmberPick);
                break;
            }
            case Type::Overdrive:
                bannerTop_ = "BOTH WORLDS ARE YOURS";
                bannerText_ = "OVERDRIVE";
                banner_ = 0.0f;
                flash_ = 0.5f;
                fx_.wave(e.at, kWhite, 30.0f, 700.0f, 0.6f, 24.0f);
                if (sound) mixer.play(Sfx::EmberFlare);
                break;
            case Type::OverdriveEnd:
                if (sound) mixer.play(Sfx::Swoosh, 0.6f);
                break;
            case Type::Zone:
                zoneFrom_ = zone_;
                zone_ = game_.zone();
                zoneFade_ = 0.0f;
                std::snprintf(bannerBuffer_, sizeof(bannerBuffer_), "ZONE %d  +%d", e.value + 1, 100 * std::min(e.value, 10));
                bannerTop_ = bannerBuffer_;
                bannerText_ = echoart::zoneName(zone_);
                banner_ = 0.0f;
                if (sound) mixer.play(Sfx::EmberRegion, 1.0f, 0.8f);
                break;
            case Type::Crashed:
                fx_.burst(rng, e.at, worldColor(e.world), 40, 1100.0f, 1400.0f, true);
                fx_.burst(rng, e.at, kWhite, 20, 700.0f);
                fx_.wave(e.at, kWhite, 20.0f, 320.0f, 0.5f, 18.0f);
                shake_ = 0.45f;
                break;
        }
    }
}

void EchoRunnerScreen::checkGoals(bool all) {
    const EchoStats& s = game_.stats();
    const int stats[kStats] = {game_.metres(),  s.shards,       s.closes,  game_.zoneNumber() + 1,
                               s.jumps,         s.bestMult,     s.overdrives, s.smashes,
                               game_.score(),   s.powers};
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

void EchoRunnerScreen::tick(float dt) {
    time_ += dt;
    toastAge_ += dt;
    banner_ += dt;
    fx_.update(dt);
    shake_ = std::max(0.0f, shake_ - dt);
    flash_ = std::max(0.0f, flash_ - dt * 1.6f);
    zoneFade_ = std::min(1.0f, zoneFade_ + dt * 0.8f);
    blend_ = approach(blend_, game_.echo() ? 1.0f : 0.0f, 18.0f, dt);
    if (phase_ == Phase::Over) {
        music(0.3f);
        return;
    }

    const bool demo = phase_ == Phase::Ready;
    music(demo ? 0.55f : game_.overdrive() > 0.0f ? 1.1f : 0.85f);
    if (demo) {
        autopilot();
    } else {
        game_.setEcho(app_.held(Key::Ok));
        if (!app_.held(Key::Down)) game_.setSlide(false);
    }

    const Vec2 body{Game::kRunnerX + 36.0f, Game::kGround - game_.lift() - 36.0f};
    if (game_.echo() != wasEcho_) {
        wasEcho_ = game_.echo();
        fx_.wave(body, worldColor(wasEcho_), 30.0f, 150.0f, 0.3f, 10.0f);
        if (!demo) app_.mixer().play(Sfx::Swoosh, wasEcho_ ? 1.55f : 1.15f, 0.45f);
    }

    for (int i = 0; i < 4; ++i) {  // small steps so nothing tunnels
        const EchoEvents events = game_.update(dt * 0.25f, app_.rng(), demo);
        handle(events, demo);
        if (events.has(Type::Crashed)) {
            app_.mixer().play(game_.lift() < -20.0f ? Sfx::EchoFall : Sfx::EchoShatter);
            checkGoals(true);
            recordReach();
            finishRun(false);  // the death sound stands in for the jingle
            return;
        }
    }
    if (demo && game_.zoneNumber() >= Game::kZones) showReady();

    // Sparks under a slide, a rainbow wake in Overdrive.
    if (game_.sliding()) {
        fx_.emit({Game::kRunnerX + 66.0f, Game::kGround - game_.lift() - 4.0f},
                 {app_.rng().range(-600.0f, -200.0f), app_.rng().range(-300.0f, -40.0f)}, kSolid, 7.0f, 0.25f, 900.0f);
    }
    if (game_.overdrive() > 0.0f) {
        fx_.emit(body + Vec2{-24.0f, app_.rng().range(-30.0f, 30.0f)},
                 {app_.rng().range(-900.0f, -500.0f), app_.rng().range(-60.0f, 60.0f)},
                 hsv(time_ * 400.0f, 0.6f, 1.0f), 14.0f, 0.5f);
    }

    stride_ = std::fmod(stride_ + dt * game_.speed() / 48.0f, kTau * 8.0f);
    head_ = (head_ + 1) % kHistory;
    history_[head_] = {Game::kRunnerX, Game::kGround - game_.lift(), stride_, game_.velocity(),
                       game_.airborne(), game_.sliding()};
    if (!demo) checkGoals();
}

// The runner's pose `age` frames ago.
echoart::Pose EchoRunnerScreen::pose(int age) const { return history_[(head_ + kHistory - age) % kHistory]; }

void EchoRunnerScreen::drawRunners(Renderer& r) {
    const int world = game_.echo() ? 1 : 0;
    const float overdrive = game_.overdrive();
    const Color color = overdrive > 0.0f ? hsv(time_ * 420.0f, 0.55f, 1.0f) : worldColor(world);

    // The echoes: where the runner was a moment ago, in the other world's colour.
    for (int i = 3; i >= 1; --i) {
        echoart::Pose past = pose(i * 4);
        past.x -= i * 34.0f;
        const Color ghost = overdrive > 0.0f ? hsv(time_ * 420.0f - i * 60.0f, 0.6f, 1.0f) : worldColor(world ^ 1);
        echoart::afterimage(r, past, ghost.alpha((overdrive > 0.0f ? 0.42f : 0.2f) - i * 0.045f));
    }
    if (game_.twin() > 0.0f) {
        echoart::Pose twin = pose(7);
        twin.x -= 130.0f;
        const float fading = game_.twin() < 2.0f && std::fmod(time_, 0.25f) < 0.12f ? 0.25f : 0.62f;
        echoart::runner(r, twin, skin(), worldColor(world ^ 1), time_ + 0.3f, fading);
    }

    const echoart::Pose now = pose(0);
    const bool blink = game_.grace() > 0.0f && std::fmod(time_, 0.16f) < 0.08f;
    echoart::runner(r, now, skin(), color, time_, blink ? 0.4f : 1.0f);

    const Vec2 body{now.x + 36.0f, now.feet - (now.sliding ? 20.0f : 38.0f)};
    if (game_.shield()) {
        r.glow(body, 74.0f, kReal.alpha(0.16f));
        for (int i = 0; i < 6; ++i) {
            const Vec2 a = body + fromAngle(time_ * 1.4f + i * kTau / 6.0f) * 62.0f;
            const Vec2 b = body + fromAngle(time_ * 1.4f + (i + 1) * kTau / 6.0f) * 62.0f;
            r.line(a, b, 4.0f, kReal.alpha(0.85f));
        }
    }
    if (game_.magnet() > 0.0f) {
        const float pulse = 1.0f - std::fmod(time_ * 1.8f, 1.0f);
        r.ring(body, 70.0f + pulse * 110.0f, 4.0f, kSolid.alpha(0.5f * (1.0f - pulse)));
    }
}

void EchoRunnerScreen::drawHints(Renderer& r) {
    if (game_.overdrive() > 0.0f) return;  // nothing to teach while everything shatters
    for (int i = 0; i < Game::kMaxObstacles; ++i) {
        const EchoObstacle& o = game_.obstacles()[i];
        if (!o.active || o.hint == EchoObstacle::Hint::None || o.x < Game::kRunnerX - 30.0f ||
            o.x > Renderer::kWidth) {
            continue;
        }
        const char* text = "";
        float y = Game::kGround - 250.0f;
        switch (o.hint) {
            case EchoObstacle::Hint::Shift:
                text = o.world == 0 ? "HOLD OK to pass" : "LET GO of OK";
                y = o.y - 56.0f;
                break;
            case EchoObstacle::Hint::Jump: text = "UP to jump"; break;
            case EchoObstacle::Hint::Slide:
                text = "DOWN to slide";
                y = o.y - 50.0f;
                break;
            case EchoObstacle::Hint::Bridge:
                text = o.world == 0 ? "Cross without OK" : "Cross holding OK";
                y = Game::kGround + 80.0f;
                break;
            case EchoObstacle::Hint::Platform:
                text = "UP to climb";
                y = o.y - 110.0f;
                break;
            case EchoObstacle::Hint::Glitch:
                text = "Wait for it to settle";
                y = o.y - 56.0f;
                break;
            case EchoObstacle::Hint::None: break;
        }
        pill(r, text, o.x + std::min(o.width * 0.5f, 120.0f), y,
             o.kind == Kind::Wall || o.kind == Kind::Bridge ? worldColor(o.world) : kSolid);
    }
}

void EchoRunnerScreen::drawWorld(Renderer& r) {
    const bool demo = phase_ == Phase::Ready;
    const float shift = demo ? kDemoShift : 0.0f;
    const echoart::Scene scene{zone_, zoneFrom_, zoneFade_, blend_, game_.distance(), time_,
                               saturate(game_.overdrive())};
    r.push();
    if (shake_ > 0.0f) {
        r.translate(app_.rng().range(-32.0f, 32.0f) * shake_, app_.rng().range(-32.0f, 32.0f) * shake_);
    }
    echoart::backdrop(r, scene);
    echoart::floor(r, scene, game_, shift);

    r.push();
    r.translate(shift, 0.0f);
    // Floors first, then what stands on them, then the pickups.
    for (int layer = 0; layer < 3; ++layer) {
        for (int i = 0; i < Game::kMaxObstacles; ++i) {
            const EchoObstacle& o = game_.obstacles()[i];
            if (!o.active) continue;
            const int depth = o.kind == Kind::Bridge || o.kind == Kind::Platform ? 0
                              : o.kind == Kind::Shard || o.kind == Kind::Power   ? 2
                                                                                 : 1;
            if (depth != layer || o.x + shift > Renderer::kWidth + 80.0f || o.x + o.width + shift < -80.0f) continue;
            echoart::obstacle(r, game_, o, zone_, time_);
        }
    }
    if (phase_ != Phase::Over) drawRunners(r);
    fx_.draw(r);
    r.pop();
    r.pop();

    if (game_.overdrive() > 0.0f) {
        const Color rainbow = hsv(time_ * 200.0f, 0.65f, 1.0f);
        const float alpha = 0.35f * saturate(game_.overdrive());
        r.verticalGradient({0, 0, Renderer::kWidth, 90}, rainbow.alpha(alpha), rainbow.alpha(0.0f));
        r.verticalGradient({0, Renderer::kHeight - 90, Renderer::kWidth, 90}, rainbow.alpha(0.0f), rainbow.alpha(alpha));
    }
    if (flash_ > 0.0f) r.rect({0, 0, Renderer::kWidth, Renderer::kHeight}, kWhite.alpha(flash_ * 0.6f));
    if (!demo) drawHints(r);
    r.push();
    r.translate(shift, 0.0f);
    fx_.drawPopups(r);
    r.pop();
}

void EchoRunnerScreen::drawHud(Renderer& r) {
    char text[32];
    const Color dim = kWhite.alpha(0.6f);
    r.verticalGradient({0, 0, Renderer::kWidth, 250}, rgb(0x05040C).alpha(0.55f), rgb(0x05040C).alpha(0.0f));

    std::snprintf(text, sizeof(text), "%d", game_.score());
    r.text(TextStyle::Display, text, 960.0f, 100.0f, kWhite, Align::Center, 0.9f);
    if (game_.multiplier() > 1) {
        const float x = 972.0f + r.textWidth(TextStyle::Display, text, 0.9f) * 0.5f;
        std::snprintf(text, sizeof(text), "\xC3\x97%d", game_.multiplier());
        r.text(TextStyle::Heading, text, x + 14.0f, 92.0f, kSolid);
        r.roundRect({x + 14.0f, 128.0f, 68.0f, 8.0f}, 4.0f, kWhite.alpha(0.15f));
        r.roundRect({x + 14.0f, 128.0f, 68.0f * saturate(game_.chain()), 8.0f}, 4.0f, kSolid);
    }

    // The resonance meter.
    const bool over = game_.overdrive() > 0.0f;
    constexpr int kCells = 16;
    for (int i = 0; i < kCells; ++i) {
        const bool lit = game_.meter() * kCells > i + 0.05f;
        const Color c = over ? hsv(time_ * 300.0f + i * 20.0f, 0.6f, 1.0f) : mix(kReal, kEcho, i / (kCells - 1.0f));
        const float x = 960.0f - kCells * 15.0f + i * 30.0f;
        r.quad({x + 8, 172}, {x + 34, 172}, {x + 26, 188}, {x, 188}, lit ? c : kWhite.alpha(0.13f));
    }
    r.text(TextStyle::Caption, over ? "OVERDRIVE!" : "RESONANCE", 960.0f, 214.0f, over ? kWhite : dim, Align::Center);

    // Which world the runner is in.
    for (int i = 0; i < 2; ++i) {
        const bool active = over || game_.echo() == (i == 1);
        const Color color = worldColor(i);
        const Rect chip{72.0f + i * 174.0f, 52.0f, 160.0f, 60.0f};
        r.roundRect(chip, 30.0f, active ? color : color.alpha(0.12f));
        r.text(TextStyle::Caption, i ? "ECHO" : "REAL", chip.cx(), chip.cy(),
               active ? theme::kBackground : color.alpha(0.7f), Align::Center);
    }
    // Running power-ups and how long they have left.
    float x = 104.0f;
    const auto chip = [&](EchoObstacle::Power power, float left, float total) {
        const Vec2 c{x, 162.0f};
        r.circle(c, 30.0f, rgb(0x0B0A18).alpha(0.7f));
        r.arc(c, 32.0f, 5.0f, -kPi * 0.5f, kTau * saturate(left / total), kSolid);
        echoart::powerIcon(r, c, static_cast<int>(power), 16.0f, kWhite);
        x += 82.0f;
    };
    if (game_.shield()) chip(EchoObstacle::Power::Shield, 1.0f, 1.0f);
    if (game_.magnet() > 0.0f) chip(EchoObstacle::Power::Magnet, game_.magnet(), Game::kMagnetSeconds);
    if (game_.twin() > 0.0f) chip(EchoObstacle::Power::Twin, game_.twin(), Game::kTwinSeconds);

    ui::stat(r, "BEST", std::max(best(), game_.score()), 1848.0f, 56.0f, Align::Right);
    std::snprintf(text, sizeof(text), "%d m", game_.metres());
    r.text(TextStyle::Body, text, 1848.0f, 176.0f, kWhite, Align::Right);
    const float into = game_.metres() / Game::kZoneMetres - game_.zoneNumber();
    r.roundRect({1648.0f, 206.0f, 200.0f, 8.0f}, 4.0f, kWhite.alpha(0.15f));
    r.roundRect({1648.0f, 206.0f, 200.0f * saturate(into), 8.0f}, 4.0f, accent_);
    r.text(TextStyle::Caption, echoart::zoneName(game_.zone()), 1848.0f, 240.0f, dim, Align::Right);

    if (banner_ < 2.4f && phase_ == Phase::Playing) {
        const float alpha = saturate(banner_ * 5.0f) * saturate((2.4f - banner_) * 3.0f);
        const float slide = (1.0f - easeOutCubic(banner_ * 3.0f)) * 120.0f;
        r.text(TextStyle::Caption, bannerTop_, 960.0f - slide, 300.0f, kSolid.alpha(alpha), Align::Center);
        r.text(TextStyle::Title, bannerText_, 960.0f + slide, 356.0f, kWhite.alpha(alpha), Align::Center);
    }
    ui::goalToast(r, toast_, toastAge_, accent_);
    if (phase_ == Phase::Playing && game_.metres() < 120) {
        ui::hints(r, Renderer::kWidth * 0.5f, 1030.0f,
                  {{"OK", "Hold to shift"}, {"^", "Jump"}, {"v", "Slide"}}, kWhite);
    }
}

void EchoRunnerScreen::drawReady(Renderer& r) {
    const Rect card = drawTitleCard(r, "Two worlds. Stay in the right one.");
    const float x = card.x + 56.0f;
    drawBest(r, card, card.y + 298.0f);
    char text[48];
    std::snprintf(text, sizeof(text), "%d m", app_.save().get("ECHO_FARTHEST"));
    ui::stat(r, "FARTHEST", text, x + 320.0f, card.y + 298.0f, Align::Left, theme::kText, TextStyle::Title);

    goals_.draw(r, app_.save(), x, card.y + 436.0f, card.w - 112.0f, accent_);

    // Choosing a runner, with the next one to unlock.
    const int done = goals_.completed(app_.save());
    const Rect box{x, card.y + 612.0f, card.w - 112.0f, 108.0f};
    r.roundRect(box, 20.0f, theme::kSurfaceHigh);
    echoart::runner(r, {box.x + 70.0f, box.bottom() - 16.0f, time_ * 11.0f, 0.0f, false, false}, skin(),
                    mix(kReal, kEcho, 0.5f + 0.5f * std::sin(time_ * 1.5f)), time_, 1.0f);
    r.text(TextStyle::Label, echoart::skinName(skin()), box.x + 190.0f, box.y + 38.0f, theme::kText);
    int next = 0;
    while (next < echoart::kSkins && done >= kUnlockAt[next]) ++next;
    if (next < echoart::kSkins) {
        std::snprintf(text, sizeof(text), "%s: %d more missions", echoart::skinName(next), kUnlockAt[next] - done);
    } else {
        std::snprintf(text, sizeof(text), "Every runner unlocked");
    }
    r.text(TextStyle::Caption, text, box.x + 190.0f, box.y + 78.0f, theme::kTextDim);
    ui::chevron(r, {box.right() - 78.0f, box.cy()}, 18.0f, kPi, accent_);
    ui::chevron(r, {box.right() - 36.0f, box.cy()}, 18.0f, 0.0f, accent_);

    drawTitleFooter(r, card, "<>", "Runner");
}

void EchoRunnerScreen::drawOver(Renderer& r) {
    // Let the wreck be seen before the card covers it.
    if (phaseTime_ < 0.4f) return;
    const Rect card = drawModal(r, 700.0f, 720.0f);
    char text[48];
    r.text(TextStyle::Heading, "Wiped Out", card.cx(), card.y + 92.0f, theme::kText, Align::Center);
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
    std::snprintf(text, sizeof(text), "%d m", game_.metres());
    ui::stat(r, "DISTANCE", text, left + third * 0.5f, card.y + 354.0f, Align::Center);
    ui::stat(r, "SHARDS", game_.stats().shards, left + third * 1.5f, card.y + 354.0f, Align::Center);
    ui::stat(r, "CLOSE", game_.stats().closes, left + third * 2.5f, card.y + 354.0f, Align::Center);
    goals_.draw(r, app_.save(), left, card.y + 472.0f, card.w - 160.0f, accent_);
    ui::goalToast(r, toast_, toastAge_, accent_);
    if (phaseTime_ >= kRetryDelay) {
        ui::hints(r, card.cx(), card.bottom() - 52.0f, {{"OK", "Run again"}, {"BACK", "Title"}});
    }
}
