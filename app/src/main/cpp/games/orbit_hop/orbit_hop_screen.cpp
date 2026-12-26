#include "games/orbit_hop/orbit_hop_screen.h"

#include <cmath>
#include <cstdio>

namespace {
constexpr float kDemoShift = 430.0f;  // keeps the demo clear of the title card
constexpr float kDegrees = kPi / 180.0f;
}  // namespace

OrbitHopScreen::OrbitHopScreen(App& app) : GameScreen(app, "Orbit Hop", theme::kOrbitHop) {
    Rng sky(12345);  // the same starfield every time
    for (Vec2& s : stars_) s = {sky.range(0.0f, Renderer::kWidth), sky.range(0.0f, Renderer::kHeight)};
    restart();
}

void OrbitHopScreen::restart() {
    game_.reset(app_.rng());
    particles_.clear();
    for (Vec2& p : trail_) p = game_.ship();
    praise_ = 0.0f;
}

void OrbitHopScreen::start() { restart(); }
void OrbitHopScreen::showReady() { restart(); }

void OrbitHopScreen::playKey(Key key, bool down) {
    if (down && (key == Key::Ok || key == Key::Up) && game_.launch()) {
        app_.mixer().play(Sfx::Swoosh, app_.rng().range(0.9f, 1.1f), 0.8f);
    }
}

void OrbitHopScreen::tick(float dt) {
    time_ += dt;
    particles_.update(dt);
    praise_ = std::max(0.0f, praise_ - dt * 1.5f);
    if (phase_ == Phase::Over) return;

    const bool demo = phase_ == Phase::Ready;
    constexpr int kSteps = 4;
    for (int i = 0; i < kSteps; ++i) {
        if (demo && !game_.flying() && game_.aimError() < 5.0f * kDegrees) game_.launch();
        const OrbitEvents events = game_.update(dt / kSteps, app_.rng());

        if (events.captured) {
            particles_.burst(app_.rng(), events.at, accent_, events.perfect ? 22 : 8, 620.0f);
            if (events.perfect) praise_ = 1.0f;
            if (!demo) {
                if (events.perfect) app_.mixer().play(Sfx::Perfect, 1.0f + game_.combo() * 0.08f);
                else app_.mixer().play(Sfx::Attach, 1.0f);
            }
        }
        if (events.star) {
            particles_.burst(app_.rng(), events.at, theme::kGold, 16, 480.0f);
            if (!demo) app_.mixer().play(Sfx::Perfect, 1.6f);
        }
        if (events.died) {
            if (demo) {
                restart();
            } else {
                particles_.burst(app_.rng(), events.at, theme::kText, 40, 900.0f);
                finishRun();
            }
            break;
        }
    }
    trail_[trailHead_] = game_.ship();
    trailHead_ = (trailHead_ + 1) % kTrail;
}

void OrbitHopScreen::drawPlanets(Renderer& r) {
    const int current = game_.current();
    for (int i = game_.oldest(); i <= current + 1; ++i) {
        const Vec2 p = game_.planet(i);
        const bool isCurrent = i == current;
        const bool isTarget = i == current + 1;
        const Color color = isTarget ? accent_ : isCurrent ? theme::kText : theme::kStroke;

        r.circle(p, 62.0f, color.alpha(0.05f));
        r.ring(p, OrbitHopGame::kOrbit, 3.0f, color.alpha(isTarget ? 0.8f : 0.25f));
        r.circle(p, 34.0f, isTarget ? accent_ : theme::kSurfaceHigh);
        r.circle(p + Vec2{-9.0f, -9.0f}, 11.0f, theme::kText.alpha(isTarget ? 0.45f : 0.12f));
        if (isTarget) {
            const float pulse = std::fmod(time_, 1.2f) / 1.2f;
            r.ring(p, OrbitHopGame::kOrbit + pulse * 34.0f, 3.0f, accent_.alpha(0.5f * (1.0f - pulse)));
        }
        if (isCurrent && !game_.flying() && phase_ != Phase::Ready) {
            // The fuse: time left before the ship is lost.
            const float fuse = game_.fuse();
            r.arc(p, OrbitHopGame::kOrbit + 18.0f, 8.0f, -kPi * 0.5f, kTau * fuse,
                  mix(theme::kDanger, theme::kTextDim, fuse * 2.0f - 0.3f), true);
        }
    }

    if (game_.hasStar()) {
        const Vec2 c = game_.star();
        const float size = 19.0f + std::sin(time_ * 5.0f) * 2.0f;
        const Vec2 tall[4] = {c + Vec2{0, -size}, c + Vec2{size * 0.32f, 0}, c + Vec2{0, size},
                              c + Vec2{-size * 0.32f, 0}};
        const Vec2 wide[4] = {c + Vec2{-size, 0}, c + Vec2{0, -size * 0.32f}, c + Vec2{size, 0},
                              c + Vec2{0, size * 0.32f}};
        r.circle(c, 30.0f, theme::kGold.alpha(0.12f));
        r.polygon(tall, 4, theme::kGold);
        r.polygon(wide, 4, theme::kGold);
    }
}

void OrbitHopScreen::drawShip(Renderer& r) {
    for (int i = 1; i < kTrail; ++i) {
        const Vec2 a = trail_[(trailHead_ + i - 1) % kTrail];
        const Vec2 b = trail_[(trailHead_ + i) % kTrail];
        const float t = static_cast<float>(i) / kTrail;
        r.line(a, b, 3.0f + t * 12.0f, accent_.alpha(t * 0.45f));
    }

    if (!game_.flying()) {
        const float error = game_.aimError();
        const bool perfect = error <= OrbitHopGame::kPerfectAngle;
        const Color color = perfect ? accent_
                                    : theme::kText.alpha(error < 22.0f * kDegrees ? 0.75f : 0.25f);
        const Vec2 heading = game_.heading();
        for (int i = 1; i <= 7; ++i) {
            r.circle(game_.ship() + heading * (18.0f + i * 25.0f), perfect ? 6.0f : 4.5f, color);
        }
    }
    r.circle(game_.ship(), 24.0f, theme::kText.alpha(0.14f));
    r.circle(game_.ship(), 14.0f, theme::kText);
}

void OrbitHopScreen::drawWorld(Renderer& r) {
    // Distant stars drift down as the climb goes on.
    for (int i = 0; i < 70; ++i) {
        const float depth = 0.08f + (i % 3) * 0.07f;
        float y = std::fmod(stars_[i].y - game_.cameraY() * depth, Renderer::kHeight);
        if (y < 0.0f) y += Renderer::kHeight;
        const float size = 3.0f + i % 3;
        r.rect({stars_[i].x, y, size, size}, theme::kText.alpha(0.10f + (i % 3) * 0.08f));
    }

    r.push();
    r.translate(phase_ == Phase::Ready ? kDemoShift : 0.0f, -game_.cameraY());
    drawPlanets(r);
    if (phase_ != Phase::Over) drawShip(r);
    particles_.draw(r);
    r.pop();
}

void OrbitHopScreen::drawHud(Renderer& r) {
    char text[24];
    std::snprintf(text, sizeof(text), "%d", game_.score());
    r.text(TextStyle::Display, text, 96.0f, 150.0f, theme::kText);
    ui::stat(r, "BEST", std::max(best(), game_.score()), 1824.0f, 64.0f, Align::Right);

    if (game_.combo() > 0) {
        std::snprintf(text, sizeof(text), "COMBO \xC3\x97%d", game_.combo());
        r.text(TextStyle::Label, text, 96.0f, 262.0f, accent_);
    }
    if (praise_ > 0.0f) {
        r.text(TextStyle::Label, "PERFECT", 96.0f, 322.0f, theme::kText.alpha(praise_ * 2.0f));
    }
    if (phase_ == Phase::Playing) ui::hints(r, 190.0f, 1020.0f, {{"OK", "Launch"}});
}

void OrbitHopScreen::drawReady(Renderer& r) {
    const Rect card = drawTitleCard(r, "Time each launch to the next planet.");
    drawBest(r, card, card.y + 320.0f);

    const float x = card.x + 56.0f;
    float y = card.y + 500.0f;
    const char* rows[3] = {"A lit aim line means a perfect shot", "Chain perfects for up to 5 points",
                           "Leave before the ring around you runs out"};
    const Color dots[3] = {accent_, theme::kGold, theme::kDanger};
    for (int i = 0; i < 3; ++i, y += 64.0f) {
        r.circle({x + 10.0f, y}, 10.0f, dots[i]);
        r.text(TextStyle::Caption, rows[i], x + 40.0f, y, theme::kText);
    }
    drawTitleFooter(r, card, nullptr, nullptr);
}
