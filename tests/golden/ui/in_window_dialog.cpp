// 窗口内对话框盖住页面文字：渲染器按"字形画在哪个形状之后"的绘制位置交错形状与
// 文本批次，对话框最后画的遮罩与卡片因此能盖住先画的页面文字。

#include <jewel/animation/animation_handle.hpp>
#include <jewel/animation/animated_value.hpp>
#include <jewel/graphics/border_style.hpp>
#include <jewel/graphics/blur_brush.hpp>
#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/shadow_style.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/style/color_role.hpp>
#include <jewel/style/control_visual.hpp>
#include <jewel/style/theme.hpp>
#include <jewel/text/text_layout.hpp>
#include <jewel/text/text_style.hpp>
#include <jewel/ui/controls/dialog.hpp>
#include <jewel/ui/widget.hpp>

#include <catch_amalgamated.hpp>

#include "support/golden_fixture.hpp"
#include "ui/scene_builder.hpp"
#include "ui/widget_internal.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

using jewel::Color;
using jewel::Dialog;
using jewel::DialogAction;
using jewel::DialogResult;
using jewel::Dispatcher;
using jewel::Ref;
using jewel::Size;
using jewel::SolidBrush;
using jewel::Widget;
using jewel::detail::SceneBuildOptions;
using jewel::detail::SceneComposer;

namespace {

// 对话框背后的"页面"：铺满底色，按需画多行文字（只有字形，没有形状）。
class PageWall : public Widget {
public:
    PageWall(Dispatcher& dispatcher, bool text) : Widget(dispatcher), text_(text) {}

    static jewel::TypeId typeTag() noexcept { return typeIdOf<PageWall>(); }

    jewel::TypeId typeId() const noexcept override { return typeTag(); }

protected:
    Size measure(Size) override { return Size{700.0f, 700.0f}; }

    void paint(jewel::PaintContext& context) override {
        context.drawShape(rectShape(jewel::Rect{0.0f, 0.0f, 700.0f, 700.0f}),
                          SolidBrush{jewel::Theme::light().color(jewel::style::ColorRole::Surface)});
        if (!text_) {
            return;
        }
        jewel::TextStyle style;
        style.font = jewel::Font::systemUI(18.0f);
        style.foreground = SolidBrush{Color::fromHex(0xFF000000)};
        for (int row = 0; row < 18; ++row) {
            const jewel::TextLayout layout =
                jewel::TextLayout::create("The quick brown fox jumps over the lazy dog 0123456789",
                                          style, 660.0f, 1.0f);
            context.drawText(layout, jewel::Point{20.0f, 8.0f + static_cast<float>(row) * 38.0f});
        }
        // 大字的笔画在背景柔焦后仍可辨认，防止把整页漏画误判为遮挡正确。
        style.font = jewel::Font::systemUI(96.0f);
        context.drawText(jewel::TextLayout::create("MMMMMM", style, 660.0f, 1.0f),
                         jewel::Point{20.0f, 12.0f});
        // 即使设计包自身不使用模糊，也要覆盖纯背景合成组与后续对话框的交错。
        context.drawShape(rectShape(jewel::Rect{10.0f, 640.0f, 100.0f, 40.0f}),
                          jewel::BlurBrush{4.0f});
    }

private:
    bool text_ = true;
};

// 把子控件叠在同一块区域上的容器（模拟窗口把对话框挂成最上层子控件）。
class Overlay : public Widget {
public:
    explicit Overlay(Dispatcher& dispatcher) : Widget(dispatcher) {}

    static jewel::TypeId typeTag() noexcept { return typeIdOf<Overlay>(); }

    jewel::TypeId typeId() const noexcept override { return typeTag(); }

    void add(Ref<Widget> child) {
        std::vector<Ref<Widget>> next(children().begin(), children().end());
        next.push_back(std::move(child));
        setChildren(std::move(next));
    }

protected:
    Size measure(Size availableSize) override {
        Size desired;
        for (const Ref<Widget>& child : children()) {
            const Size childSize = jewel::detail::measureWidget(*child, availableSize);
            desired.width = (std::max)(desired.width, childSize.width);
            desired.height = (std::max)(desired.height, childSize.height);
        }
        return desired;
    }

    void arrange(jewel::Rect finalRect) override {
        (void)finalRect;
        for (const Ref<Widget>& child : children()) {
            jewel::detail::arrangeWidget(*child, contentSlot());
        }
    }
};

// 只回答"令牌原样返回"的视觉宿主：用来向当前设计包问出对话框卡片的矩形。
class HostProbe final : public jewel::style::VisualHost {
public:
    jewel::anim::AnimationHandle animateVisual(jewel::anim::Animation) override { return {}; }
    jewel::anim::AnimatedValue<float> createAnimatedValue(float initial) override {
        return jewel::anim::AnimatedValue<float>(initial);
    }
    jewel::Brush resolveVisualBackground(const jewel::Brush& token) const override { return token; }
    jewel::Brush resolveVisualForeground(const jewel::Brush& token) const override { return token; }
    jewel::BorderStyle resolveVisualBorder(const jewel::BorderStyle& token) const override {
        return token;
    }
    jewel::ShadowStyle resolveVisualShadow(const jewel::ShadowStyle& token) const override {
        return token;
    }
    jewel::CornerRadii resolveVisualCorners(const jewel::CornerRadii& token) const override {
        return token;
    }
    jewel::CornerSmoothing resolveVisualSmoothing(const jewel::CornerSmoothing& token) const override {
        return token;
    }
    jewel::Font resolveVisualFont(const jewel::Font& token) const override { return token; }
};

jewel::golden::Image renderTree(jewel::golden::Fixture& fixture, Widget& root) {
    const float size = 700.0f;
    jewel::detail::measureWidget(root, Size{size, size});
    jewel::detail::arrangeWidget(root, jewel::Rect{0.0f, 0.0f, size, size});
    SceneBuildOptions options;
    options.viewport = {size, size};
    SceneComposer composer;
    return fixture.render(composer.build(root, options), 700, 1.0f);
}

} // namespace

TEST_CASE("An in-window dialog covers the page text below it", "[golden][ui]") {
    jewel::golden::Fixture& fixture = jewel::golden::fixture();
    if (!fixture.ready()) {
        return;
    }

    Dispatcher dispatcher;

    // 页面（只有文字）与对话框分别渲染，再渲染叠在一起的结果。
    Ref<PageWall> page(new PageWall(dispatcher, true));
    const jewel::golden::Image pageOnly = renderTree(fixture, *page);

    Ref<Dialog> dialog(new Dialog(dispatcher));
    dialog->title("Delete record");
    dialog->message("This cannot be undone. Continue?");
    dialog->actions({DialogAction{"Cancel", DialogResult::Cancel},
                     DialogAction{"Delete", DialogResult::OK}});
    const jewel::style::DialogView view{
        jewel::Theme::light(), dialog->title(), dialog->message(), dialog->actions(),
        jewel::Rect{0.0f, 0.0f, 700.0f, 700.0f}};
    HostProbe host;
    const std::unique_ptr<jewel::style::DialogVisual> visual =
        jewel::style::createDialogVisual(host);
    const jewel::Rect card = visual->cardBounds(view);
    REQUIRE_FALSE(card.isEmpty());

    Ref<Overlay> dialogOnlyRoot(new Overlay(dispatcher));
    dialogOnlyRoot->add(Ref<Widget>(new PageWall(dispatcher, false)));
    dialogOnlyRoot->add(dialog);
    const jewel::golden::Image dialogOnly = renderTree(fixture, *dialogOnlyRoot);

    Ref<Overlay> bothRoot(new Overlay(dispatcher));
    bothRoot->add(Ref<Widget>(new PageWall(dispatcher, true)));
    bothRoot->add(dialog);
    const jewel::golden::Image both = renderTree(fixture, *bothRoot);
    jewel::golden::dump(both, "ui_in_window_dialog");

    const auto channel = [](const jewel::golden::Image& image, int x, int y, int component) {
        return static_cast<int>(image.channel(x, y, component));
    };
    const auto differs = [&channel](const jewel::golden::Image& left,
                                    const jewel::golden::Image& right, int x, int y,
                                    int tolerance) {
        for (int component = 0; component < 3; ++component) {
            if (std::abs(channel(left, x, y, component) - channel(right, x, y, component)) >
                tolerance) {
                return true;
            }
        }
        return false;
    };

    // 卡片内部：叠上页面的结果必须与"只有对话框"完全一致——页面文字一点也不能
    // 透出来（此前文字总是在所有形状之后绘制，页面文字会压在卡片上）。
    std::uint32_t bleedCandidates = 0;
    std::uint32_t cardLeaks = 0;
    for (int y = static_cast<int>(card.y) + 4; y < static_cast<int>(card.bottom()) - 4; ++y) {
        for (int x = static_cast<int>(card.x) + 4; x < static_cast<int>(card.right()) - 4; ++x) {
            if (differs(pageOnly, dialogOnly, x, y, 40)) {
                ++bleedCandidates;
            }
            if (differs(both, dialogOnly, x, y, 6)) {
                ++cardLeaks;
            }
        }
    }
    CHECK(bleedCandidates > 500);
    CHECK(cardLeaks == 0);

    // 卡片外面：页面文字仍在（被遮罩压暗，但确实画着），不是把页面直接藏掉了。
    std::uint32_t pageVisibleOutside = 0;
    for (int y = 8; y < static_cast<int>(card.y) - 8; ++y) {
        for (int x = 8; x < 690; ++x) {
            if (differs(both, dialogOnly, x, y, 30)) {
                ++pageVisibleOutside;
            }
        }
    }
    CHECK(pageVisibleOutside > 500);
}
