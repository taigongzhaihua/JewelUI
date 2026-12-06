// 文本布局的预算检查。拖动窗口时每个文本块的宽度都会变，布局缓存全部落空，因此
// "新宽度下重建一份布局"是真正的热路径。时间断言只在 release 构建中生效；debug
// 构建只打印耗时。

#include <jewel/text/font.hpp>
#include <jewel/text/text_layout.hpp>
#include <jewel/text/text_style.hpp>

#include <catch_amalgamated.hpp>
#include <chrono>
#include <string>

namespace {

using jewel::Font;
using jewel::TextLayout;
using jewel::TextStyle;

constexpr int kWarmups = 8;
constexpr int kLayouts = 100;

double milliseconds(std::chrono::steady_clock::duration span) {
    return std::chrono::duration<double, std::milli>(span).count();
}

jewel::TextStyle paragraphStyle() {
    TextStyle style;
    style.font = Font::systemUI(14.0f);
    return style;
}

} // namespace

TEST_CASE("Rebuilding a layout at a new width stays cheap", "[perf][layout]") {
    const TextStyle style = paragraphStyle();
    const std::string text = "Material Design 3 的排版遵循一套可预测的行高与断行规则，"
                             "缓存必须让重复的宽度查询命中，否则拖动窗口时每个文本块都要重新整形。";
    REQUIRE_FALSE(TextLayout::create(text, style, 320.0f, 1.0f).empty());

    // 每个宽度都是一个新缓存键，测量的是完整的一次整形、断行与定位。
    float width = 280.0f;
    for (int index = 0; index < kWarmups; ++index) {
        REQUIRE_FALSE(TextLayout::create(text, style, width += 3.0f, 1.0f).empty());
    }

    const auto start = std::chrono::steady_clock::now();
    for (int index = 0; index < kLayouts; ++index) {
        const TextLayout layout = TextLayout::create(text, style, width += 3.0f, 1.0f);
        REQUIRE_FALSE(layout.empty());
        CHECK(layout.lines().size() >= 2);
    }
    const auto end = std::chrono::steady_clock::now();

    const double each = milliseconds(end - start) / kLayouts;
    WARN("layout at a new width: " << each * 1000.0 << " us for one paragraph");
#if defined(NDEBUG)
    CHECK(each < 0.15);
#endif
}

TEST_CASE("System UI font resolution is cached", "[perf][layout]") {
    // 默认构造的 `TextStyle` 就会解析一次系统 UI 字体，这条路径不能每次都问平台。
    Font font = Font::systemUI(14.0f);
    REQUIRE_FALSE(font.key().empty());

    constexpr int kResolutions = 200;
    const auto start = std::chrono::steady_clock::now();
    for (int index = 0; index < kResolutions; ++index) {
        font = Font::systemUI(14.0f);
    }
    const auto end = std::chrono::steady_clock::now();

    CHECK_FALSE(font.key().empty());
    const double total = milliseconds(end - start);
    WARN(kResolutions << " system UI resolutions: " << total << " ms");
#if defined(NDEBUG)
    CHECK(total < 5.0);
#endif
}
