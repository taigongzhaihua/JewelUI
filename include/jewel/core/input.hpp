#pragma once

// MSVC reports 199711L for __cplusplus unless /Zc:__cplusplus is passed.
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <cstdint>

namespace jewel {

/// Shared input vocabulary (design 05 §9, design 06 §4.4).
///
/// The platform layer translates native messages into these values and the UI
/// layer routes them, so a key or a pointer button is one type end to end. They
/// live in the base module because both sides own them: duplicating the enums per
/// layer would need a translation table at every boundary.

/// Input devices a pointer event can come from.
enum class PointerDevice : std::uint8_t { Mouse, Pen, Touch };

/// What a pointer event does. `Enter`/`Leave` describe hover: the router produces
/// them when the pointer moves onto or off a widget, and the platform produces
/// `Leave` when the pointer exits the client area.
enum class PointerAction : std::uint8_t { Down, Up, Move, Enter, Leave, Wheel };

enum class PointerButton : std::uint8_t { None, Left, Right, Middle, X1, X2 };

enum class Modifier : std::uint32_t {
    None = 0,
    Shift = 1u << 0,
    Control = 1u << 1,
    Alt = 1u << 2,
    Windows = 1u << 3,
    CapsLock = 1u << 4,
};

constexpr Modifier operator|(Modifier lhs, Modifier rhs) noexcept {
    return static_cast<Modifier>(static_cast<std::uint32_t>(lhs) | static_cast<std::uint32_t>(rhs));
}

constexpr bool hasModifier(Modifier set, Modifier flag) noexcept {
    return (static_cast<std::uint32_t>(set) & static_cast<std::uint32_t>(flag)) != 0;
}

enum class KeyAction : std::uint8_t { Down, Up };

/// Physical key, independent of the keyboard layout. Text is delivered separately
/// (`TextEvent`/`TextInputEventArgs`), so a shortcut never depends on the IME.
enum class KeyCode : std::uint16_t {
    Unknown = 0,
    A,
    B,
    C,
    D,
    E,
    F,
    G,
    H,
    I,
    J,
    K,
    L,
    M,
    N,
    O,
    P,
    Q,
    R,
    S,
    T,
    U,
    V,
    W,
    X,
    Y,
    Z,
    Digit0,
    Digit1,
    Digit2,
    Digit3,
    Digit4,
    Digit5,
    Digit6,
    Digit7,
    Digit8,
    Digit9,
    Escape,
    Tab,
    CapsLock,
    Space,
    Enter,
    Backspace,
    Left,
    Right,
    Up,
    Down,
    Home,
    End,
    PageUp,
    PageDown,
    Insert,
    Delete,
    F1,
    F2,
    F3,
    F4,
    F5,
    F6,
    F7,
    F8,
    F9,
    F10,
    F11,
    F12,
    ShiftLeft,
    ShiftRight,
    ControlLeft,
    ControlRight,
    AltLeft,
    AltRight,
    LeftWindows,
    RightWindows,
    Menu,
    PrintScreen,
    ScrollLock,
    Pause,
    NumLock,
    Numpad0,
    Numpad1,
    Numpad2,
    Numpad3,
    Numpad4,
    Numpad5,
    Numpad6,
    Numpad7,
    Numpad8,
    Numpad9,
    NumpadAdd,
    NumpadSubtract,
    NumpadMultiply,
    NumpadDivide,
    NumpadDecimal,
    NumpadEnter,
    OemSemicolon,
    OemPlus,
    OemComma,
    OemMinus,
    OemPeriod,
    OemQuestion,
    OemTilde,
    OemOpenBrackets,
    OemCloseBrackets,
    OemQuote,
    OemBackslash
};

} // namespace jewel
