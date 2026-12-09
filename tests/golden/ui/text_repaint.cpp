// 打字后新出现的字形必须在"加上它的那一帧"就画出来。
//
// 冷字形既改场景条目，也改图集页内容（页版本递增）。树上还有未改动的兄弟控件时，
// 它的绘制片段会被复用，片段里记着旧版本的页快照；旧快照交给后端就会把刚写进去的
// 字形像素覆盖掉，新字要等下一次重建（光标闪烁）才出现——正是"没见过的字要等光标
// 跳一下才出来"的现象。这里正是照这个次序搭的场景。

#include <catch_amalgamated.hpp>

#include <jewel/graphics/solid_brush.hpp>
#include <jewel/ui/controls/stack.hpp>
#include <jewel/ui/controls/text_box.hpp>
#include <jewel/ui/element.hpp>
#include <jewel/ui/input.hpp>
#include <jewel/ui/widget.hpp>

#include "support/golden_fixture.hpp"
#include "ui/reconciler.hpp"
#include "ui/scene_builder.hpp"

#include <cstdint>
#include <string>
#include <vector>

using jewel::Column;
using jewel::Dispatcher;
using jewel::Element;
using jewel::InputRouter;
using jewel::Ref;
using jewel::TextBox;
using jewel::Widget;
using jewel::detail::Reconciler;

namespace {

// 深色像素数：文本框表面是浅色，字形是深色。统计"非背景色"没有意义——浅色底
// 本来就算有内容，一直是满的。
std::uint64_t glyphInk(const jewel::golden::Image& image) {
    std::uint64_t ink = 0;
    for (std::uint32_t y = 0; y < image.height; ++y) {
        for (std::uint32_t x = 0; x < image.width; ++x) {
            const auto px = static_cast<int>(x);
            const auto py = static_cast<int>(y);
            const int value =
                (image.channel(px, py, 0) + image.channel(px, py, 1) + image.channel(px, py, 2)) /
                3;
            if (value < 96) {
                ++ink;
            }
        }
    }
    return ink;
}

jewel::golden::Image readTarget(jewel::golden::Fixture& fixture) {
    jewel::golden::Image image;
    image.width = fixture.target->width();
    image.height = fixture.target->height();
    image.pixels.resize(static_cast<std::size_t>(image.width) * image.height * 4u);
    REQUIRE(fixture.target->readPixels(image.pixels));
    return image;
}

std::size_t quadCount(const jewel::render::SceneSnapshot& scene) {
    std::size_t quads = 0;
    for (const jewel::render::GlyphItem& item : scene.glyphs) {
        quads += item.glyphs.size();
    }
    return quads;
}

} // namespace

TEST_CASE("A cold glyph is painted in the frame that adds it", "[golden][ui]") {
    jewel::golden::Fixture& fixture = jewel::golden::fixture();
    if (!fixture.ready()) {
        return;
    }

    Dispatcher dispatcher;
    Reconciler reconciler;
    Ref<Widget> root =
        reconciler.mount(Column().children({Element(TextBox()), Element(TextBox())}), dispatcher);
    REQUIRE(root);

    const jewel::Size constraint{320.0f, 240.0f};
    const jewel::Rect bounds{0.0f, 0.0f, 320.0f, 240.0f};
    jewel::detail::measureWidget(*root, constraint);
    jewel::detail::arrangeWidget(*root, bounds);
    REQUIRE(root->children().size() == 2);
    TextBox* unchanged = dynamic_cast<TextBox*>(root->children()[0].get());
    TextBox* edited = dynamic_cast<TextBox*>(root->children()[1].get());
    REQUIRE(unchanged != nullptr);
    REQUIRE(edited != nullptr);
    InputRouter router(*root);
    REQUIRE(router.focus().focus(*edited));

    unchanged->text("ab");
    edited->text("ab");
    jewel::detail::measureWidget(*root, constraint);
    jewel::detail::arrangeWidget(*root, bounds);

    jewel::detail::SceneBuildOptions options;
    options.viewport = {static_cast<float>(fixture.target->width()),
                        static_cast<float>(fixture.target->height())};
    options.dpiScale = 1.0f;
    options.incrementalDamage = true;
    options.clearColor = {0.0f, 0.0f, 0.0f, 1.0f};
    jewel::detail::SceneComposer composer;

    // 第一帧：两个文本框都画 "ab"，作为基线。
    const auto baseline = composer.build(*root, options);
    REQUIRE(quadCount(baseline) == 4);
    REQUIRE(fixture.device->encodeOffscreen(*fixture.target, baseline));
    const jewel::golden::Image before = readTarget(fixture);

    // 只改第二个：第一个的片段会被整段复用，它带着旧版本的页快照。
    router.textInput("\xE6\xBC\xA2");  // 漢
    REQUIRE(edited->text() == "ab\xE6\xBC\xA2");
    const auto typed = composer.build(*root, options);
    REQUIRE(quadCount(typed) == 5);
    // 全场景只有一张图集页，且本帧的快照必须是写入新字形之后的版本。
    REQUIRE(typed.atlasPages.size() == 1);
    REQUIRE(typed.atlasPages.front().version > baseline.atlasPages.front().version);

    REQUIRE(fixture.device->encodeOffscreen(*fixture.target, typed));
    const jewel::golden::Image after = readTarget(fixture);

    // 多了一个字：深色笔画必须变多。被旧快照覆盖就还是上一帧的样子。
    CHECK(glyphInk(after) > glyphInk(before));
    jewel::golden::dump(after, "ui_text_repaint_after");
}
