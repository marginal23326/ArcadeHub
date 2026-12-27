#pragma once

// Logical remote-control buttons. The platform layer maps key codes to these.
enum class Key {
    Up, Down, Left, Right, Ok, Back, Menu,
    Num0, Num1, Num2, Num3, Num4, Num5, Num6, Num7, Num8, Num9,  // number pad, if the remote has one
    Count
};

struct KeyEvent {
    Key key;
    bool down;
};
