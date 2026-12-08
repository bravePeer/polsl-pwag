#pragma once

enum class InputButtonId : unsigned int
{
    // Keyboard
    W,
    A,
    S,
    D,
    Q,
    E,
    Space,
    Esc,

    Up,
    Left,
    Right,
    Down,
    Pause,

    // Mouse
    MouseLeft,
    MouseRight,
    MouseMiddle,

    Count
};

enum class InputAction
{
    Release,
    Press,
    Repeat
};
