#include <catch_amalgamated.hpp>

#include <platform/api/display.hpp>
#include <platform/api/system.hpp>
#include <platform/win32/win32_internal.hpp>

using jewel::platform::dipToPixels;
using jewel::platform::pixelsToDip;

TEST_CASE("Caret preferences come from the system", "[display]") {
    const jewel::platform::CaretPreferences caret = jewel::platform::caretPreferences();
    // 插入符宽度必须是正数，否则光标会完全看不见；系统给的就是经典编辑控件的宽度。
    CHECK(caret.widthPixels > 0.0f);
    // 闪烁间隔要么是 0（用户关掉了闪烁），要么是个像样的正数（默认约 500 ms）。
    CHECK(caret.blinkInterval.count() >= 0);
    if (caret.blinkInterval.count() > 0) {
        CHECK(caret.blinkInterval >= std::chrono::milliseconds{1});
        CHECK(caret.blinkInterval <= std::chrono::milliseconds{5000});
    }
}

TEST_CASE("Pixels convert to DIP at the monitor scale", "[display]") {
    CHECK(pixelsToDip(96, 1.0f) == Catch::Approx(96.0f));
    CHECK(pixelsToDip(120, 1.25f) == Catch::Approx(96.0f));
    CHECK(pixelsToDip(192, 2.0f) == Catch::Approx(96.0f));
    CHECK(pixelsToDip(-48, 1.5f) == Catch::Approx(-32.0f));
}

TEST_CASE("DIP convert back to pixels", "[display]") {
    CHECK(dipToPixels(96.0f, 1.0f) == 96);
    CHECK(dipToPixels(96.0f, 1.25f) == 120);
    CHECK(dipToPixels(96.0f, 2.0f) == 192);
    CHECK(dipToPixels(10.5f, 1.0f) == 11);
}

TEST_CASE("Invalid scales fall back to 1:1", "[display]") {
    CHECK(pixelsToDip(50, 0.0f) == Catch::Approx(50.0f));
    CHECK(dipToPixels(50.0f, -1.0f) == 50);
}

TEST_CASE("DisplayInfo starts at a sane default", "[display]") {
    const jewel::platform::DisplayInfo info;

    CHECK(info.dpiScale == 1.0f);
    CHECK_FALSE(info.hdr);
    CHECK(info.name.empty());
    CHECK(info.workArea == jewel::Rect{});
}

TEST_CASE("Win32 DPI values map to scale factors", "[display]") {
    using jewel::platform::win32::dpiScaleFromDpi;

    CHECK(dpiScaleFromDpi(96) == Catch::Approx(1.0f));
    CHECK(dpiScaleFromDpi(120) == Catch::Approx(1.25f));
    CHECK(dpiScaleFromDpi(144) == Catch::Approx(1.5f));
    CHECK(dpiScaleFromDpi(192) == Catch::Approx(2.0f));
    CHECK(dpiScaleFromDpi(0) == Catch::Approx(1.0f));
}

TEST_CASE("UTF-8 round-trips through UTF-16", "[display]") {
    using jewel::platform::win32::toUtf16;
    using jewel::platform::win32::toUtf8;

    CHECK(toUtf8(toUtf16("JewelUI")) == "JewelUI");
    CHECK(toUtf8(toUtf16("设计语言")) == "设计语言");
    CHECK(toUtf8(L"\U0001F600") == "\xF0\x9F\x98\x80");
    CHECK(toUtf16("").empty());
    CHECK(toUtf8(L"").empty());
}
