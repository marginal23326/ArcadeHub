#include "games/block_stack/block_stack_screen.h"

#include <cmath>
#include <cstdio>

#include "games/block_stack/iso_block.h"

namespace {
constexpr float kFocusY = 670.0f;     // screen y of the tower top
constexpr float kPedestal = 460.0f;
constexpr float kRingCenterY = 560.0f;
constexpr float kRingStart = 120.0f;
constexpr float kRingStep = 48.0f;
constexpr float kRingWidth = 43.0f;

float ringRadius(int level) { return kRingStart + level * kRingStep; }
}  // namespace

BlockStackScreen::BlockStackScreen(App& app)
    : GameScreen(app, "Block Stack", theme::kBlockStack) {
    mode_ = app.save().get("BS_MODE") == 1 ? StackMode::Orbit : StackMode::Classic;
    reset();
}

const char* BlockStackScreen::bestKey() const {
    // Key names are kept from version 1.x so records carry over.
    return mode_ == StackMode::Classic ? "BS_HIGHSCORE_LINEAR" : "BS_HIGHSCORE_ORBIT";
}

Color BlockStackScreen::pieceColor(int level) {
    return level == 0 ? theme::kSurfaceHigh : hsv(30.0f + level * 8.0f, 0.62f, 1.0f);
}

void BlockStackScreen::reset() {
    game_.reset(mode_, app_.rng());
    offcuts_.clear();
    camera_ = 0.0f;
    zoom_ = 1.0f;
    flash_ = shake_ = 0.0f;
}

void BlockStackScreen::start() {
    reset();
}

void BlockStackScreen::showReady() { reset(); }

void BlockStackScreen::readyKey(Key key) {
    if (key != Key::Left && key != Key::Right) return;
    mode_ = mode_ == StackMode::Classic ? StackMode::Orbit : StackMode::Classic;
    app_.save().set("BS_MODE", mode_ == StackMode::Orbit ? 1 : 0);
    app_.mixer().play(Sfx::Select);
    reset();
}

void BlockStackScreen::playKey(Key key, bool down) {
    if (!down || (key != Key::Ok && key != Key::Down)) return;
    const Color color = pieceColor(game_.height() + 1);
    const int level = game_.height();
    const DropOutcome out = game_.drop(app_.rng());
    lastResult_ = out.result;

    if (out.hasOffcut) {
        const float y = mode_ == StackMode::Classic ? level * BlockStackGame::kHeight
                                                    : ringRadius(level + 1);
        offcuts_.push_back({out.block, out.arc, y, 0.0f, 0.0f, out.side, color});
    }
    switch (out.result) {
        case DropResult::Perfect:
        case DropResult::Grown:
            flash_ = 1.0f;
            app_.mixer().play(Sfx::Perfect, std::min(2.0f, 1.0f + game_.streak() * 0.06f));
            break;
        case DropResult::Trimmed:
            app_.mixer().play(Sfx::Place, app_.rng().range(0.95f, 1.05f));
            break;
        case DropResult::Missed:
            shake_ = 0.25f;
            finishRun();
            break;
    }
}

void BlockStackScreen::tick(float dt) {
    if (phase_ != Phase::Over) game_.update(dt);
    flash_ = std::max(0.0f, flash_ - dt * 2.2f);
    shake_ = std::max(0.0f, shake_ - dt);

    for (Offcut& piece : offcuts_) {
        piece.age += dt;
        if (mode_ == StackMode::Classic) {
            piece.speed -= 2400.0f * dt;
            piece.y += piece.speed * dt;
        } else {
            piece.speed += 500.0f * dt;
            piece.y += piece.speed * dt;
        }
    }
    offcuts_.erase(std::remove_if(offcuts_.begin(), offcuts_.end(),
                                  [](const Offcut& o) { return o.age > 1.2f; }),
                   offcuts_.end());

    // Camera. On game over it pulls back to show the whole build beside the result.
    float viewX = phase_ == Phase::Ready ? 1380.0f : 960.0f;
    float camera, zoom;
    if (mode_ == StackMode::Classic) {
        const float towerHeight = game_.height() * BlockStackGame::kHeight;
        camera = towerHeight;
        zoom = 1.0f;
        if (phase_ == Phase::Over) {
            viewX = 640.0f;
            zoom = std::min(1.0f, 900.0f / (towerHeight + 520.0f));
            camera = towerHeight * 0.5f - 90.0f;
        }
    } else {
        camera = 0.0f;
        const float outer = ringRadius(game_.height() + 1) + 40.0f;
        zoom = std::min(1.0f, (phase_ == Phase::Ready ? 420.0f : 440.0f) / outer);
        if (phase_ == Phase::Over) viewX = 640.0f;
    }
    viewX_ = approach(viewX_, viewX, 7.0f, dt);
    camera_ = approach(camera_, camera, 7.0f, dt);
    zoom_ = approach(zoom_, zoom, 6.0f, dt);
}

void BlockStackScreen::drawTower(Renderer& r) {
    const float pivotY = phase_ == Phase::Over ? 540.0f : kFocusY;
    r.scale(zoom_, {viewX_, pivotY});
    const Vec2 origin{viewX_, kFocusY + camera_};
    const float h = BlockStackGame::kHeight;
    // Cull in unscaled coordinates.
    const float viewTop = pivotY - pivotY / zoom_ - 200.0f;
    const float viewBottom = pivotY + (Renderer::kHeight - pivotY) / zoom_ + 200.0f;

    auto drawOffcuts = [&](int side) {
        for (const Offcut& o : offcuts_) {
            if (o.side != side) continue;
            r.push();
            r.fade(1.0f - o.age / 1.2f);
            const float drift = o.side * o.age * 90.0f;
            const bool alongX = o.block.width < o.block.depth;
            drawIsoBlock(r, origin, o.block.x + (alongX ? drift : 0.0f),
                         o.block.z + (alongX ? 0.0f : drift), o.y, o.block.width, o.block.depth, h,
                         o.color);
            r.pop();
        }
    };

    drawOffcuts(-1);  // pieces behind the tower

    const auto& blocks = game_.blocks();
    for (size_t i = 0; i < blocks.size(); ++i) {
        const StackBlock& b = blocks[i];
        const float base = i == 0 ? -kPedestal : (static_cast<float>(i) - 1.0f) * h;
        const float height = i == 0 ? kPedestal : h;
        const float screenY = origin.y - (base + height);
        if (screenY - 200.0f > viewBottom || screenY + height + 200.0f < viewTop) continue;
        drawIsoBlock(r, origin, b.x, b.z, base, b.width, b.depth, height,
                     pieceColor(static_cast<int>(i)));
    }

    if (phase_ != Phase::Over) {
        const StackBlock& m = game_.movingBlock();
        drawIsoBlock(r, origin, m.x, m.z, game_.height() * h, m.width, m.depth, h,
                     pieceColor(game_.height() + 1));
    }

    drawOffcuts(1);

    if (flash_ > 0.0f) {
        const StackBlock& b = blocks.back();
        const float grow = (1.0f - flash_) * 46.0f;
        const float x0 = b.x - b.width * 0.5f - grow, x1 = b.x + b.width * 0.5f + grow;
        const float z0 = b.z - b.depth * 0.5f - grow, z1 = b.z + b.depth * 0.5f + grow;
        const float y = game_.height() * h;
        const Vec2 p[4] = {isoPoint(origin, x0, y, z0), isoPoint(origin, x1, y, z0),
                           isoPoint(origin, x1, y, z1), isoPoint(origin, x0, y, z1)};
        for (int i = 0; i < 4; ++i) {
            r.line(p[i], p[(i + 1) % 4], 7.0f * flash_ + 1.0f, theme::kText.alpha(flash_));
        }
    }
}

void BlockStackScreen::drawRings(Renderer& r) {
    const Vec2 center{viewX_, kRingCenterY};
    r.scale(zoom_, center);
    r.circle(center, 54.0f, theme::kSurfaceHigh);

    const auto& arcs = game_.arcs();
    for (size_t i = 0; i < arcs.size(); ++i) {
        const StackArc& a = arcs[i];
        const float radius = ringRadius(static_cast<int>(i));
        r.ring(center, radius, 2.0f, theme::kSurface);
        r.arc(center, radius, kRingWidth, a.center - a.sweep * 0.5f, a.sweep,
              i == 0 ? theme::kStroke : pieceColor(static_cast<int>(i)));
    }

    if (phase_ != Phase::Over) {
        const StackArc& m = game_.movingArc();
        const float radius = ringRadius(game_.height() + 1);
        r.ring(center, radius, 2.0f, theme::kStroke);
        r.arc(center, radius, kRingWidth, m.center - m.sweep * 0.5f, m.sweep,
              pieceColor(game_.height() + 1));
    }

    for (const Offcut& o : offcuts_) {
        r.arc(center, o.y, kRingWidth, o.arc.center - o.arc.sweep * 0.5f, o.arc.sweep,
              o.color.alpha(1.0f - o.age / 1.2f));
    }

    if (flash_ > 0.0f) {
        const StackArc& a = arcs.back();
        r.arc(center, ringRadius(game_.height()) + (1.0f - flash_) * 60.0f, 8.0f * flash_,
              a.center - a.sweep * 0.5f, a.sweep, theme::kText.alpha(flash_));
    }
}

void BlockStackScreen::drawWorld(Renderer& r) {
    r.push();
    if (shake_ > 0.0f) {
        r.translate(app_.rng().range(-14.0f, 14.0f) * shake_ * 4.0f,
                    app_.rng().range(-14.0f, 14.0f) * shake_ * 4.0f);
    }
    if (mode_ == StackMode::Classic) drawTower(r);
    else drawRings(r);
    r.pop();
}

void BlockStackScreen::drawHud(Renderer& r) {
    if (phase_ == Phase::Over) return;
    char text[32];
    // The rings fill the middle of the screen, so Orbit keeps its score to the side.
    const bool orbit = mode_ == StackMode::Orbit;
    const float scoreX = orbit ? 96.0f : 960.0f;
    const Align scoreAlign = orbit ? Align::Left : Align::Center;
    std::snprintf(text, sizeof(text), "%d", game_.height());
    r.text(TextStyle::Display, text, scoreX, 130.0f, theme::kText, scoreAlign);
    ui::stat(r, "BEST", std::max(best(), game_.height()), 1824.0f, 64.0f, Align::Right);

    if (game_.streak() > 0) {
        if (lastResult_ == DropResult::Grown) {
            std::snprintf(text, sizeof(text), "PERFECT \xC3\x97%d  \xC2\xB7  GROWN", game_.streak());
        } else {
            std::snprintf(text, sizeof(text), "PERFECT \xC3\x97%d", game_.streak());
        }
        r.text(TextStyle::Label, text, scoreX, 232.0f, accent_, scoreAlign);
    }
    ui::hints(r, 172.0f, 1020.0f, {{"OK", "Drop"}});
}

void BlockStackScreen::drawReady(Renderer& r) {
    const Rect card = drawTitleCard(r, "Chain perfects to grow your block.");
    drawBest(r, card, card.y + 320.0f);
    ui::selector(r, {card.x + 56.0f, card.y + 500.0f, card.w - 112.0f, 96.0f}, "Mode",
                 mode_ == StackMode::Classic ? "Classic" : "Orbit", true, accent_);
    drawTitleFooter(r, card, "<>", "Mode");
}

void BlockStackScreen::drawOver(Renderer& r) {
    // The result sits to the right so the finished build stays visible.
    const Rect card = drawModal(r, 620.0f, 520.0f, 1400.0f, 0.0f);
    char text[32];
    r.text(TextStyle::Heading, "Game Over", card.cx(), card.y + 100.0f, theme::kText, Align::Center);
    std::snprintf(text, sizeof(text), "%d", score());
    r.text(TextStyle::Display, text, card.cx(), card.y + 232.0f, accent_, Align::Center);
    if (newBest_) {
        r.text(TextStyle::Body, "NEW BEST", card.cx(), card.y + 344.0f, theme::kGold, Align::Center);
    } else {
        std::snprintf(text, sizeof(text), "Best %d", best());
        r.text(TextStyle::Body, text, card.cx(), card.y + 344.0f, theme::kTextDim, Align::Center);
    }
    if (phaseTime_ >= kRetryDelay) {
        ui::hints(r, card.cx(), card.bottom() - 60.0f, {{"OK", "Retry"}, {"BACK", "Title"}});
    }
}
