#include "games/echo_runner/echo_runner_screen.h"

#include <cmath>
#include <cstdio>

namespace {

constexpr Color kRealColor = rgb(0xE8EDF5);
constexpr Color kEchoColor = theme::kEchoRunner;
constexpr Color kRealSky = rgb(0x121722);
constexpr Color kEchoSky = rgb(0x1B1430);
constexpr float kDemoShift = 640.0f;  // the demo runs clear of the title card

Color worldColor(bool echo) { return echo ? kEchoColor : kRealColor; }

using Game = EchoRunnerGame;

}  // namespace

EchoRunnerScreen::EchoRunnerScreen(App& app)
    : GameScreen(app, "Echo Runner", theme::kEchoRunner) {
    game_.reset();
}

void EchoRunnerScreen::start() {
    game_.reset();
    particles_.clear();
    shake_ = 0.0f;
}

void EchoRunnerScreen::showReady() { start(); }

void EchoRunnerScreen::playKey(Key key, bool down) {
    // OK and Down shift worlds while held; that is read in tick().
    if (key == Key::Up && down) {
        const bool wasAirborne = game_.airborne();
        game_.jump();
        if (!wasAirborne) app_.mixer().play(Sfx::Swoosh, 1.25f, 0.6f);
    }
}

// Plays the title-screen demo.
void EchoRunnerScreen::autopilot() {
    const EchoObstacle* ahead = nullptr;
    for (int i = 0; i < Game::kMaxObstacles; ++i) {
        const EchoObstacle& o = game_.obstacles()[i];
        if (!o.active || o.kind == EchoObstacle::Kind::Shard) continue;
        if (o.x + o.width < Game::kRunnerX) continue;
        if (!ahead || o.x < ahead->x) ahead = &o;
    }
    if (!ahead) return;
    if (ahead->kind == EchoObstacle::Kind::Wall) {
        if (ahead->x - Game::kRunnerX < 420.0f) game_.setEcho(!ahead->echo);
    } else if (ahead->x - Game::kRunnerX < game_.speed() * 0.22f && !game_.airborne()) {
        game_.jump();
    }
}

void EchoRunnerScreen::tick(float dt) {
    particles_.update(dt);
    shake_ = std::max(0.0f, shake_ - dt);
    blend_ = approach(blend_, game_.echo() ? 1.0f : 0.0f, 22.0f, dt);
    if (phase_ == Phase::Over) return;

    const bool demo = phase_ == Phase::Ready;
    if (demo) {
        autopilot();
    } else {
        game_.setEcho(app_.held(Key::Ok) || app_.held(Key::Down));
    }

    for (int i = 0; i < 2; ++i) {  // small steps so nothing tunnels
        const EchoEvents events = game_.update(dt * 0.5f, app_.rng(), demo);
        if (events.collected) {
            particles_.burst(app_.rng(), events.at + Vec2{demo ? kDemoShift : 0.0f, 0.0f},
                             worldColor(game_.echo()), 14, 520.0f);
            if (!demo) app_.mixer().play(Sfx::Attach, 1.0f + game_.combo() * 0.06f);
        }
        if (events.jumped && !demo) app_.mixer().play(Sfx::Swoosh, 1.25f, 0.6f);
        if (events.crashed) {
            particles_.burst(app_.rng(), events.at, worldColor(game_.echo()), 48, 1100.0f);
            shake_ = 0.3f;
            finishRun();
            return;
        }
        if (demo && game_.distance() > 60000.0f) game_.reset();
    }
}

void EchoRunnerScreen::drawObstacle(Renderer& r, const EchoObstacle& o) {
    const Rect box{o.x, o.y, o.width, o.height};
    const bool solid = o.echo == game_.echo();

    if (o.kind == EchoObstacle::Kind::Barrier) {
        r.roundRect(box, 10.0f, theme::kGold);
        for (int i = 0; i < 2; ++i) {
            const float y = o.y + 16.0f + i * 22.0f;
            r.rect({o.x + 8.0f, y, o.width - 16.0f, 8.0f}, theme::kBackground.alpha(0.55f));
        }
        return;
    }
    const Color color = worldColor(o.echo);
    if (o.kind == EchoObstacle::Kind::Shard) {
        const Vec2 c{box.cx(), box.cy()};
        const Vec2 diamond[4] = {{c.x, o.y}, {box.right(), c.y}, {c.x, box.bottom()}, {o.x, c.y}};
        if (solid) {
            r.circle(c, 42.0f, color.alpha(0.14f));
            r.polygon(diamond, 4, color);
        } else {
            for (int i = 0; i < 4; ++i) r.line(diamond[i], diamond[(i + 1) % 4], 4.0f, color.alpha(0.4f));
        }
        return;
    }
    if (solid) {
        r.roundRect(box, 12.0f, color);
    } else {
        r.roundRect(box, 12.0f, color.alpha(0.08f));
        r.roundRectOutline(box.inset(2.0f), 10.0f, 4.0f, color.alpha(0.55f));
    }
}

void EchoRunnerScreen::drawRunner(Renderer& r) {
    const bool echo = game_.echo();
    const float size = Game::kRunnerSize;
    const float top = Game::kGround - game_.lift() - size;
    const float x = Game::kRunnerX;

    r.roundRect({x, top, size, size}, 18.0f, worldColor(echo));
    r.circle({x + size * 0.70f, top + size * 0.36f}, 8.0f, theme::kBackground);
    // Its reflection belongs to the other world.
    r.roundRect({x, Game::kGround + 14.0f + game_.lift() * 0.5f, size, size * 0.6f}, 14.0f,
                worldColor(!echo).alpha(0.12f));
}

void EchoRunnerScreen::drawWorld(Renderer& r) {
    const Color sky = mix(kRealSky, kEchoSky, blend_);
    const Color accent = mix(kRealColor, kEchoColor, blend_);
    const float ground = Game::kGround;

    r.rect({0, 0, Renderer::kWidth, ground}, sky);

    // Parallax skyline and floor dashes.
    const float far = std::fmod(game_.distance() * 0.18f, 320.0f);
    for (int i = 0; i < 7; ++i) {
        const float x = i * 320.0f - far;
        const float height = 130.0f + static_cast<float>((i * 97) % 5) * 34.0f;
        r.rect({x + 60.0f, ground - height, 120.0f, height}, accent.alpha(0.035f));
    }
    r.rect({0, ground, Renderer::kWidth, 4}, accent);
    const float near = std::fmod(game_.distance(), 240.0f);
    for (int i = 0; i < 9; ++i) {
        r.rect({i * 240.0f - near, ground + 150.0f, 110.0f, 4.0f}, accent.alpha(0.18f));
    }

    r.push();
    if (shake_ > 0.0f) {
        r.translate(app_.rng().range(-30.0f, 30.0f) * shake_, app_.rng().range(-30.0f, 30.0f) * shake_);
    }
    if (phase_ == Phase::Ready) r.translate(kDemoShift, 0.0f);
    for (int i = 0; i < Game::kMaxObstacles; ++i) {
        const EchoObstacle& o = game_.obstacles()[i];
        if (o.active) drawObstacle(r, o);
    }
    if (phase_ != Phase::Over) drawRunner(r);
    r.pop();

    particles_.draw(r);
}

void EchoRunnerScreen::drawHud(Renderer& r) {
    char text[32];
    std::snprintf(text, sizeof(text), "%d", game_.score());
    r.text(TextStyle::Display, text, 960.0f, 150.0f, theme::kText, Align::Center);
    if (game_.combo() > 1) {
        std::snprintf(text, sizeof(text), "SHARD \xC3\x97%d", game_.combo());
        r.text(TextStyle::Label, text, 960.0f, 254.0f, accent_, Align::Center);
    }
    ui::stat(r, "BEST", std::max(best(), game_.score()), 1824.0f, 64.0f, Align::Right);

    // Which world the runner is in.
    for (int i = 0; i < 2; ++i) {
        const bool active = game_.echo() == (i == 1);
        const Color color = worldColor(i == 1);
        const Rect chip{96.0f + i * 174.0f, 64.0f, 160.0f, 60.0f};
        r.roundRect(chip, 30.0f, active ? color : color.alpha(0.10f));
        r.text(TextStyle::Caption, i ? "ECHO" : "REAL", chip.cx(), chip.cy(),
               active ? theme::kBackground : color.alpha(0.6f), Align::Center);
    }
    if (phase_ == Phase::Playing) {
        ui::hints(r, Renderer::kWidth * 0.5f, 1020.0f, {{"OK", "Hold to shift"}, {"^", "Jump"}});
    }
}

void EchoRunnerScreen::drawReady(Renderer& r) {
    const Rect card = drawTitleCard(r, "Run through walls of the other world.");
    drawBest(r, card, card.y + 320.0f);

    const float x = card.x + 56.0f;
    float y = card.y + 500.0f;
    const char* rows[3] = {"Hold OK to shift into the Echo world", "Press UP to jump gold barriers",
                           "Only your own colour can touch you"};
    const Color dots[3] = {kEchoColor, theme::kGold, kRealColor};
    for (int i = 0; i < 3; ++i, y += 64.0f) {
        r.circle({x + 10.0f, y}, 10.0f, dots[i]);
        r.text(TextStyle::Caption, rows[i], x + 40.0f, y, theme::kText);
    }
    drawTitleFooter(r, card, nullptr, nullptr);
}
