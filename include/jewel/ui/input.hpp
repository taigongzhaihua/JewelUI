#pragma once

// MSVC reports 199711L for __cplusplus unless /Zc:__cplusplus is passed.
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/core/ref.hpp>
#include <jewel/graphics/geometry.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

namespace jewel {

class Widget;

/// Input devices a pointer event can come from.
enum class PointerDevice : std::uint8_t { Mouse, Pen, Touch };

/// What a pointer event does. `Enter`/`Leave` are produced by the router when the
/// pointer moves onto or off a widget; the platform's window enter/leave is not
/// forwarded.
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
/// through `TextInputEventArgs`, so a shortcut never depends on the IME.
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

/// Which leg of the route is being delivered.
enum class RoutingPhase : std::uint8_t { Capture, Target, Bubble };

/// Fields every routed event shares (design 05 §9.1).
///
/// `source` is the hit test target and never changes; `target` is the widget the
/// handler currently runs on. Marking `handled` stops the route, which is what
/// gives capture/target/bubble its usual meaning.
struct RoutedEventArgs {
    Widget* source = nullptr;
    Widget* target = nullptr;
    RoutingPhase phase = RoutingPhase::Target;
    bool handled = false;
};

struct PointerEventArgs : RoutedEventArgs {
    PointerDevice device = PointerDevice::Mouse;
    PointerAction action = PointerAction::Move;
    PointerButton button = PointerButton::None;
    /// Position in the coordinates of the widget being handled, in DIP.
    Point position;
    /// Position in window (scene) coordinates, in DIP. Unchanged across the route.
    Point windowPosition;
    /// Wheel notches, positive away from the user.
    float wheelDelta = 0.0f;
    Modifier modifiers = Modifier::None;
    /// 0 for the mouse; touch and pen contacts carry distinct ids.
    std::uint32_t pointerId = 0;
};

struct KeyEventArgs : RoutedEventArgs {
    KeyAction action = KeyAction::Down;
    KeyCode code = KeyCode::Unknown;
    Modifier modifiers = Modifier::None;
    bool repeat = false;
    /// UTF-8 text the key produced, empty when it produces none. Only valid while
    /// the handler runs.
    std::string_view text;
};

struct TextInputEventArgs : RoutedEventArgs {
    /// UTF-8, delivered to the focused widget only. Only valid while the handler
    /// runs (IME composition is resolved by the platform).
    std::string_view text;
};

struct FocusEventArgs : RoutedEventArgs {
    /// True when the target just got focus, false when it lost it.
    bool focused = false;
};

class JEWEL_API FocusManager;

/// Turns platform input into routed calls on the widget tree (design 05 §9.1).
///
/// The router owns the hit test, the hover state, pointer capture and the focus
/// manager, and is created by the window that hosts the tree. Positions are window
/// DIP; every delivered event carries the local position of the widget handling it,
/// so handlers never convert coordinates themselves.
///
/// Route order is capture (root to target), target, bubble (target to root). A
/// handler that sets `handled` stops the route.
class JEWEL_API InputRouter {
public:
    explicit InputRouter(Widget& root);
    ~InputRouter();

    InputRouter(const InputRouter&) = delete;
    InputRouter& operator=(const InputRouter&) = delete;

    Widget& root() const noexcept;

    void pointerDown(Point windowPosition,
                     PointerButton button = PointerButton::Left,
                     Modifier modifiers = Modifier::None,
                     PointerDevice device = PointerDevice::Mouse,
                     std::uint32_t pointerId = 0);
    void pointerUp(Point windowPosition,
                   PointerButton button = PointerButton::Left,
                   Modifier modifiers = Modifier::None,
                   PointerDevice device = PointerDevice::Mouse,
                   std::uint32_t pointerId = 0);
    void pointerMove(Point windowPosition,
                     Modifier modifiers = Modifier::None,
                     PointerDevice device = PointerDevice::Mouse,
                     std::uint32_t pointerId = 0);
    void pointerWheel(Point windowPosition, float delta, Modifier modifiers = Modifier::None);
    /// The pointer left the window. Clears hover unless a widget holds the capture,
    /// which is what keeps a drag alive outside the window.
    void pointerLeave();

    /// Routes a key press. Returns true when a handler consumed it. When nothing
    /// handled `Tab` the focus moves, and `Escape` drops a pointer capture.
    bool keyDown(KeyCode code,
                 Modifier modifiers = Modifier::None,
                 bool repeat = false,
                 std::string_view text = {});
    void keyUp(KeyCode code, Modifier modifiers = Modifier::None);
    void textInput(std::string_view text);

    /// Drops hover and capture. The window calls it when it loses activation.
    void reset();

    /// Pointer capture: set automatically on `pointerDown`, released on
    /// `pointerUp`. While captured, moves and the release go to the capture target
    /// even when the pointer leaves it.
    void capture(Widget& widget);
    void releaseCapture(const Widget& widget);
    Widget* captured() const;
    bool isCaptured(const Widget& widget) const;

    /// Widget the pointer is over, or null.
    Widget* hovered() const;

    FocusManager& focus() noexcept;
    const FocusManager& focus() const noexcept;

private:
    class Impl;
    std::unique_ptr<Impl> impl_;
};

/// Keyboard focus for one widget tree (design 05 §9.2).
///
/// The chain is the visible, enabled, focusable controls in visual order, ordered
/// by `Control::tabIndex` (stable, so equal indexes keep visual order). `Tab` and
/// `Shift+Tab` move along it; focusing sends `FocusEventArgs` to the widget that
/// loses focus and to the one that gains it.
class JEWEL_API FocusManager {
public:
    explicit FocusManager(Widget& root);
    ~FocusManager();

    FocusManager(const FocusManager&) = delete;
    FocusManager& operator=(const FocusManager&) = delete;

    Widget& root() const noexcept;

    /// Widget that currently has keyboard focus, or null.
    Widget* focused() const;

    /// Focusable controls in tab order. Diagnostics, tests and the Tab navigation
    /// share this list.
    std::vector<Ref<Widget>> tabChain() const;

    /// Moves focus to `widget`. False when it is not a focusable, enabled control
    /// in this tree; the current focus stays.
    bool focus(Widget& widget);

    /// Next/previous entry of the tab chain, wrapping around. Returns false only
    /// when the chain is empty.
    bool focusNext();
    bool focusPrevious();

    /// Removes focus from the current widget, if any.
    void clear();

private:
    class Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace jewel
