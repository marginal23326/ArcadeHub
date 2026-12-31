#include "games/block_stack/block_stack_screen.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "games/block_stack/iso_block.h"
#include "games/block_stack/stack_icons.h"
#include "games/block_stack/stack_scenery.h"

namespace {

constexpr float kTowerFocusY = 660.0f;  // screen y of the tower top
constexpr float kPedestal = 460.0f;
constexpr float kCraneGround = 940.0f;  // screen y of the ground before scrolling
constexpr float kCraneZoom = 0.85f;     // room for the jib above and floors below
constexpr float kReadyX = 1380.0f;
constexpr float kOverX = 560.0f;
constexpr size_t kMaxParticles = 160;

constexpr Color kShadow{8, 6, 20, 150};

const char* const kModeNames[kStackModes] = {"Tower", "Crane"};

// Text that stays readable over any sky.
void label(Renderer& r, TextStyle style, const char* text, float x, float y, Color color,
           Align align = Align::Left, float size = 1.0f) {
    r.text(style, text, x + 3.0f, y + 3.0f, kShadow.alpha(color.a / 255.0f), align, size);
    r.text(style, text, x, y, color, align, size);
}

void dashedLine(Renderer& r, float x0, float x1, float y, Color color) {
    for (float x = x0; x < x1; x += 34.0f) r.rect({x, y - 2.0f, std::min(18.0f, x1 - x), 4.0f}, color);
}

// A remote button beside the picture of what it does.
void keyHint(Renderer& r, float x, float y, bool up) {
    r.roundRect({x - 72.0f, y - 34.0f, 156.0f, 68.0f}, 34.0f, kShadow.alpha(1.0f));
    ui::hints(r, x - 18.0f, y, {{up ? "^" : "OK", ""}});
    const Vec2 at{x + 48.0f, y};
    if (up) {
        stack::drawHourglass(r, at, 20.0f, rgb(0x9FD8FF));
    } else {  // a floor on its way down
        stack::drawArrow(r, at + Vec2{0.0f, -26.0f}, at + Vec2{0.0f, -2.0f}, 6.0f, theme::kText);
        r.roundRect({at.x - 20.0f, at.y + 6.0f, 40.0f, 16.0f}, 4.0f, theme::kBlockStack);
    }
}

// A number with its picture in front, placed by the left edge of the picture.
template <typename Icon>
void tally(Renderer& r, float x, float y, int value, TextStyle style, Color color, float iconSize,
           Icon icon) {
    char text[16];
    std::snprintf(text, sizeof(text), "%d", value);
    icon(Vec2{x + iconSize, y}, iconSize);
    label(r, style, text, x + iconSize * 2.0f + 14.0f, y, color);
}

}  // namespace

BlockStackScreen::BlockStackScreen(App& app)
    : GameScreen(app, "Block Stack", theme::kBlockStack) {
    mode_ = app.save().get("BS_CRANE") == 1 ? StackMode::Crane : StackMode::Tower;
    particles_.reserve(kMaxParticles);
    debris_.reserve(32);
    popups_.reserve(16);
    reset();
}

// Scores are new keys; floor records keep the names version 1.x used, so they carry over.
const char* BlockStackScreen::bestKey() const {
    static const char* const keys[kStackModes] = {"BS_SCORE_TOWER", "BS_SCORE_CRANE"};
    return keys[static_cast<int>(mode_)];
}

const char* BlockStackScreen::floorKey() const {
    static const char* const keys[kStackModes] = {"BS_HIGHSCORE_LINEAR", "BS_FLOORS_CRANE"};
    return keys[static_cast<int>(mode_)];
}

const char* BlockStackScreen::zoneKey() const {
    static const char* const keys[kStackModes] = {"BS_ZONE_TOWER", "BS_ZONE_CRANE"};
    return keys[static_cast<int>(mode_)];
}

void BlockStackScreen::reset() {
    game_.reset(mode_, app_.rng());
    debris_.clear();
    particles_.clear();
    popups_.clear();
    camera_ = cameraX_ = 0.0f;
    zoom_ = 1.0f;
    flash_ = shake_ = squash_ = 0.0f;
    settleX_ = settleZ_ = 0.0f;
    bannerAge_ = 10.0f;
    skyFrom_ = skyTo_ = 0;
    skyBlend_ = 1.0f;
    floorRecord_ = app_.save().get(floorKey());
    passedRecord_ = false;
    demoWait_ = 0.0f;
}

void BlockStackScreen::start() {
    reset();
    demo_ = false;
    viewX_ = 960.0f;
    bannerAge_ = 0.0f;
}

void BlockStackScreen::showReady() {
    app_.mixer().stop(Sfx::EmberHush);
    demo_ = true;
    reset();
}

void BlockStackScreen::onPause() { app_.mixer().stop(Sfx::EmberHush); }

void BlockStackScreen::readyKey(Key key) {
    if (key != Key::Left && key != Key::Right) return;
    mode_ = mode_ == StackMode::Tower ? StackMode::Crane : StackMode::Tower;
    app_.save().set("BS_CRANE", mode_ == StackMode::Crane ? 1 : 0);
    app_.mixer().play(Sfx::Select);
    reset();
}

void BlockStackScreen::playKey(Key key, bool down) {
    if (!down) return;
    if (game_.choosing()) {
        if (key == Key::Left || key == Key::Right) {
            const int next = std::max(0, std::min(2, selected_ + (key == Key::Left ? -1 : 1)));
            if (next != selected_) app_.mixer().play(Sfx::Select);
            selected_ = next;
        } else if (key == Key::Ok && blueprintAge_ >= 0.6f) {
            // The delay keeps a hurried drop from picking blind.
            chooseSelected();
        }
        return;
    }
    if (key == Key::Up) {
        if (game_.useFocus()) {
            app_.mixer().play(Sfx::EmberHush, 1.25f);
            popup(topPoint() + Vec2{0.0f, -150.0f}, Badge::Time, 0, 1.3f);
        }
        return;
    }
    if (key != Key::Ok && key != Key::Down) return;

    const bool crane = mode_ == StackMode::Crane;
    if (crane && game_.falling()) return;
    const StackBlock moved = crane ? StackBlock{} : game_.movingBlock();
    const bool focused = game_.focusing();
    const DropOutcome out = game_.drop(app_.rng());
    if (crane) {
        app_.mixer().play(Sfx::Pop, 0.7f);
        return;
    }
    if (focused && out.grade != Grade::None) {
        app_.mixer().stop(Sfx::EmberHush);
        app_.mixer().play(Sfx::EmberHushEnd);
    }
    react(out, moved);
}

void BlockStackScreen::chooseSelected() {
    game_.choosePerk(selected_, app_.rng());
    if (!demo_) app_.mixer().play(Sfx::EmberPick);
    bannerAge_ = 0.0f;
}

// ---------------------------------------------------------------- simulation

Vec2 BlockStackScreen::topPoint() const {
    if (mode_ == StackMode::Crane) return {game_.topX(), -game_.towerTop()};
    const StackBlock& b = game_.blocks().back();
    return isoPoint({0.0f, 0.0f}, b.x, game_.height() * BlockStackGame::kHeight, b.z);
}

Vec2 BlockStackScreen::anchor() const {
    if (mode_ == StackMode::Crane) return {viewX_ - cameraX_, kCraneGround + camera_};
    return {viewX_, kTowerFocusY + camera_};
}

stack::Look BlockStackScreen::lookOf(int index, Special special, Grade grade) const {
    stack::Look look;
    look.index = index;
    const int zone = std::max(0, index - 1) / BlockStackGame::kZoneFloors;
    look.style = BlockStackGame::zoneStyle(zone);
    look.special = special;
    look.grade = grade;
    look.time = time_;
    look.detail = zoom_ > 0.45f;
    return look;
}

void BlockStackScreen::burst(Vec2 where, int count, float speed, Color color, Mote kind) {
    Rng& rng = app_.rng();
    for (int i = 0; i < count && particles_.size() < kMaxParticles; ++i) {
        const float angle = rng.range(0.0f, kTau);
        Vec2 v = fromAngle(angle) * rng.range(speed * 0.35f, speed);
        if (kind == Mote::Dust) v.y *= 0.3f;
        particles_.push_back({kind, where, v, 0.0f, rng.range(0.4f, 0.9f), rng.range(5.0f, 11.0f), color});
    }
}

void BlockStackScreen::popup(Vec2 where, Badge badge, int value, float size, Color color) {
    if (popups_.size() >= 12) popups_.erase(popups_.begin());
    popups_.push_back({where, badge, value, 0.0f, size, color});
}

void BlockStackScreen::spawnDebris(const DropOutcome& out, int level) {
    if (!out.hasOffcut || debris_.size() >= 24) return;
    Rng& rng = app_.rng();
    Debris d{};
    d.side = out.side;
    d.spin = out.side * rng.range(2.0f, 4.5f);
    d.look = lookOf(level, out.special, Grade::Good);
    d.color = stack::floorColor(d.look);
    if (mode_ == StackMode::Tower) {
        d.x = out.block.x;
        d.y = level * BlockStackGame::kHeight - BlockStackGame::kHeight * 0.5f;
        d.z = out.block.z;
        d.width = out.block.width;
        d.height = BlockStackGame::kHeight;
        d.depth = out.block.depth;
        // It slides off along the axis it was travelling.
        d.aboutX = (level % 2) == 0;
        if (d.aboutX) {
            d.vz = out.side * rng.range(90.0f, 150.0f);
        } else {
            d.vx = out.side * rng.range(90.0f, 150.0f);
            d.spin = -d.spin;
        }
        d.vy = 120.0f;
    } else {
        d.x = out.at.x;
        d.y = out.at.y;
        d.width = BlockStackGame::kFloorWidth;
        d.height = BlockStackGame::kFloorHeight;
        d.vx = out.velocity + out.side * rng.range(120.0f, 220.0f);
        d.vy = 260.0f;
    }
    debris_.push_back(d);
}

void BlockStackScreen::celebrate(const DropOutcome& out, Vec2 where, float spread) {
    const Color accent = stack::zone(skyTo_).accent;
    // Quick drops would otherwise stack their pictures on top of each other.
    popups_.erase(std::remove_if(popups_.begin(), popups_.end(), [](const Popup& p) { return p.age > 0.12f; }),
                  popups_.end());
    // Three stars, two or one: how good the drop was.
    const int stars = out.grade == Grade::Perfect ? 3 : out.grade == Grade::Great ? 2 : 1;
    popup(where + Vec2{0.0f, -120.0f}, Badge::Stars, stars, stars == 3 ? 1.15f : stars == 2 ? 0.95f : 0.75f);
    if (out.grade == Grade::Perfect) {
        flash_ = 1.0f;
        if (out.grown) popup(where + Vec2{-spread - 70.0f, -40.0f}, Badge::Grown);
        burst(where + Vec2{-spread, 0.0f}, 8, 420.0f, accent, Mote::Spark);
        burst(where + Vec2{spread, 0.0f}, 8, 420.0f, theme::kText, Mote::Spark);
    } else if (out.grade == Grade::Great) {
        burst(where, 8, 260.0f, theme::kText.alpha(0.7f), Mote::Dust);
    } else {
        burst(where, 10, 240.0f, rgb(0xD8C8C0).alpha(0.6f), Mote::Dust);
    }
    popup(where + Vec2{spread + 70.0f, -40.0f}, Badge::Points, out.points, 1.0f,
          out.special == Special::Gold ? stack::specialColor(Special::Gold) : theme::kText);
}

void BlockStackScreen::react(const DropOutcome& out, const StackBlock& moved) {
    if (out.grade == Grade::None) return;
    Mixer& mixer = app_.mixer();
    const bool sound = !demo_;
    const bool crane = mode_ == StackMode::Crane;

    // The next floor starts from a still tower: glide there rather than snap.
    if (!crane) {
        const int level = game_.height() + (out.grade == Grade::Miss ? 1 : 0);
        (level % 2 ? settleX_ : settleZ_) = out.shift;
    }

    if (out.grade == Grade::Miss) {
        const Vec2 top = topPoint();
        DropOutcome fallen = out;
        if (!crane) fallen.block = moved;
        spawnDebris(fallen, game_.height() + 1);
        shake_ = 0.3f;
        popups_.clear();  // the last drop's stars would cover what happened
        if (out.saved) {
            popup(top + Vec2{0.0f, -140.0f}, Badge::Net, 0, 1.2f);
            if (sound) mixer.play(Sfx::EmberWardBreak);
        } else if (crane) {
            popup(top + Vec2{0.0f, -140.0f}, Badge::Heart, 0, 1.2f);
            if (sound) mixer.play(Sfx::EmberBreak);
        }
        if (game_.over() && !demo_) finishRun();
        return;
    }

    squash_ = 1.0f;
    // A piece can be placed and then lose floors, so effects use where it landed.
    Vec2 where = topPoint();
    if (crane) where = {out.at.x, -out.at.y + BlockStackGame::kFloorHeight * 0.5f};
    const float spread = crane ? BlockStackGame::kFloorWidth * 0.55f : game_.blocks().back().width * 0.55f;
    if (out.hasOffcut) spawnDebris(out, game_.height());
    celebrate(out, where, spread);
    if (crane) {
        // New residents float in on their balloons.
        const int people = out.grade == Grade::Perfect ? 5 : 2;
        Rng& rng = app_.rng();
        for (int i = 0; i < people && particles_.size() < kMaxParticles; ++i) {
            const float side = i % 2 ? 1.0f : -1.0f;
            const Vec2 from = where + Vec2{side * rng.range(360.0f, 560.0f), rng.range(-220.0f, 40.0f)};
            particles_.push_back({Mote::Resident, from, (where - from) * (1.0f / 1.2f), -i * 0.09f, 1.2f,
                                  11.0f, hsv(rng.range(0.0f, 360.0f), 0.55f, 1.0f)});
        }
    }
    if (out.collapsed > 0) {
        for (int i = 0; i < out.collapsed; ++i) {
            const CraneFloor& floor = out.rubble[i];
            DropOutcome piece;
            piece.hasOffcut = true;
            piece.side = game_.lean() >= 0.0f ? 1 : -1;
            piece.special = floor.special;
            piece.at = {floor.x, (game_.height() + out.collapsed - i - 0.5f) * BlockStackGame::kFloorHeight};
            spawnDebris(piece, game_.height() + out.collapsed - i);
        }
        shake_ = 0.5f;
        popups_.clear();
        popup(topPoint() + Vec2{0.0f, -200.0f}, Badge::Topple, 0, 1.4f);
    }

    if (sound) {
        if (out.grade == Grade::Perfect) {
            // Climbs a pentatonic scale with the streak.
            static constexpr int kSteps[8] = {0, 2, 4, 7, 9, 12, 14, 16};
            const int step = kSteps[std::max(0, std::min(7, game_.streak() - 1))];
            mixer.play(Sfx::Perfect, std::pow(2.0f, step / 12.0f));
        } else {
            mixer.play(Sfx::Place, app_.rng().range(0.92f, 1.06f));
            if (out.grade == Grade::Good && !crane) mixer.play(Sfx::Swoosh, 1.4f, 0.5f);
        }
        if (out.special == Special::Gold) mixer.play(Sfx::EmberChest, 1.3f, 0.8f);
        if (out.special == Special::Magnet) mixer.play(Sfx::EmberCrystalHit, 1.2f);
        if (out.special == Special::Comet) mixer.play(Sfx::EmberFlare, 1.3f, 0.6f);
        if (out.collapsed > 0) {
            mixer.play(Sfx::EmberRumble);
            mixer.play(Sfx::EmberBreak, 0.7f);
        }
    }
    if (out.charged) {
        popup(where + Vec2{0.0f, -230.0f}, Badge::Time, 1);
        if (sound) mixer.play(Sfx::EmberGlim, 1.2f);
    }

    if (!demo_) {
        SaveData& save = app_.save();
        if (game_.height() > save.get(floorKey())) save.set(floorKey(), game_.height());
        if (game_.zone() > save.get(zoneKey())) save.set(zoneKey(), game_.zone());
        if (!passedRecord_ && floorRecord_ >= 5 && game_.height() > floorRecord_) {
            passedRecord_ = true;
            popup(where + Vec2{0.0f, -260.0f}, Badge::Trophy, 0, 1.6f);
            mixer.play(Sfx::EmberHeartPickup);
        }
    }

    if (out.newZone) {
        selected_ = 1;
        blueprintAge_ = 0.0f;
        skyFrom_ = skyTo_;
        skyTo_ = BlockStackGame::zoneStyle(game_.zone());
        skyBlend_ = 0.0f;
        if (sound) {
            mixer.play(Sfx::EmberRegion);
            mixer.play(Sfx::EmberChoice);
        }
    }
    if (game_.over() && !demo_) finishRun();
}

// The title screen plays itself, a little imperfectly.
void BlockStackScreen::runDemo(float dt) {
    if (game_.over() || game_.height() >= 13 || (mode_ == StackMode::Crane && game_.lives() < 3)) {
        demoWait_ += dt;
        if (demoWait_ > 1.2f) reset();
        return;
    }
    if (game_.choosing()) {
        demoWait_ += dt;
        if (demoWait_ > 0.5f) chooseSelected();
        return;
    }
    demoWait_ += dt;

    float error;
    if (mode_ == StackMode::Tower) {
        const StackBlock m = game_.movingBlock();
        const StackBlock& below = game_.blocks().back();
        error = (game_.movingAlongX() ? m.x - below.x : m.z - below.z) - game_.quake() - demoAim_;
    } else {
        const float target = game_.floors().empty() ? 0.0f : game_.topX() + game_.sway(game_.height() - 1);
        error = game_.landingX() - target - demoAim_;
    }
    const bool crossed = error * demoError_ <= 0.0f && std::fabs(error) < 60.0f;
    demoError_ = error;
    if (demoWait_ < 0.55f || game_.falling() || !crossed) return;

    demoWait_ = 0.0f;
    const StackBlock moved = mode_ == StackMode::Crane ? StackBlock{} : game_.movingBlock();
    react(game_.drop(app_.rng()), moved);
    Rng& rng = app_.rng();
    const float spread = mode_ == StackMode::Tower ? 18.0f : 26.0f;
    demoAim_ = rng.chance(0.65f) ? 0.0f : rng.range(-spread, spread);
}

void BlockStackScreen::updateEffects(float dt) {
    settleX_ = approach(settleX_, 0.0f, 14.0f, dt);
    settleZ_ = approach(settleZ_, 0.0f, 14.0f, dt);
    for (Debris& d : debris_) {
        d.age += dt;
        d.angle += d.spin * dt;
        d.vy -= (mode_ == StackMode::Tower ? 1900.0f : 1600.0f) * dt;
        d.x += d.vx * dt;
        d.y += d.vy * dt;
        d.z += d.vz * dt;
    }
    debris_.erase(std::remove_if(debris_.begin(), debris_.end(), [](const Debris& d) { return d.age > 1.4f; }),
                  debris_.end());

    for (Particle& p : particles_) {
        p.age += dt;
        if (p.age < 0.0f) continue;
        p.position = p.position + p.velocity * dt;
        if (p.kind == Mote::Spark) {
            p.velocity.y += 700.0f * dt;
        } else if (p.kind == Mote::Dust) {
            p.velocity = p.velocity * std::max(0.0f, 1.0f - 3.0f * dt);
        }
    }
    particles_.erase(std::remove_if(particles_.begin(), particles_.end(),
                                    [](const Particle& p) { return p.age > p.life; }),
                     particles_.end());

    for (Popup& p : popups_) {
        p.age += dt;
        p.position.y -= 60.0f * dt;
    }
    popups_.erase(std::remove_if(popups_.begin(), popups_.end(), [](const Popup& p) { return p.age > 1.1f; }),
                  popups_.end());
}

void BlockStackScreen::updateCamera(float dt) {
    const bool over = phase_ == Phase::Over;
    float viewX = phase_ == Phase::Ready ? kReadyX : over ? kOverX : 960.0f;
    float camera = 0.0f, zoom = 1.0f, cameraX = 0.0f;

    if (mode_ == StackMode::Tower) {
        const float tall = game_.height() * BlockStackGame::kHeight;
        camera = tall;
        if (over) {
            zoom = std::min(1.0f, 900.0f / (tall + 460.0f));
            camera = tall * 0.5f - 210.0f;
        }
    } else {
        const float tall = game_.towerTop();
        camera = std::max(0.0f, tall - 130.0f);
        cameraX = game_.topX();
        zoom = kCraneZoom;
        if (over) {
            zoom = std::min(1.0f, 860.0f / (tall + 420.0f));
            camera = tall * 0.5f - 400.0f;
            cameraX = game_.topX() * 0.5f;
        }
    }
    viewX_ = approach(viewX_, viewX, 7.0f, dt);
    camera_ = approach(camera_, camera, 6.0f, dt);
    cameraX_ = approach(cameraX_, cameraX, 4.0f, dt);
    zoom_ = approach(zoom_, zoom, 5.0f, dt);
}

void BlockStackScreen::tick(float dt) {
    time_ += dt;
    bannerAge_ += dt;
    skyBlend_ = std::min(1.0f, skyBlend_ + dt * 0.6f);
    flash_ = std::max(0.0f, flash_ - dt * 2.4f);
    shake_ = std::max(0.0f, shake_ - dt);
    squash_ = std::max(0.0f, squash_ - dt * 6.0f);
    if (game_.choosing()) blueprintAge_ += dt;

    if (phase_ == Phase::Ready) {
        runDemo(dt);
    }
    if (phase_ != Phase::Over) {
        const bool focused = game_.focusing();
        const DropOutcome out = game_.update(dt, app_.rng());
        if (focused && out.grade != Grade::None && !demo_) {
            app_.mixer().stop(Sfx::EmberHush);
            app_.mixer().play(Sfx::EmberHushEnd);
        }
        react(out, StackBlock{});
        if (mode_ == StackMode::Tower && !game_.over() && !game_.choosing() &&
            game_.special() == Special::Comet && game_.visibility() > 0.5f) {
            // Embers off the tail.
            const StackBlock m = game_.movingBlock();
            const Vec2 at = isoPoint({0.0f, 0.0f}, m.x, (game_.height() + 0.5f) * BlockStackGame::kHeight, m.z);
            burst(at, 1, 90.0f, rgb(0xFFB04A), Mote::Spark);
        }
    }
    updateEffects(dt);
    updateCamera(dt);
}

// ---------------------------------------------------------------- drawing

void BlockStackScreen::drawTower(Renderer& r) {
    const float h = BlockStackGame::kHeight;
    const Vec2 origin = anchor();
    const float pivotY = 540.0f;
    r.scale(zoom_, {viewX_, pivotY});
    // Cull in unscaled coordinates.
    const float viewTop = pivotY - pivotY / zoom_ - 200.0f;
    const float viewBottom = pivotY + (Renderer::kHeight - pivotY) / zoom_ + 200.0f;

    // The height to beat.
    if (phase_ == Phase::Playing && floorRecord_ >= 5 && !passedRecord_) {
        const float y = origin.y - floorRecord_ * h;
        dashedLine(r, origin.x - 440.0f, origin.x + 440.0f, y, theme::kGold.alpha(0.7f));
        stack::drawTrophy(r, {origin.x + 470.0f, y}, 22.0f, theme::kGold);
    }

    auto drawDebris = [&](int side) {
        for (const Debris& d : debris_) {
            if (d.side != side) continue;
            r.push();
            r.fade((1.4f - d.age) * 2.0f);
            stack::drawTumbling(r, origin, d.x, d.y, d.z, d.width, d.height, d.depth, d.aboutX, d.angle, d.color);
            r.pop();
        }
    };
    drawDebris(-1);  // pieces behind the tower

    const auto& blocks = game_.blocks();
    const int top = static_cast<int>(blocks.size()) - 1;
    const float quake = phase_ == Phase::Over ? 0.0f : game_.quake();
    const bool alongX = game_.movingAlongX();
    const float shiftX = settleX_ + (alongX ? quake : 0.0f);
    const float shiftZ = settleZ_ + (alongX ? 0.0f : quake);
    for (int i = 0; i <= top; ++i) {
        const StackBlock& b = blocks[i];
        const float base = i == 0 ? -kPedestal : (i - 1) * h;
        float height = i == 0 ? kPedestal : h;
        const float screenY = origin.y - (base + height);
        if (screenY - 200.0f > viewBottom || screenY + height + 200.0f < viewTop) continue;
        float width = b.width, depth = b.depth;
        if (i == top && i > 0 && squash_ > 0.0f) {  // it lands with a bounce
            const float s = std::sin(squash_ * kPi) * 0.16f;
            height *= 1.0f - s;
            width += s * 40.0f;
            depth += s * 40.0f;
        }
        const float up = saturate(1.0f - (top - i) / 14.0f);
        stack::drawIsoFloor(r, origin, b.x + shiftX * up, b.z + shiftZ * up, base, width, depth, height, lookOf(i, b.special, b.grade));
    }

    if (phase_ != Phase::Over && !game_.choosing()) {
        const StackBlock m = game_.movingBlock();
        const StackBlock& b = blocks.back();
        const float y = game_.height() * h;
        const float solid = game_.visibility();
        // Its shadow on the roof below: the surest way to read the alignment.
        const float cx = b.x + shiftX, cz = b.z + shiftZ;
        const float x0 = std::max(cx - b.width * 0.5f, m.x - m.width * 0.5f);
        const float x1 = std::min(cx + b.width * 0.5f, m.x + m.width * 0.5f);
        const float z0 = std::max(cz - b.depth * 0.5f, m.z - m.depth * 0.5f);
        const float z1 = std::min(cz + b.depth * 0.5f, m.z + m.depth * 0.5f);
        if (x1 > x0 && z1 > z0 && solid > 0.9f) {
            r.quad(isoPoint(origin, x0, y, z0), isoPoint(origin, x1, y, z0), isoPoint(origin, x1, y, z1),
                   isoPoint(origin, x0, y, z1), kShadow.alpha(0.5f));
        }
        if (game_.twist() == Twist::Gust) {
            for (int i = 0; i < 5; ++i) {
                const float run = std::fmod(time_ * 1.7f + i * 0.21f, 1.0f);
                const float along = (alongX ? m.x : m.z) - 420.0f + run * 840.0f;
                const float across = (alongX ? m.z : m.x) + (i - 2) * 90.0f;
                const float lift = y + 30.0f + (i * 37) % 90;
                const float px = alongX ? along : across, pz = alongX ? across : along;
                r.line(isoPoint(origin, px, lift, pz),
                       isoPoint(origin, px + (alongX ? 90.0f : 0.0f), lift, pz + (alongX ? 0.0f : 90.0f)), 4.0f,
                       theme::kText.alpha(0.5f * std::sin(run * kPi)));
            }
        }
        r.push();
        r.fade(solid);
        stack::drawIsoFloor(r, origin, m.x, m.z, y, m.width, m.depth, h,
                            lookOf(game_.height() + 1, m.special, Grade::None));
        if (m.special != Special::None) {
            drawSpecialBadge(r, isoPoint(origin, m.x, y + h, m.z) + Vec2{0.0f, -130.0f}, m.special);
        }
        r.pop();
    }

    drawDebris(1);

    if (flash_ > 0.0f) {
        const StackBlock& b = blocks.back();
        const float grow = (1.0f - flash_) * 60.0f;
        const float cx = b.x + shiftX, cz = b.z + shiftZ;
        const float x0 = cx - b.width * 0.5f - grow, x1 = cx + b.width * 0.5f + grow;
        const float z0 = cz - b.depth * 0.5f - grow, z1 = cz + b.depth * 0.5f + grow;
        const float y = game_.height() * h;
        const Vec2 p[4] = {isoPoint(origin, x0, y, z0), isoPoint(origin, x1, y, z0),
                           isoPoint(origin, x1, y, z1), isoPoint(origin, x0, y, z1)};
        for (int i = 0; i < 4; ++i) r.line(p[i], p[(i + 1) % 4], 8.0f * flash_ + 1.0f, theme::kText.alpha(flash_));
    }
    drawEffects(r);
}

void BlockStackScreen::drawCrane(Renderer& r) {
    r.scale(zoom_, {viewX_, 540.0f});
    const Vec2 origin = anchor();
    const float fw = BlockStackGame::kFloorWidth, fh = BlockStackGame::kFloorHeight;
    const auto screen = [&](float x, float y) { return Vec2{origin.x + x, origin.y - y}; };
    const float viewBottom = 540.0f + 540.0f / zoom_ + 120.0f;

    // The quay the tower stands on.
    if (origin.y < viewBottom) {
        const float half = BlockStackGame::kFoundation * 0.5f;
        for (float x = -half + 30.0f; x < half; x += 100.0f) {
            r.rect({origin.x + x, origin.y + 40.0f, 26.0f, 180.0f}, rgb(0x3A2C3E));
        }
        r.rect({origin.x - half, origin.y, half * 2.0f, 46.0f}, rgb(0x8B8494));
        r.rect({origin.x - half, origin.y, half * 2.0f, 10.0f}, rgb(0xC3BCCB));
        for (float x = -half + 20.0f; x < half - 30.0f; x += 74.0f) {
            r.rect({origin.x + x, origin.y + 14.0f, 40.0f, 10.0f}, rgb(0xFFD24A));
        }
    }

    if (phase_ == Phase::Playing && floorRecord_ >= 5 && !passedRecord_) {
        const float y = origin.y - floorRecord_ * fh;
        dashedLine(r, viewX_ - 600.0f, viewX_ + 600.0f, y, theme::kGold.alpha(0.6f));
        stack::drawTrophy(r, {viewX_ + 632.0f, y}, 22.0f, theme::kGold);
    }

    const auto& floors = game_.floors();
    const bool over = phase_ == Phase::Over;
    for (int i = 0; i < static_cast<int>(floors.size()); ++i) {
        const float cy = (i + 0.5f) * fh;
        if (origin.y - cy > viewBottom) continue;
        const float sway = over ? 0.0f : game_.sway(i);
        float height = fh;
        if (i == static_cast<int>(floors.size()) - 1 && squash_ > 0.0f) height *= 1.0f - std::sin(squash_ * kPi) * 0.12f;
        const CraneFloor& f = floors[i];
        stack::drawFrontFloor(r, screen(f.x + sway, cy - (fh - height) * 0.5f), fw, height, sway * 0.0007f,
                              lookOf(i + 1, f.special, f.grade));
    }

    if (!over) {
        // The jib: a lattice girder with a trolley.
        const Vec2 pivot = game_.pivot();
        const Vec2 hook = screen(pivot.x, pivot.y);
        const float y = hook.y - 24.0f;
        const Color steel = rgb(0xF2B233);
        const float left = viewX_ - 1400.0f, right = viewX_ + 1400.0f;
        r.rect({left, y - 46.0f, right - left, 9.0f}, steel);
        r.rect({left, y, right - left, 9.0f}, steel);
        const float phase = std::fmod(origin.x, 56.0f);
        for (float x = left + phase; x < right; x += 56.0f) {
            r.line({x, y - 40.0f}, {x + 28.0f, y + 2.0f}, 5.0f, shade(steel, 0.8f));
            r.line({x + 28.0f, y + 2.0f}, {x + 56.0f, y - 40.0f}, 5.0f, shade(steel, 0.8f));
        }
        r.roundRect({hook.x - 40.0f, y + 4.0f, 80.0f, 30.0f}, 8.0f, rgb(0x2B2F45));
        r.circle({hook.x - 24.0f, y + 6.0f}, 9.0f, rgb(0xC9CEDD));
        r.circle({hook.x + 24.0f, y + 6.0f}, 9.0f, rgb(0xC9CEDD));

        const Vec2 load = game_.load();
        const Vec2 at = screen(load.x, load.y);
        const bool choosing = game_.choosing();
        if (!game_.falling()) {
            const Vec2 dir = normalize(at - hook);
            const Vec2 eye = at - dir * (fh * 0.5f + 44.0f);
            const float tilt = std::atan2(-dir.x, dir.y) * 0.45f;
            const Vec2 along = fromAngle(tilt);
            const Vec2 roof = at + Vec2{along.y, -along.x} * (fh * 0.5f);
            r.line({hook.x, y + 20.0f}, eye, 5.0f, rgb(0x1C1A2C));
            r.line(eye, roof - along * (fw * 0.4f), 4.0f, rgb(0x1C1A2C));
            r.line(eye, roof + along * (fw * 0.4f), 4.0f, rgb(0x1C1A2C));
            r.circle(eye, 11.0f, rgb(0xE5484D));

            // Where it would land: early on for free, later with the blueprint.
            if (!choosing && (game_.height() < 3 || game_.perk(Blueprint::LaserLevel))) {
                const float x = game_.landingX();
                const float target = floors.empty() ? 0.0f : game_.topX() + game_.sway(game_.height() - 1);
                const Color color = std::fabs(x - target) <= game_.craneWindow() ? rgb(0x6CFF9E) : theme::kText;
                const Vec2 mark = screen(x, game_.towerTop());
                for (float py = at.y + fh * 0.5f + 14.0f; py < mark.y - 8.0f; py += 26.0f) {
                    r.rect({mark.x - 2.0f, py, 4.0f, 12.0f}, color.alpha(0.6f));
                }
                const Vec2 tip[3] = {mark, mark + Vec2{-14.0f, -22.0f}, mark + Vec2{14.0f, -22.0f}};
                r.polygon(tip, 3, color);
            }
        }
        if (!choosing) {
            const float tilt = game_.falling() ? 0.0f : std::atan2(-(at.x - hook.x), at.y - hook.y) * 0.45f;
            r.push();
            r.fade(game_.visibility());
            stack::drawFrontFloor(r, at, fw, fh, tilt, lookOf(game_.height() + 1, game_.special(), Grade::None));
            if (game_.special() != Special::None && !game_.falling()) {
                drawSpecialBadge(r, at + Vec2{fw * 0.5f + 100.0f, 0.0f}, game_.special());
            }
            r.pop();
        }
        if (game_.wind() != 0.0f) {
            const float dir = game_.wind() > 0.0f ? 1.0f : -1.0f;
            for (int i = 0; i < 7; ++i) {
                const float run = std::fmod(time_ * 0.9f + i * 0.143f, 1.0f);
                const float x = viewX_ + dir * (run * 900.0f - 450.0f) + (i % 3 - 1) * 70.0f;
                const float wy = hook.y + 90.0f + i * 56.0f;
                r.line({x, wy}, {x + dir * 70.0f, wy}, 4.0f, theme::kText.alpha(0.55f * std::sin(run * kPi)));
                ui::chevron(r, {x + dir * 74.0f, wy}, 14.0f, dir > 0 ? 0.0f : kPi,
                            theme::kText.alpha(0.55f * std::sin(run * kPi)));
            }
        }
    }

    for (const Debris& d : debris_) {
        stack::Look look = d.look;
        look.detail = false;
        r.push();
        r.fade((1.4f - d.age) * 2.0f);
        stack::drawFrontFloor(r, screen(d.x, d.y), d.width, d.height, -d.angle * 0.5f, look);
        r.pop();
    }
    drawEffects(r);
}

void BlockStackScreen::drawEffects(Renderer& r) {
    const Vec2 origin = anchor();
    for (const Particle& p : particles_) {
        if (p.age < 0.0f) continue;
        const Vec2 at = origin + p.position;
        const float left = 1.0f - p.age / p.life;
        if (p.kind == Mote::Spark) {
            r.line(at, at - p.velocity * 0.035f, p.size * left, p.color.alpha(left));
        } else if (p.kind == Mote::Dust) {
            r.ellipse(at, p.size * (2.2f - left), p.size * (1.6f - left), p.color.alpha(left));
        } else {
            const Vec2 sway{0.0f, std::sin(p.age * 9.0f) * 8.0f};
            r.line(at + sway, at + sway + Vec2{0.0f, -20.0f}, 2.0f, theme::kText);
            r.ellipse(at + sway + Vec2{0.0f, -30.0f}, p.size, p.size * 1.2f, p.color);
            r.circle(at + sway + Vec2{0.0f, 4.0f}, 6.0f, rgb(0xFFD9B8));
            r.roundRect({at.x + sway.x - 6.0f, at.y + sway.y + 9.0f, 12.0f, 14.0f}, 4.0f, shade(p.color, 0.6f));
        }
    }
    for (const Popup& p : popups_) {
        // Pictures stay on screen even when what they describe is at its edge.
        const float y = clampf(origin.y + p.position.y, 50.0f, Renderer::kHeight - 50.0f);
        drawPopup(r, p, {origin.x + p.position.x, y});
    }
}

void BlockStackScreen::drawPopup(Renderer& r, const Popup& p, Vec2 at) {
    const float size = p.size * (1.0f + 0.35f * std::max(0.0f, 1.0f - p.age * 8.0f));
    r.push();
    r.fade(saturate((1.1f - p.age) * 3.0f));
    char text[16];
    switch (p.badge) {
        case Badge::Points:
            std::snprintf(text, sizeof(text), "+%d", p.value);
            label(r, TextStyle::Label, text, at.x, at.y, p.color, Align::Center, size);
            break;
        case Badge::Stars:
            for (int i = 0; i < p.value; ++i) {
                // They arrive one after another, the middle one riding higher.
                const float in = saturate((p.age - i * 0.07f) * 9.0f);
                const float x = at.x + (i - (p.value - 1) * 0.5f) * 58.0f * size;
                const float y = at.y - (p.value == 3 && i == 1 ? 14.0f * size : 0.0f);
                const float grown = size * (0.4f + 0.6f * in + 0.5f * std::sin(in * kPi));
                if (in <= 0.0f) continue;
                stack::drawStar(r, {x + 3.0f, y + 4.0f}, 30.0f * grown, kShadow);
                stack::drawStar(r, {x, y}, 30.0f * grown, theme::kGold);
            }
            break;
        case Badge::Grown:
            r.circle(at, 40.0f * size, kShadow.alpha(1.0f));
            stack::drawSpecialIcon(r, Special::Prism, at, 32.0f * size);
            break;
        case Badge::Heart:
            stack::drawHeart(r, at + Vec2{-34.0f * size, 0.0f}, 40.0f * size, theme::kDanger);
            label(r, TextStyle::Heading, "-1", at.x + 24.0f * size, at.y, theme::kText, Align::Left, size);
            break;
        case Badge::Net:
            r.circle(at, 66.0f * size, kShadow.alpha(1.0f));
            stack::drawPerkIcon(r, Blueprint::SafetyNet, mode_, at, 48.0f * size);
            break;
        case Badge::Time:
            stack::drawHourglass(r, at, 34.0f * size, rgb(0x9FD8FF));
            if (p.value > 0) {
                label(r, TextStyle::Heading, "+1", at.x - 40.0f * size, at.y, rgb(0x9FD8FF), Align::Right, size);
            }
            break;
        case Badge::Trophy:
            r.light(at, 110.0f * size, 110.0f * size, theme::kGold.alpha(0.5f));
            stack::drawTrophy(r, at, 46.0f * size, theme::kGold);
            break;
        case Badge::Topple: {  // a warning sign
            const float w = 54.0f * size;
            const Vec2 sign[3] = {at + Vec2{0.0f, -w}, at + Vec2{w * 1.1f, w * 0.8f}, at + Vec2{-w * 1.1f, w * 0.8f}};
            r.polygon(sign, 3, theme::kDanger);
            label(r, TextStyle::Heading, "!", at.x, at.y + 14.0f * size, theme::kText, Align::Center, size);
            break;
        }
    }
    r.pop();
}

// A bubble over a special floor: what it is and what it pays.
void BlockStackScreen::drawSpecialBadge(Renderer& r, Vec2 center, Special special) {
    const Vec2 c = center + Vec2{0.0f, std::sin(time_ * 5.0f) * 5.0f};
    const Color color = stack::specialColor(special);
    const char* worth = special == Special::Gold ? (game_.perk(Blueprint::Midas) ? "\xC3\x97""10" : "\xC3\x97""5")
                        : special == Special::Comet ? "\xC3\x97""3"
                                                    : nullptr;
    r.circle(c, 62.0f, theme::kText);
    r.circle(c, 54.0f, kShadow.alpha(1.0f));
    stack::drawSpecialIcon(r, special, c, 40.0f);
    if (worth) {  // on its own plate, so it reads against any floor
        r.roundRect({c.x - 52.0f, c.y + 46.0f, 104.0f, 52.0f}, 26.0f, color);
        r.text(TextStyle::Label, worth, c.x, c.y + 72.0f, rgb(0x17142B), Align::Center);
    }
}

void BlockStackScreen::drawWorld(Renderer& r) {
    stack::drawBackdrop(r, skyFrom_, skyTo_, skyBlend_, std::max(0.0f, camera_), time_, true);

    r.push();
    if (shake_ > 0.0f) {
        r.translate(app_.rng().range(-14.0f, 14.0f) * shake_ * 3.0f,
                    app_.rng().range(-14.0f, 14.0f) * shake_ * 3.0f);
    }
    if (mode_ == StackMode::Tower) drawTower(r);
    else drawCrane(r);
    r.pop();

    if (game_.focusing()) {
        // Time runs thick: a cool rim around the screen.
        const Color edge = rgb(0x5FB4FF).alpha(0.3f), none = rgb(0x5FB4FF).alpha(0.0f);
        r.verticalGradient({0.0f, 0.0f, Renderer::kWidth, 170.0f}, edge, none);
        r.verticalGradient({0.0f, Renderer::kHeight - 170.0f, Renderer::kWidth, 170.0f}, none, edge);
    }
}

void BlockStackScreen::drawBalance(Renderer& r) {
    const float cx = 960.0f, y = 120.0f, half = 230.0f;
    const float lean = clampf(game_.lean(), -1.0f, 1.0f);
    const bool danger = std::fabs(lean) > 0.65f;
    r.roundRect({cx - half - 12.0f, y - 18.0f, half * 2.0f + 24.0f, 36.0f}, 18.0f, kShadow.alpha(1.0f));
    r.rect({cx - half, y - 5.0f, half * 2.0f, 10.0f}, rgb(0x3CBF7A));
    for (float side : {-1.0f, 1.0f}) {
        r.rect({cx + side * half * 0.65f - (side < 0 ? half * 0.35f : 0.0f), y - 5.0f, half * 0.35f, 10.0f},
               theme::kDanger);
    }
    r.rect({cx - 2.0f, y - 12.0f, 4.0f, 24.0f}, theme::kTextDim);
    const float jitter = danger ? std::sin(time_ * 30.0f) * 4.0f : 0.0f;
    r.circle({cx + lean * half + jitter, y}, 15.0f, danger ? theme::kDanger : theme::kText);
    if (danger) {
        // Which side the next floor should go: the one that pays the lean back.
        const float side = lean > 0.0f ? -1.0f : 1.0f;
        const float push = std::fmod(time_ * 1.6f, 1.0f) * 40.0f;
        const Color color = theme::kDanger.alpha(0.65f + 0.35f * std::sin(time_ * 9.0f));
        const Vec2 from{cx + side * (170.0f + push), 560.0f};
        stack::drawArrow(r, from, from + Vec2{side * 190.0f, 0.0f}, 26.0f, color);
    }
}

void BlockStackScreen::drawHud(Renderer& r) {
    if (phase_ == Phase::Over) return;
    if (game_.choosing()) {
        drawBlueprints(r);
        return;
    }
    char text[32];
    // The jib fills the middle of the screen, so there the score stands aside.
    const bool aside = mode_ == StackMode::Crane;
    const float x = aside ? 60.0f : 960.0f;
    const float top = aside ? 76.0f : 100.0f;
    const float line = aside ? 140.0f : 156.0f;  // the streak's row: the jib passes just below
    const Align align = aside ? Align::Left : Align::Center;

    std::snprintf(text, sizeof(text), "%d", game_.score());
    label(r, TextStyle::Display, text, x, top, theme::kText, align, 0.9f);

    // Floors, then the streak and what it multiplies by.
    std::snprintf(text, sizeof(text), "%d", game_.height());
    const float width = 66.0f + r.textWidth(TextStyle::Label, text);
    const float left = aside ? x : x - width * 0.5f;
    tally(r, left, top + (aside ? 82.0f : 92.0f), game_.height(), TextStyle::Label, theme::kText, 26.0f,
          [&](Vec2 c, float size) { stack::drawFloorsIcon(r, c, size, stack::zone(skyTo_).accent); });
    if (game_.streak() > 0) {
        char times[16];
        std::snprintf(text, sizeof(text), "%d", game_.streak());
        std::snprintf(times, sizeof(times), "\xC3\x97%d", game_.multiplier());
        const float run = 66.0f + r.textWidth(TextStyle::Label, text) +
                          (game_.multiplier() > 1 ? 30.0f + r.textWidth(TextStyle::Label, times) : 0.0f);
        const float fx = aside ? x : x - run * 0.5f;
        tally(r, fx, top + line, game_.streak(), TextStyle::Label, theme::kText, 26.0f,
              [&](Vec2 c, float size) { stack::drawFlame(r, c, size); });
        if (game_.multiplier() > 1) {
            label(r, TextStyle::Label, times, fx + run, top + line, theme::kGold, Align::Right);
        }
    }

    std::snprintf(text, sizeof(text), "%d", std::max(best(), game_.score()));
    label(r, TextStyle::Heading, text, 1856.0f, 72.0f, theme::kText, Align::Right);
    stack::drawTrophy(r, {1856.0f - r.textWidth(TextStyle::Heading, text) - 44.0f, 72.0f}, 28.0f, theme::kGold);

    if (mode_ == StackMode::Crane) {
        const int shown = std::max(game_.lives(), BlockStackGame::kStartLives);
        for (int i = 0; i < shown; ++i) {
            const Vec2 at{960.0f + (i - (shown - 1) * 0.5f) * 72.0f, 58.0f};
            stack::drawHeart(r, at + Vec2{3.0f, 4.0f}, 28.0f, kShadow);
            stack::drawHeart(r, at, 28.0f, i < game_.lives() ? theme::kDanger : kShadow.alpha(1.0f));
        }
        drawBalance(r);
    }

    drawZoneProgress(r);

    // Blueprints in hand.
    float px = 70.0f;
    for (int i = 0; i < static_cast<int>(Blueprint::Count); ++i) {
        const Blueprint p = static_cast<Blueprint>(i);
        const int owned = p == Blueprint::SafetyNet ? game_.nets() : game_.perk(p);
        if (owned == 0 || p == Blueprint::Payday || p == Blueprint::Rebuild) continue;
        r.circle({px, 924.0f}, 34.0f, kShadow.alpha(1.0f));
        stack::drawPerkIcon(r, p, mode_, {px, 924.0f}, 23.0f);
        if (owned > 1) {
            std::snprintf(text, sizeof(text), "%d", owned);
            label(r, TextStyle::Caption, text, px + 22.0f, 948.0f, theme::kText);
        }
        px += 80.0f;
    }

    // Slow-time charges, and the pips towards the next one.
    const Color ice = rgb(0x9FD8FF);
    for (int i = 0; i < game_.maxCharges(); ++i) {
        const Vec2 at{1812.0f - i * 68.0f, 922.0f};
        const bool full = i < game_.charges();
        r.circle(at, 30.0f, kShadow.alpha(1.0f));
        stack::drawHourglass(r, at, 18.0f, full ? ice : theme::kTextFaint);
        if (full) r.ring(at, 30.0f, 3.0f, ice);
    }
    for (int i = 0; i < BlockStackGame::kPips; ++i) {
        r.circle({1824.0f - (BlockStackGame::kPips - 1 - i) * 24.0f, 970.0f}, 8.0f,
                 i < game_.pips() ? ice : kShadow.alpha(1.0f));
    }

    keyHint(r, 128.0f, 1024.0f, false);
    if (game_.charges() > 0) keyHint(r, 1776.0f, 1024.0f, true);

    drawBanner(r);
}

// How far to the next zone: this zone below, the next one above.
void BlockStackScreen::drawZoneProgress(Renderer& r) {
    // Lower on the crane, whose jib hangs down here on the first floors.
    const bool crane = mode_ == StackMode::Crane;
    const float bx = 76.0f, y0 = crane ? 500.0f : 420.0f, y1 = crane ? 790.0f : 760.0f;
    const int into = game_.height() - game_.zone() * BlockStackGame::kZoneFloors;
    const float part = saturate(into / static_cast<float>(BlockStackGame::kZoneFloors));
    const int here = BlockStackGame::zoneStyle(game_.zone());
    r.roundRect({bx - 9.0f, y0, 18.0f, y1 - y0}, 9.0f, kShadow);
    if (part > 0.0f) {
        r.roundRect({bx - 9.0f, y1 - (y1 - y0) * part, 18.0f, (y1 - y0) * part}, 9.0f, stack::zone(here).accent);
    }
    for (int i = 1; i < BlockStackGame::kZoneFloors; ++i) {
        r.rect({bx - 9.0f, y1 - (y1 - y0) * i / BlockStackGame::kZoneFloors, 18.0f, 2.0f}, kShadow);
    }
    stack::drawZoneBadge(r, BlockStackGame::zoneStyle(game_.zone() + 1), {bx, y0 - 40.0f}, 30.0f);
    stack::drawZoneBadge(r, here, {bx, y1 + 46.0f}, 36.0f);
    if (game_.twist() != Twist::None) stack::drawTwistBadge(r, game_.twist(), {bx + 80.0f, y1 + 46.0f}, 32.0f);
}

void BlockStackScreen::drawBanner(Renderer& r) {
    if (bannerAge_ > 2.6f) return;
    const stack::Zone& zone = stack::zone(skyTo_);
    const float in = easeOutCubic(bannerAge_ * 3.0f);
    const float alpha = in * saturate((2.6f - bannerAge_) * 2.5f);
    // Off to the side, clear of the floor in play and of the jib.
    const float x = 1610.0f;
    const float y = (mode_ == StackMode::Crane ? 530.0f : 310.0f) + (1.0f - in) * 40.0f;
    // The place, and what it does to the floors.
    const Twist twist = game_.twist();
    const bool chaos = skyTo_ == BlockStackGame::kZoneStyles - 1;
    const bool extra = chaos || twist != Twist::None;
    r.push();
    r.fade(alpha);
    r.roundRect({x - 170.0f, y - 98.0f, 340.0f, 208.0f}, 34.0f, kShadow.alpha(1.0f));
    stack::drawZoneBadge(r, skyTo_, {extra ? x - 68.0f : x, y - 22.0f}, 58.0f);
    if (chaos) {  // anything can happen
        r.circle({x + 72.0f, y - 22.0f}, 50.0f, theme::kText);
        r.circle({x + 72.0f, y - 22.0f}, 44.0f, rgb(0x17142B));
        r.text(TextStyle::Heading, "?", x + 72.0f, y - 22.0f, theme::kGold, Align::Center);
    } else if (extra) {
        stack::drawTwistBadge(r, twist, {x + 72.0f, y - 22.0f}, 50.0f);
    }
    r.text(TextStyle::Heading, zone.name, x, y + 72.0f, zone.accent, Align::Center);
    r.pop();
}

void BlockStackScreen::drawBlueprints(Renderer& r) {
    const float in = easeOutCubic(blueprintAge_ * 4.0f);
    const stack::Zone& zone = stack::zone(skyTo_);
    r.rect({-400.0f, -400.0f, Renderer::kWidth + 800.0f, Renderer::kHeight + 800.0f}, kShadow.alpha(in));
    r.push();
    r.translate(0.0f, (1.0f - in) * 60.0f);
    stack::drawZoneBadge(r, skyTo_, {960.0f, 150.0f}, 66.0f);
    label(r, TextStyle::Title, "PICK ONE", 960.0f, 280.0f, theme::kText, Align::Center);

    for (int i = 0; i < 3; ++i) {
        const Blueprint perk = game_.offers()[i];
        const bool focus = i == selected_;
        const Rect card{960.0f - 200.0f + (i - 1) * 440.0f, focus ? 348.0f : 376.0f, 400.0f, 460.0f};
        r.roundRect(card, theme::kRadius, focus ? theme::kSurfaceHigh : theme::kSurface);
        r.roundRectOutline(card, theme::kRadius, focus ? 8.0f : 2.0f, focus ? zone.accent : theme::kStroke);
        const Vec2 icon{card.cx(), card.y + 160.0f};
        r.circle(icon, 124.0f, theme::kBackground);
        stack::drawPerkIcon(r, perk, mode_, icon, focus ? 90.0f : 80.0f);

        // How much: a number or a few pictures.
        const float y = card.y + 326.0f;
        char text[16] = "";
        switch (perk) {
            case Blueprint::Rebuild:
                if (mode_ == StackMode::Crane) std::snprintf(text, sizeof(text), "+1");
                break;
            case Blueprint::SteadyHands:
                for (int k = -1; k <= 1; ++k) {
                    stack::drawStar(r, {card.cx() + k * 52.0f, y}, 22.0f, theme::kGold);
                }
                break;
            case Blueprint::Midas: std::snprintf(text, sizeof(text), "\xC3\x97""2"); break;
            case Blueprint::SafetyNet:
            case Blueprint::Reservoir: std::snprintf(text, sizeof(text), "+1"); break;
            case Blueprint::GreenThumb:
                stack::drawStar(r, {card.cx() - 74.0f, y}, 22.0f, theme::kGold);
                stack::drawStar(r, {card.cx() - 26.0f, y}, 22.0f, theme::kGold);
                stack::drawSpecialIcon(r, Special::Prism, {card.cx() + 58.0f, y}, 34.0f);
                break;
            case Blueprint::Showman:
                std::snprintf(text, sizeof(text), "\xC3\x97%d", 7 + 2 * game_.perk(Blueprint::Showman));
                break;
            case Blueprint::Payday: std::snprintf(text, sizeof(text), "+%d", 250 * game_.zone()); break;
            default: break;
        }
        if (text[0]) r.text(TextStyle::Heading, text, card.cx(), y, theme::kGold, Align::Center);
        r.text(TextStyle::Heading, stack::perkWord(perk, mode_), card.cx(), card.y + 406.0f,
               focus ? theme::kText : theme::kTextDim, Align::Center);
    }
    if (blueprintAge_ >= 0.6f) ui::hints(r, 960.0f, 880.0f, {{"<>", ""}, {"OK", ""}});
    r.pop();
}

void BlockStackScreen::drawReady(Renderer& r) {
    const Rect card = drawTitleCard(r, "Build high!");
    const float left = card.x + 56.0f, inner = card.w - 112.0f;

    // The two ways to build, as pictures.
    for (int i = 0; i < kStackModes; ++i) {
        const bool on = i == static_cast<int>(mode_);
        const Rect tile{left + i * (inner * 0.5f + 12.0f), card.y + 272.0f, inner * 0.5f - 12.0f, 204.0f};
        r.roundRect(tile, 24.0f, on ? theme::kSurfaceHigh : theme::kBackground);
        if (on) r.roundRectOutline(tile.inset(2.0f), 22.0f, 5.0f, accent_);
        r.push();
        r.fade(on ? 1.0f : 0.45f);
        const Vec2 picture{tile.cx(), tile.y + 82.0f};
        if (i == 0) stack::drawTower(r, picture + Vec2{-12.0f, 0.0f}, 60.0f);
        else stack::drawCraneIcon(r, picture, 56.0f);
        r.text(TextStyle::Label, kModeNames[i], tile.cx(), tile.bottom() - 30.0f, theme::kText, Align::Center);
        r.pop();
    }

    // Records: the best score and the tallest build.
    const float y = card.y + 532.0f;
    tally(r, left, y, best(), TextStyle::Title, accent_, 36.0f,
          [&](Vec2 c, float size) { stack::drawTrophy(r, c, size, theme::kGold); });
    tally(r, left + 360.0f, y, app_.save().get(floorKey()), TextStyle::Title, theme::kText, 36.0f,
          [&](Vec2 c, float size) { stack::drawFloorsIcon(r, c, size, theme::kTextDim); });

    // The places on the way up; the ones not yet seen stay a secret.
    const int reached = app_.save().get(zoneKey());
    for (int i = 0; i < BlockStackGame::kZoneStyles; ++i) {
        const Vec2 at{left + 38.0f + i * (inner - 76.0f) / (BlockStackGame::kZoneStyles - 1), card.y + 632.0f};
        if (i <= reached) {
            stack::drawZoneBadge(r, i, at, 38.0f);
        } else {
            r.circle(at, 38.0f, theme::kBackground);
            r.text(TextStyle::Label, "?", at.x, at.y, theme::kTextFaint, Align::Center);
        }
    }

    keyHint(r, card.cx() - 110.0f, card.y + 712.0f, false);
    keyHint(r, card.cx() + 90.0f, card.y + 712.0f, true);
    drawTitleFooter(r, card, "<>", "Mode");
}

void BlockStackScreen::drawOver(Renderer& r) {
    // The result sits to the right so the finished build stays visible.
    const Rect card = drawModal(r, 660.0f, 760.0f, 1420.0f, 0.0f);
    char text[32];
    r.text(TextStyle::Heading, "Game Over", card.cx(), card.y + 96.0f, theme::kText, Align::Center);
    std::snprintf(text, sizeof(text), "%d", score());
    r.text(TextStyle::Display, text, card.cx(), card.y + 210.0f, accent_, Align::Center);
    if (newBest_) {
        stack::drawTrophy(r, {card.cx() - 80.0f, card.y + 312.0f}, 34.0f, theme::kGold);
        r.text(TextStyle::Heading, "NEW!", card.cx() - 24.0f, card.y + 312.0f, theme::kGold);
    } else {
        std::snprintf(text, sizeof(text), "%d", best());
        const float width = r.textWidth(TextStyle::Label, text) + 66.0f;
        stack::drawTrophy(r, {card.cx() - width * 0.5f + 24.0f, card.y + 312.0f}, 26.0f, theme::kGold);
        r.text(TextStyle::Label, text, card.cx() + width * 0.5f, card.y + 312.0f, theme::kTextDim, Align::Right);
    }

    // Floors built, perfect drops and the longest streak.
    const int values[3] = {game_.height(), game_.perfects(), game_.bestStreak()};
    for (int i = 0; i < 3; ++i) {
        const float x = card.cx() + (i - 1) * 190.0f;
        r.roundRect({x - 82.0f, card.y + 362.0f, 164.0f, 160.0f}, 24.0f, theme::kBackground);
        const Vec2 at{x, card.y + 414.0f};
        if (i == 0) stack::drawFloorsIcon(r, at, 34.0f, theme::kText);
        else if (i == 1) stack::drawStar(r, at, 38.0f, theme::kGold);
        else stack::drawFlame(r, at, 36.0f);
        std::snprintf(text, sizeof(text), "%d", values[i]);
        r.text(TextStyle::Heading, text, x, card.y + 484.0f, theme::kText, Align::Center);
    }

    // Something to come back for: the best score when it was close, else the next place.
    const int toBest = best() - score();
    const bool close = !newBest_ && toBest > 0 && toBest <= best() / 5;
    const float y = card.y + 594.0f;
    const Rect bar{card.x + 150.0f, y - 14.0f, card.w - 300.0f, 28.0f};
    const int here = BlockStackGame::zoneStyle(game_.zone());
    const int next = BlockStackGame::zoneStyle(game_.zone() + 1);
    const int into = game_.height() - game_.zone() * BlockStackGame::kZoneFloors;
    const float part = close ? score() / static_cast<float>(best())
                             : saturate(into / static_cast<float>(BlockStackGame::kZoneFloors));
    r.roundRect(bar, 14.0f, theme::kBackground);
    r.roundRect({bar.x, bar.y, std::max(28.0f, bar.w * part), bar.h}, 14.0f,
                close ? theme::kGold : stack::zone(here).accent);
    stack::drawZoneBadge(r, here, {card.x + 92.0f, y}, 40.0f);
    if (close) {
        stack::drawTrophy(r, {card.right() - 92.0f, y}, 36.0f, theme::kGold);
        std::snprintf(text, sizeof(text), "+%d", toBest);
    } else {
        stack::drawZoneBadge(r, next, {card.right() - 92.0f, y}, 40.0f);
        std::snprintf(text, sizeof(text), "+%d", BlockStackGame::kZoneFloors - into);
    }
    const float width = r.textWidth(TextStyle::Label, text) + (close ? 0.0f : 52.0f);
    r.text(TextStyle::Label, text, card.cx() - width * 0.5f, y + 50.0f, theme::kText);
    if (!close) stack::drawFloorsIcon(r, {card.cx() + width * 0.5f - 18.0f, y + 50.0f}, 20.0f, theme::kTextDim);

    if (phaseTime_ >= kRetryDelay) {
        ui::hints(r, card.cx(), card.bottom() - 56.0f, {{"OK", "Retry"}, {"BACK", "Title"}});
    }
}
