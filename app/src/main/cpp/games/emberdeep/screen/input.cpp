// What each key does on each screen.
#include "games/emberdeep/screen/common.h"

using namespace screenparts;

void EmberScreen::readyKey(Key key) {
    if (!EmberGame::hasSave(app_.save()) || (key != Key::Up && key != Key::Down)) return;
    const int next = key == Key::Up ? 0 : 1;
    if (next != menu_) app_.mixer().play(Sfx::Select);
    menu_ = next;
    confirmErase_ = false;
}

void EmberScreen::playKey(Key key, bool down) {
    if (!down || growing_) return;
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

    if (travel_) {
        const int count = static_cast<int>(game_.world().waystones().size());
        if (key == Key::Left || key == Key::Right) {
            do travelPick_ = (travelPick_ + (key == Key::Left ? count - 1 : 1)) % count;
            while (!game_.waystoneLit(travelPick_));
            app_.mixer().play(Sfx::Select);
        } else if (key == Key::Ok) {
            travel_ = false;
            if (travelPick_ != game_.atWaystone()) game_.travel(travelPick_);
            react();
            store();
        } else {
            travel_ = false;
            app_.mixer().play(Sfx::Select);
        }
        return;
    }
    if (key == Key::Down && openTravel()) return;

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

// At a bell, with somewhere else to go, DOWN opens the way there.
bool EmberScreen::openTravel() {
    const int here = game_.atWaystone();
    if (here < 0 || game_.waystonesLit() < 2 || !game_.hero().grounded || game_.boss().active() ||
        game_.activeTrial() >= 0 || game_.dead()) {
        return false;
    }
    travel_ = true;
    travelPick_ = here;
    app_.mixer().play(Sfx::Select);
    return true;
}
