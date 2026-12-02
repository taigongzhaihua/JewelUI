#pragma once

// The platform input contract. The event vocabulary (pointer actions, key codes,
// modifiers) comes from the base module, so the UI layer consumes exactly the
// values the backends produce; only the event payloads are declared here.

#include <jewel/core/input.hpp>

#include <cstdint>
#include <platform/api/display.hpp>
#include <string>

namespace jewel::platform {

/// Pointer, key, text and focus payloads handed to the window's input sink.
/// `Point` stays a platform type: the platform layer does not depend on the
/// graphics module.
struct PointerEvent {
    PointerAction action = PointerAction::Move;
    PointerButton button = PointerButton::None;
    Point position{};        // client area, device-independent pixels
    float wheelDelta = 0.0f; // in notches (positive == away from the user)
    Modifier modifiers = Modifier::None;
};

struct KeyEvent {
    KeyAction action = KeyAction::Down;
    KeyCode code = KeyCode::Unknown;
    Modifier modifiers = Modifier::None;
    bool repeat = false;
};

struct TextEvent {
    std::string text; // UTF-8
};

struct FocusEvent {
    bool focused = false;
};

/// Receives translated input on the window's owning thread, in arrival order.
class IInputSink {
public:
    IInputSink() = default;
    IInputSink(const IInputSink&) = delete;
    IInputSink& operator=(const IInputSink&) = delete;
    virtual ~IInputSink() = default;

    virtual void onPointerEvent(const PointerEvent& event) = 0;
    virtual void onKeyEvent(const KeyEvent& event) = 0;
    virtual void onTextEvent(const TextEvent& event) = 0;
    virtual void onFocusEvent(const FocusEvent& event) = 0;
    virtual void onDpiChanged(float dpiScale) = 0;
    virtual void onResized(Size size) = 0;
    virtual void onCloseRequested() = 0;
};

} // namespace jewel::platform
