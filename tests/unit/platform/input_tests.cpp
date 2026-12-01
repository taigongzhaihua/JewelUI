#include <catch_amalgamated.hpp>

#include <platform/win32/win32_internal.hpp>

using jewel::platform::KeyAction;
using jewel::platform::KeyCode;
using jewel::platform::PointerAction;
using jewel::platform::PointerButton;
using jewel::platform::win32::InputTranslator;
using jewel::platform::win32::keyCodeFromVirtualKey;

TEST_CASE("Virtual keys map to platform key codes", "[input]") {
    CHECK(keyCodeFromVirtualKey('A') == KeyCode::A);
    CHECK(keyCodeFromVirtualKey('Z') == KeyCode::Z);
    CHECK(keyCodeFromVirtualKey('0') == KeyCode::Digit0);
    CHECK(keyCodeFromVirtualKey('9') == KeyCode::Digit9);
    CHECK(keyCodeFromVirtualKey(VK_F1) == KeyCode::F1);
    CHECK(keyCodeFromVirtualKey(VK_F12) == KeyCode::F12);
    CHECK(keyCodeFromVirtualKey(VK_NUMPAD5) == KeyCode::Numpad5);
    CHECK(keyCodeFromVirtualKey(VK_ESCAPE) == KeyCode::Escape);
    CHECK(keyCodeFromVirtualKey(VK_LEFT) == KeyCode::Left);
    CHECK(keyCodeFromVirtualKey(VK_RETURN) == KeyCode::Enter);
    CHECK(keyCodeFromVirtualKey(VK_LSHIFT) == KeyCode::ShiftLeft);
    CHECK(keyCodeFromVirtualKey(VK_OEM_1) == KeyCode::OemSemicolon);
    CHECK(keyCodeFromVirtualKey(0xFF) == KeyCode::Unknown);
}

TEST_CASE("Pointer messages become pointer events", "[input]") {
    InputTranslator translator;
    translator.setDpiScale(2.0f);

    const auto move = translator.pointerEvent(nullptr, WM_MOUSEMOVE, 0, MAKELPARAM(200, 100));
    REQUIRE(move.has_value());
    CHECK(move->action == PointerAction::Move);
    CHECK(move->position.x == Catch::Approx(100.0f));
    CHECK(move->position.y == Catch::Approx(50.0f));

    const auto down = translator.pointerEvent(nullptr, WM_LBUTTONDOWN, 0, MAKELPARAM(0, 0));
    REQUIRE(down.has_value());
    CHECK(down->action == PointerAction::Down);
    CHECK(down->button == PointerButton::Left);

    const auto up = translator.pointerEvent(nullptr, WM_RBUTTONUP, 0, MAKELPARAM(0, 0));
    REQUIRE(up.has_value());
    CHECK(up->action == PointerAction::Up);
    CHECK(up->button == PointerButton::Right);

    CHECK_FALSE(translator.pointerEvent(nullptr, WM_KEYDOWN, 0, 0).has_value());
}

TEST_CASE("Wheel deltas are reported in notches", "[input]") {
    InputTranslator translator;

    const auto forward = translator.pointerEvent(nullptr, WM_MOUSEWHEEL, MAKEWPARAM(0, WHEEL_DELTA), 0);
    REQUIRE(forward.has_value());
    CHECK(forward->action == PointerAction::Wheel);
    CHECK(forward->wheelDelta == Catch::Approx(1.0f));

    const auto backward =
        translator.pointerEvent(nullptr, WM_MOUSEWHEEL, MAKEWPARAM(0, -2 * WHEEL_DELTA), 0);
    REQUIRE(backward.has_value());
    CHECK(backward->wheelDelta == Catch::Approx(-2.0f));
}

TEST_CASE("Key messages report action and repeat", "[input]") {
    InputTranslator translator;

    const auto press = translator.keyEvent(WM_KEYDOWN, 'A', 0);
    REQUIRE(press.has_value());
    CHECK(press->action == KeyAction::Down);
    CHECK(press->code == KeyCode::A);
    CHECK_FALSE(press->repeat);

    const auto held = translator.keyEvent(WM_KEYDOWN, 'A', 1LL << 30);
    REQUIRE(held.has_value());
    CHECK(held->repeat);

    const auto release = translator.keyEvent(WM_KEYUP, 'A', 0);
    REQUIRE(release.has_value());
    CHECK(release->action == KeyAction::Up);

    CHECK_FALSE(translator.keyEvent(WM_MOUSEMOVE, 'A', 0).has_value());
}

TEST_CASE("Text messages produce UTF-8", "[input]") {
    InputTranslator translator;

    const auto ascii = translator.textEvent(WM_CHAR, 'J');
    REQUIRE(ascii.has_value());
    CHECK(ascii->text == "J");

    // Surrogate pair for U+1F600 GRINNING FACE.
    CHECK_FALSE(translator.textEvent(WM_CHAR, 0xD83D).has_value());
    const auto emoji = translator.textEvent(WM_CHAR, 0xDE00);
    REQUIRE(emoji.has_value());
    CHECK(emoji->text == "\xF0\x9F\x98\x80");

    CHECK_FALSE(translator.textEvent(WM_CHAR, 0xDE00).has_value());
    CHECK_FALSE(translator.textEvent(WM_KEYDOWN, 'A').has_value());
}
