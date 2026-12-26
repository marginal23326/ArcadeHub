#include "games/snake/snake_screen.h"

#include <cmath>
#include <cstdio>

#include "games/snake/snake_maps.h"

namespace {

constexpr float kCell = 90.0f;
constexpr Vec2 kBoardOrigin{465.0f, 45.0f};  // 990 x 990, centred
constexpr float kPreviewCell = 82.0f;
constexpr Vec2 kPreviewOrigin{922.0f, 89.0f};

constexpr Color kSideColor[2] = {rgb(0x60A5FA), rgb(0xFB7185)};
constexpr Color kFood = theme::kSnake;

struct Speed {
    const char* name;
    float delay;
};
constexpr Speed kSpeeds[3] = {{"Relaxed", 0.45f}, {"Quick", 0.32f}, {"Fast", 0.22f}};

constexpr float kReplayStep = 0.45f;
constexpr float kCountStep = 0.7f;  // per number of the 3-2-1 before the first turn
constexpr float kFirstTurn = 3.0f * kCountStep;
constexpr float kThinkMargin = 0.02f;  // about a frame, to pick up the bot's answer in time

// The rules count y upwards; the screen counts downwards.
Vec2 cellCenter(Vec2 origin, float cell, Cell c) {
    return {origin.x + (c.x + 0.5f) * cell, origin.y + (kBoardSize - 0.5f - c.y) * cell};
}

}  // namespace

SnakeScreen::SnakeScreen(App& app) : GameScreen(app, "Neon Snake", theme::kSnake) {
    SaveData& save = app.save();
    botsOnly_ = save.get("SNAKE_MODE") != 0;
    level_ = std::max(1, std::min(7, save.get("SNAKE_LEVEL", 3)));
    map_ = std::max(0, std::min(snake::kMapCount - 1, save.get("SNAKE_MAP")));
    speed_ = std::max(0, std::min(2, save.get("SNAKE_SPEED")));
    showReady();
}

void SnakeScreen::showReady() {
    ai_.cancel();
    recordKey(bestKey_, "BEST");
    snake::reset(board_, map_, app_.rng());
    particles_.clear();
    historyCount_ = historyNext_ = 0;
    bot_[0] = bot_[1] = {};
    outcome_ = Outcome::Running;
    elapsed_ = shake_ = 0.0f;
}

void SnakeScreen::start() {
    showReady();
    queuedCount_ = 0;
    delay_ = kSpeeds[speed_].delay;
    turnTime_ = kFirstTurn;
    remember();
    think();
}

// Level n is search depth n (n full turns), cut short if the turn would run out.
void SnakeScreen::think() {
    snake::ai::Limits limits;
    limits.maxDepth = level_;
    const float budget = (turnTime_ - elapsed_ - kThinkMargin) / (botsOnly_ ? 2.0f : 1.0f);
    limits.moveTimeMs = std::max(5, static_cast<int>(budget * 1000.0f));
    ai_.request(board_, botsOnly_, true, limits);
}

int SnakeScreen::score() const {
    return botsOnly_ ? 0 : board_.snakes[0].length - Snake::kStartLength;
}

const char* SnakeScreen::name(int side) const {
    if (botsOnly_) return side == 0 ? "Blue Bot" : "Red Bot";
    return side == 0 ? "You" : "Bot";
}

// Records belong to one setup: map, speed and level. Only games against the bot count.
void SnakeScreen::recordKey(char (&key)[64], const char* kind) const {
    std::snprintf(key, sizeof(key), "SNAKE_M%d_S%d_L%d_%s", map_, speed_, level_, kind);
}

int SnakeScreen::record(const char* kind) const {
    char key[64];
    recordKey(key, kind);
    return app_.save().get(key);
}

void SnakeScreen::readyKey(Key key) {
    if (key == Key::Up || key == Key::Down) {
        row_ = (row_ + (key == Key::Up ? kRows - 1 : 1)) % kRows;
    } else if (key == Key::Left || key == Key::Right) {
        const int step = key == Key::Left ? -1 : 1;
        switch (row_) {
            case 0: botsOnly_ = !botsOnly_; break;
            case 1: level_ = 1 + (level_ - 1 + step + 7) % 7; break;
            case 2: map_ = (map_ + step + snake::kMapCount) % snake::kMapCount; break;
            default: speed_ = (speed_ + step + 3) % 3; break;
        }
        SaveData& save = app_.save();
        save.set("SNAKE_MODE", botsOnly_ ? 1 : 0);
        save.set("SNAKE_LEVEL", level_);
        save.set("SNAKE_MAP", map_);
        save.set("SNAKE_SPEED", speed_);
        showReady();
    } else {
        return;
    }
    app_.mixer().play(Sfx::Select);
}

void SnakeScreen::playKey(Key key, bool down) {
    if (!down) return;
    if (botsOnly_) {
        if (key == Key::Right) delay_ = std::max(0.02f, delay_ - 0.05f);
        if (key == Key::Left) delay_ = std::min(0.47f, delay_ + 0.05f);
        return;
    }
    Dir dir;
    switch (key) {
        case Key::Up: dir = Dir::Up; break;
        case Key::Down: dir = Dir::Down; break;
        case Key::Left: dir = Dir::Left; break;
        case Key::Right: dir = Dir::Right; break;
        default: return;
    }
    if (board_.turn == 0) {
        // Still counting down: the last press picks the first move, shown by the eyes.
        board_.snakes[0].dir = dir;
        return;
    }
    // Up to two turns can be buffered, so quick corner inputs are not lost.
    const Snake& you = board_.snakes[0];
    const Dir last = queuedCount_ > 0 ? queued_[queuedCount_ - 1] : you.dir;
    if (queuedCount_ >= 2 || dir == last || isReverse(dir, last)) return;
    queued_[queuedCount_++] = dir;
}

void SnakeScreen::remember() {
    history_[historyNext_] = board_;
    historyNext_ = (historyNext_ + 1) % kHistory;
    historyCount_ = std::min(historyCount_ + 1, kHistory);
}

void SnakeScreen::takeTurn() {
    Dir first = board_.snakes[0].dir;
    if (botsOnly_) {
        first = bot_[0].move;
    } else if (queuedCount_ > 0) {
        first = queued_[0];
        queued_[0] = queued_[1];
        --queuedCount_;
    }

    outcome_ = snake::step(board_, first, bot_[1].move, app_.rng());
    remember();

    for (int i = 0; i < 2; ++i) {
        const Snake& s = board_.snakes[i];
        if (s.grew) {
            particles_.burst(app_.rng(), cellCenter(kBoardOrigin, kCell, s.head()), kSideColor[i], 14,
                             480.0f);
            if (i == 0) app_.mixer().play(Sfx::Perfect);
            else app_.mixer().play(Sfx::Place);
        }
        if (!s.alive) {
            const Cell at = s.head().inside() ? s.head() : s.body[1];
            particles_.burst(app_.rng(), cellCenter(kBoardOrigin, kCell, at), theme::kText, 26, 700.0f);
            shake_ = 0.35f;
        }
    }

    if (outcome_ == Outcome::Running) return;
    if (!botsOnly_) {
        char key[64];
        recordKey(key, outcome_ == Outcome::FirstWins    ? "WINS"
                       : outcome_ == Outcome::SecondWins ? "LOSSES"
                                                         : "DRAWS");
        app_.save().set(key, app_.save().get(key) + 1);
    }
    replayTime_ = 0.0f;
    finishRun();
}

void SnakeScreen::tick(float dt) {
    time_ += dt;
    particles_.update(dt);
    shake_ = std::max(0.0f, shake_ - dt);
    if (phase_ == Phase::Over) {
        replayTime_ += dt;
        return;
    }
    if (phase_ != Phase::Playing) return;
    elapsed_ += dt;
    if (elapsed_ < turnTime_ || !ai_.poll(bot_)) return;
    elapsed_ = std::min(elapsed_ - turnTime_, delay_ * 0.25f);
    turnTime_ = delay_;
    takeTurn();
    if (phase_ == Phase::Playing) think();
}

// The body is a path through cell centres. Between turns the head slides into
// its new cell and the tail slides out of its old one.
void SnakeScreen::drawSnake(Renderer& r, const Snake& s, int side, Vec2 origin, float cell,
                            float progress) {
    // A crashed head only reaches the edge of what it hit.
    const float headProgress = s.alive ? progress : std::min(progress, 0.2f);
    Vec2 path[kCells + 2];
    int count = 0;
    path[count++] = lerp(cellCenter(origin, cell, s.body[1]), cellCenter(origin, cell, s.body[0]),
                         headProgress);
    for (int i = 1; i < s.length; ++i) path[count++] = cellCenter(origin, cell, s.body[i]);
    if (!s.grew) {
        // The last cell stays as a joint so the corner stays square; the tip
        // slides into it from the cell the tail is leaving.
        path[count] = lerp(cellCenter(origin, cell, s.previousTail), path[count - 1], progress);
        ++count;
    }

    const Color color = s.alive ? kSideColor[side] : mix(kSideColor[side], theme::kStroke, 0.55f);
    for (int i = count - 1; i > 0; --i) {
        const float t = static_cast<float>(i) / count;
        r.line(path[i], path[i - 1], cell * (0.70f - 0.16f * t), shade(color, 1.0f - 0.42f * t));
    }

    const Vec2 head = path[0];
    const Cell facing = Cell{}.step(s.dir);
    const Vec2 forward{static_cast<float>(facing.x), static_cast<float>(-facing.y)};
    const Vec2 across{-forward.y, forward.x};
    r.circle(head, cell * 0.40f, color);
    for (float sign : {-1.0f, 1.0f}) {
        const Vec2 eye = head + forward * (cell * 0.10f) + across * (cell * 0.16f * sign);
        r.circle(eye, cell * 0.10f, theme::kText);
        r.circle(eye + forward * (cell * 0.035f), cell * 0.055f, theme::kBackground);
    }
}

void SnakeScreen::drawBoard(Renderer& r, const Board& board, Vec2 origin, float cell,
                            float progress) {
    const float size = cell * kBoardSize;
    r.roundRect({origin.x - 10, origin.y - 10, size + 20, size + 20}, 26.0f, theme::kSurface);
    for (int y = 0; y < kBoardSize; ++y) {
        for (int x = 0; x < kBoardSize; ++x) {
            const Rect square{origin.x + x * cell, origin.y + (kBoardSize - 1 - y) * cell, cell, cell};
            if ((x + y) % 2 == 0) r.rect(square, theme::kText.alpha(0.025f));
            const int index = y * kBoardSize + x;
            if (board.walls[index]) {
                r.roundRect(square.inset(cell * 0.06f), cell * 0.16f, theme::kStroke);
                r.roundRect({square.x + cell * 0.18f, square.y + cell * 0.18f, cell * 0.64f,
                             cell * 0.12f},
                            cell * 0.06f, theme::kText.alpha(0.12f));
            }
            if (board.food[index]) {
                const Vec2 c{square.cx(), square.cy()};
                const float pulse = 1.0f + std::sin(time_ * 4.0f + index) * 0.07f;
                r.circle(c, cell * 0.36f * pulse, kFood.alpha(0.16f));
                r.circle(c, cell * 0.23f * pulse, kFood);
                r.circle(c + Vec2{-cell * 0.07f, -cell * 0.07f}, cell * 0.06f, theme::kText.alpha(0.7f));
            }
        }
    }
    drawSnake(r, board.snakes[1], 1, origin, cell, progress);
    drawSnake(r, board.snakes[0], 0, origin, cell, progress);
}

void SnakeScreen::drawWorld(Renderer& r) {
    if (phase_ == Phase::Ready) {
        drawBoard(r, board_, kPreviewOrigin, kPreviewCell, 1.0f);
        return;
    }
    r.push();
    if (shake_ > 0.0f) {
        r.translate(app_.rng().range(-26.0f, 26.0f) * shake_, app_.rng().range(-26.0f, 26.0f) * shake_);
    }
    if (phase_ == Phase::Over && historyCount_ > 1 && phaseTime_ > 1.2f) {
        // Loop the last few turns, holding briefly on the crash.
        const int turns = historyCount_ - 1;
        const float loop = turns * kReplayStep + 1.0f;
        const float t = std::fmod(replayTime_ - 1.2f, loop);
        const int turn = std::min(turns - 1, static_cast<int>(t / kReplayStep));
        const float progress = saturate((t - turn * kReplayStep) / kReplayStep);
        const int oldest = (historyNext_ - historyCount_ + kHistory) % kHistory;
        drawBoard(r, history_[(oldest + 1 + turn) % kHistory], kBoardOrigin, kCell, progress);
    } else {
        const float progress = phase_ == Phase::Over ? 1.0f
                               : board_.turn == 0    ? 1.0f
                                                     : saturate(elapsed_ / turnTime_);
        drawBoard(r, board_, kBoardOrigin, kCell, progress);
    }
    particles_.draw(r);
    r.pop();
}

void SnakeScreen::drawPlayerPanel(Renderer& r, int side, float x) {
    const Snake& s = board_.snakes[side];
    const Color color = kSideColor[side];
    r.circle({x + 16.0f, 96.0f}, 16.0f, color);
    r.text(TextStyle::Heading, name(side), x + 48.0f, 96.0f, theme::kText);

    ui::stat(r, "LENGTH", s.length, x, 180.0f, Align::Left, color, TextStyle::Title);

    r.text(TextStyle::Caption, "HEALTH", x, 320.0f, theme::kTextFaint);
    char text[16];
    std::snprintf(text, sizeof(text), "%d", std::max(0, s.health));
    r.text(TextStyle::Caption, text, x + 360.0f, 320.0f, theme::kTextDim, Align::Right);
    r.roundRect({x, 346.0f, 360.0f, 18.0f}, 9.0f, theme::kSurfaceHigh);
    const float fill = saturate(s.health / static_cast<float>(Snake::kMaxHealth));
    if (fill > 0.0f) {
        r.roundRect({x, 346.0f, std::max(18.0f, 360.0f * fill), 18.0f}, 9.0f,
                    fill < 0.25f ? theme::kDanger : color);
    }
}

// How far the bot got on its last move; part of the menu's "Stats" switch.
void SnakeScreen::drawBotStats(Renderer& r, int side, float x, float y) {
    const BotMove& bot = bot_[side];
    if (!app_.fpsEnabled() || bot.depth == 0) return;
    const Color color = bot.timedOut ? theme::kDanger : theme::kText;
    char text[32];
    std::snprintf(text, sizeof(text), "%d of %d", bot.depth, level_);
    ui::stat(r, "BOT DEPTH", text, x, y, Align::Left, color, TextStyle::Label);
    std::snprintf(text, sizeof(text), bot.timedOut ? "%d ms \xC2\xB7 timed out" : "%d ms", bot.millis);
    ui::stat(r, "BOT TIME", text, x, y + 120.0f, Align::Left, color, TextStyle::Label);
}

void SnakeScreen::drawCountdown(Renderer& r) {
    const float steps = elapsed_ / kCountStep;
    const int number = std::max(1, 3 - static_cast<int>(steps));
    const float pop = 1.0f - saturate((steps - std::floor(steps)) * 4.0f);
    const float half = kCell * kBoardSize * 0.5f;
    const Vec2 center{kBoardOrigin.x + half, kBoardOrigin.y + half};
    char text[16];
    std::snprintf(text, sizeof(text), "%d", number);
    r.push();
    r.scale(1.0f + 0.2f * pop, center);
    r.circle(center, 110.0f, theme::kBackground.alpha(0.85f));
    r.text(TextStyle::Display, text, center.x, center.y, theme::kText, Align::Center);
    r.pop();
}

void SnakeScreen::drawHud(Renderer& r) {
    constexpr float left = 48.0f;
    constexpr float right = 1512.0f;
    drawPlayerPanel(r, 0, left);
    drawPlayerPanel(r, 1, right);
    if (phase_ != Phase::Over) drawBotStats(r, 1, right, 450.0f);  // the result card goes there
    if (botsOnly_) drawBotStats(r, 0, left, 690.0f);

    char text[48];
    std::snprintf(text, sizeof(text), "%s \xC2\xB7 Level %d", snake::mapName(map_), level_);
    ui::stat(r, "ARENA", text, left, 450.0f, Align::Left, theme::kText, TextStyle::Label);

    if (botsOnly_) {
        std::snprintf(text, sizeof(text), "%d ms per turn", static_cast<int>(delay_ * 1000.0f + 0.5f));
        ui::stat(r, "SPEED", text, left, 570.0f, Align::Left, theme::kText, TextStyle::Label);
    } else {
        std::snprintf(text, sizeof(text), "%d \xC2\xB7 %d \xC2\xB7 %d", record("WINS"), record("LOSSES"),
                      record("DRAWS"));
        ui::stat(r, "SPEED", kSpeeds[speed_].name, left, 570.0f, Align::Left, theme::kText,
                 TextStyle::Label);
        ui::stat(r, "WON \xC2\xB7 LOST \xC2\xB7 DRAWN", text, left, 690.0f, Align::Left, theme::kText, TextStyle::Label);
        ui::stat(r, "BEST", std::max(best(), score()), left, 810.0f, Align::Left, theme::kGold,
                 TextStyle::Label);
    }

    if (board_.turn == 0 && phase_ != Phase::Over) drawCountdown(r);

    if (phase_ == Phase::Playing) {
        if (botsOnly_) {
            ui::hints(r, left + 180.0f, 1000.0f, {{"<>", "Speed"}});
        }
        ui::hints(r, right + 180.0f, 1000.0f, {{"BACK", "Pause"}});
    }
}

void SnakeScreen::drawOver(Renderer& r) {
    // Results go in the side panel so the replay stays visible.
    const Rect card{1490.0f, 470.0f, 400.0f, 564.0f};
    ui::panel(r, card);

    const char* title = "Draw";
    Color color = theme::kText;
    if (outcome_ == Outcome::FirstWins) {
        title = botsOnly_ ? "Blue wins" : "You win!";
        color = kSideColor[0];
    } else if (outcome_ == Outcome::SecondWins) {
        title = botsOnly_ ? "Red wins" : "Bot wins";
        color = kSideColor[1];
    }
    r.text(TextStyle::Heading, title, card.cx(), card.y + 74.0f, color, Align::Center);

    char text[32];
    if (botsOnly_) {
        std::snprintf(text, sizeof(text), "%d", board_.turn);
        r.text(TextStyle::Caption, "TURNS", card.cx(), card.y + 160.0f, theme::kTextFaint, Align::Center);
    } else {
        std::snprintf(text, sizeof(text), "%d", score());
        r.text(TextStyle::Caption, "FOOD EATEN", card.cx(), card.y + 160.0f, theme::kTextFaint,
               Align::Center);
    }
    r.text(TextStyle::Display, text, card.cx(), card.y + 264.0f, theme::kText, Align::Center);
    if (newBest_) {
        r.text(TextStyle::Body, "NEW BEST", card.cx(), card.y + 370.0f, theme::kGold, Align::Center);
    } else if (phaseTime_ > 1.2f) {
        r.text(TextStyle::Body, "Replaying", card.cx(), card.y + 370.0f, theme::kTextDim, Align::Center);
    }
    if (phaseTime_ >= kRetryDelay) {
        ui::hints(r, card.cx(), card.y + 446.0f, {{"OK", "Rematch"}});
        ui::hints(r, card.cx(), card.y + 510.0f, {{"BACK", "Title"}});
    }
}

void SnakeScreen::drawReady(Renderer& r) {
    const Rect card = drawTitleCard(r, "Eat, grow, and trap your rival.");

    char text[64];
    if (botsOnly_) {
        std::snprintf(text, sizeof(text), "Watch two bots play each other");
    } else {
        std::snprintf(text, sizeof(text), "This setup: %d won, %d lost, %d drawn \xC2\xB7 Best %d",
                      record("WINS"), record("LOSSES"), record("DRAWS"), best());
    }
    r.text(TextStyle::Caption, text, card.x + 56.0f, card.y + 286.0f, accent_);

    char level[16];
    std::snprintf(level, sizeof(level), "%d", level_);
    const char* labels[kRows] = {"Mode", "Bot level", "Map", "Speed"};
    const char* values[kRows] = {botsOnly_ ? "Bot vs Bot" : "Vs Bot", level, snake::mapName(map_),
                                 kSpeeds[speed_].name};
    for (int i = 0; i < kRows; ++i) {
        ui::selector(r, {card.x + 56.0f, card.y + 352.0f + i * 100.0f, card.w - 112.0f, 84.0f},
                     labels[i], values[i], row_ == i, accent_);
    }
    drawTitleFooter(r, card, "^v<>", "Change");
}
