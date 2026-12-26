#pragma once

// Logical remote-control buttons. The platform layer maps key codes to these.
enum class Key { Up, Down, Left, Right, Ok, Back, Menu, Count };

struct KeyEvent {
    Key key;
    bool down;
};
