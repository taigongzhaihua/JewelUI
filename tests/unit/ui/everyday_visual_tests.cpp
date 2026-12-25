// Everyday 设计包（设计 10）的控件度量、浮层留白与关键配色断言。
// 这些期望值只属于 Everyday；MD3 构建下整组跳过。

#include <jewel/animation/animated_value.hpp>
#include <jewel/animation/animation_handle.hpp>
#include <jewel/animation/group.hpp>
#include <jewel/graphics/acrylic_brush.hpp>
#include <jewel/graphics/blur_brush.hpp>
#include <jewel/graphics/border_style.hpp>
#include <jewel/graphics/gradient_brush.hpp>
#include <jewel/graphics/shadow_style.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/graphics/svg_document.hpp>
#include <jewel/style/color_role.hpp>
#include <jewel/style/control_visual.hpp>
#include <jewel/style/theme.hpp>
#include <jewel/ui/controls/dialog_action.hpp>
#include <jewel/ui/paint_context.hpp>

#include <catch_amalgamated.hpp>

#include <cmath>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "graphics/shape_desc.hpp"
#include "support/design_guard.hpp"

using jewel::Color;
using jewel::CornerRadii;
using jewel::CornerSmoothing;
using jewel::DialogAction;
using jewel::DialogResult;
using jewel::DisplayList;
using jewel::MenuItemKind;
using jewel::PaintCommand;
using jewel::PaintCommandKind;
using jewel::PaintContext;
using jewel::Point;
using jewel::Rect;
using jewel::Shape;
using jewel::Size;
using jewel::Theme;
using jewel::Thickness;
using jewel::style::CheckBoxView;
using jewel::style::ColorRole;
using jewel::style::SegmentedButtonView;
using jewel::style::DialogView;
using jewel::style::DividerView;
using jewel::style::ExpanderView;
using jewel::style::MenuItemView;
using jewel::style::NavigationItemView;
using jewel::style::NumberBoxView;
using jewel::style::SplitButtonView;
using jewel::style::TabBackgroundView;
using jewel::style::TabItemView;
using jewel::style::TitleBarButton;
using jewel::style::TitleBarView;
using jewel::style::TreeViewItemView;

namespace {

class VisualHostProbe final : public jewel::style::VisualHost {
public:
    jewel::anim::AnimationHandle animateVisual(jewel::anim::Animation animation) override {
        const jewel::anim::Duration duration = animation.duration();
        if (duration != jewel::anim::Duration::max()) {
            animation.sampleFinal(duration);
        }
        return {};
    }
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
    jewel::CornerSmoothing resolveVisualSmoothing(
        const jewel::CornerSmoothing& token) const override {
        return token;
    }
    jewel::Font resolveVisualFont(const jewel::Font& token) const override { return token; }
};

bool sameColor(const Color& actual, const Color& expected, float margin = 0.001f) {
    return std::abs(actual.r - expected.r) < margin &&
           std::abs(actual.g - expected.g) < margin &&
           std::abs(actual.b - expected.b) < margin &&
           std::abs(actual.a - expected.a) < margin;
}

std::optional<PaintCommand> findSolidShape(const DisplayList& list, const Color& expected) {
    for (const PaintCommand& command : list.commands()) {
        if (command.kind != PaintCommandKind::Shape || command.stroked) {
            continue;
        }
        const std::optional<Color> flat = command.brush.flatColor();
        if (flat.has_value() && sameColor(*flat, expected)) {
            return command;
        }
    }
    return std::nullopt;
}

bool hasColor(const DisplayList& list, const Color& expected) {
    for (const PaintCommand& command : list.commands()) {
        const std::optional<Color> flat = command.brush.flatColor();
        if (flat.has_value() && sameColor(*flat, expected)) {
            return true;
        }
        if (command.stroked) {
            const std::optional<Color> stroke = command.stroke.brush.flatColor();
            if (stroke.has_value() && sameColor(*stroke, expected)) {
                return true;
            }
        }
    }
    return false;
}

std::optional<Rect> findStrokedShape(const DisplayList& list) {
    for (const PaintCommand& command : list.commands()) {
        if (command.kind == PaintCommandKind::Shape && command.stroked &&
            !command.shape.isEmpty()) {
            return command.shape.bounds();
        }
    }
    return std::nullopt;
}

std::optional<Shape> findStrokedPath(const DisplayList& list) {
    for (const PaintCommand& command : list.commands()) {
        if (command.kind == PaintCommandKind::Shape && command.stroked &&
            !command.shape.isEmpty()) {
            return command.shape;
        }
    }
    return std::nullopt;
}

} // namespace

TEST_CASE("Everyday badge and button use compact PC metrics and the primary palette",
          "[everyday]") {
    JEWEL_SKIP_UNLESS_EVERYDAY();
    const Theme theme = Theme::light();
    VisualHostProbe host;

    {
        const std::unique_ptr<jewel::style::BadgeVisual> badge =
            jewel::style::createBadgeVisual(host);
        const jewel::style::BadgeView dot{
            .theme = theme,
            .text = "",
            .bounds = Rect{0.0f, 0.0f, 8.0f, 8.0f},
            .dpiScale = 1.0f,
        };
        const Size size = badge->measure(dot, Size{100.0f, 100.0f});
        CHECK(size.width == Catch::Approx(8.0f));
        CHECK(size.height == Catch::Approx(8.0f));

        const jewel::style::BadgeView labeled{
            .theme = theme,
            .text = "9",
            .bounds = Rect{0.0f, 0.0f, 18.0f, 18.0f},
            .dpiScale = 1.0f,
        };
        const Size labeledSize = badge->measure(labeled, Size{100.0f, 100.0f});
        CHECK(labeledSize.height == Catch::Approx(18.0f));
        CHECK(labeledSize.width == Catch::Approx(18.0f));

        PaintContext context(Size{8.0f, 8.0f});
        badge->paint(context, dot);
        const DisplayList list = context.finish();
        const std::optional<PaintCommand> fill =
            findSolidShape(list, theme.color(ColorRole::Primary));
        REQUIRE(fill.has_value());
        const jewel::detail::ShapeDescription shape =
            jewel::detail::describeShape(fill->shape);
        CHECK(shape.localBounds.width == Catch::Approx(8.0f));
        CHECK(shape.localBounds.height == Catch::Approx(8.0f));
    }

    {
        const std::unique_ptr<jewel::style::ButtonVisual> button =
            jewel::style::createButtonVisual(host);
        jewel::style::ButtonView view{
            .theme = theme,
            .text = "",
            .bounds = Rect{0.0f, 0.0f, 64.0f, 32.0f},
            .contentBounds = Rect{0.0f, 0.0f, 64.0f, 32.0f},
            .dpiScale = 1.0f,
            .variant = "primary",
        };
        const Size measured = button->measure(view, Size{200.0f, 200.0f}, std::nullopt);
        CHECK(measured.width == Catch::Approx(64.0f));
        CHECK(measured.height == Catch::Approx(32.0f));
        const jewel::detail::ShapeDescription surface =
            jewel::detail::describeShape(button->surface(view));
        CHECK(surface.radii.topLeft == Catch::Approx(6.0f));

        PaintContext context(Size{64.0f, 32.0f});
        button->paint(context, view);
        const DisplayList list = context.finish();
        const std::optional<PaintCommand> fill =
            findSolidShape(list, theme.color(ColorRole::Primary));
        REQUIRE(fill.has_value());
        const jewel::detail::ShapeDescription shape =
            jewel::detail::describeShape(fill->shape);
        CHECK(shape.radii.topLeft == Catch::Approx(6.0f));
        CHECK(shape.localBounds.width == Catch::Approx(64.0f));
        CHECK(shape.localBounds.height == Catch::Approx(32.0f));
    }
}

TEST_CASE("Everyday buttons tint their ripple with the variant's content colour", "[everyday]") {
    JEWEL_SKIP_UNLESS_EVERYDAY();
    const Theme theme = Theme::light();
    VisualHostProbe host;

    const auto check = [&theme, &host](std::string_view variant, ColorRole content, float alpha) {
        const std::unique_ptr<jewel::style::ButtonVisual> button =
            jewel::style::createButtonVisual(host);
        jewel::style::ButtonView view{
            .theme = theme,
            .text = "",
            .bounds = Rect{0.0f, 0.0f, 64.0f, 32.0f},
            .contentBounds = Rect{0.0f, 0.0f, 64.0f, 32.0f},
            .dpiScale = 1.0f,
            .variant = variant,
        };
        button->pressed(view, Point{32.0f, 16.0f});
        PaintContext context(Size{64.0f, 32.0f});
        button->paint(context, view);
        const DisplayList list = context.finish();
        bool found = false;
        for (const PaintCommand& command : list.commands()) {
            if (command.kind != PaintCommandKind::Shape || command.stroked) {
                continue;
            }
            const jewel::RadialGradientBrush* gradient = command.brush.asRadialGradient();
            if (gradient == nullptr || gradient->stops.empty()) {
                continue;
            }
            found = true;
            CHECK(sameColor(gradient->stops.front().color,
                            theme.color(content).withAlpha(alpha), 0.002f));
        }
        CHECK(found);
    };

    check("", ColorRole::OnSurface, 0.10f);
    check("primary", ColorRole::OnPrimary, 0.12f);
}

TEST_CASE("Everyday list items paint their current selection without prior interaction",
          "[everyday]") {
    JEWEL_SKIP_UNLESS_EVERYDAY();
    const Theme theme = Theme::light();
    VisualHostProbe host;
    const std::unique_ptr<jewel::style::ListItemVisual> item =
        jewel::style::createListItemVisual(host);
    jewel::style::ListItemView view{
        .theme = theme,
        .text = "Inbox",
        .bounds = Rect{0.0f, 0.0f, 200.0f, 36.0f},
        .dpiScale = 1.0f,
        .variant = "navigation",
        .selected = true,
    };

    PaintContext selectedContext(Size{200.0f, 36.0f});
    item->paint(selectedContext, view);
    const DisplayList selectedList = selectedContext.finish();
    CHECK(findSolidShape(selectedList, theme.color(ColorRole::PrimaryContainer)).has_value());

    view.selected = false;
    PaintContext normalContext(Size{200.0f, 36.0f});
    item->paint(normalContext, view);
    const DisplayList normalList = normalContext.finish();
    CHECK_FALSE(
        findSolidShape(normalList, theme.color(ColorRole::PrimaryContainer)).has_value());
}

TEST_CASE("Everyday tabs draw the selected surface and indicator below transparent items",
          "[everyday]") {
    JEWEL_SKIP_UNLESS_EVERYDAY();
    const Theme theme = Theme::light();
    VisualHostProbe host;

    const std::unique_ptr<jewel::style::TabBackgroundVisual> background =
        jewel::style::createTabBackgroundVisual(host);
    const TabBackgroundView backgroundView{
        .theme = theme,
        .bounds = Rect{0.0f, 0.0f, 200.0f, 36.0f},
        .selected = Rect{0.0f, 0.0f, 80.0f, 36.0f},
        .hasSelection = true,
        .dpiScale = 1.0f,
    };
    background->stateChanged(backgroundView);
    PaintContext backgroundContext(Size{200.0f, 36.0f});
    background->paint(backgroundContext, backgroundView);
    const DisplayList backgroundList = backgroundContext.finish();
    const std::optional<PaintCommand> selectedFill =
        findSolidShape(backgroundList, theme.color(ColorRole::SurfaceContainerLowest));
    const std::optional<PaintCommand> indicator =
        findSolidShape(backgroundList, theme.color(ColorRole::Primary));
    REQUIRE(selectedFill.has_value());
    REQUIRE(indicator.has_value());
    const jewel::detail::ShapeDescription selectedShape =
        jewel::detail::describeShape(selectedFill->shape);
    CHECK(selectedShape.localBounds.width == Catch::Approx(80.0f));
    CHECK(selectedShape.localBounds.height == Catch::Approx(36.0f));
    const jewel::detail::ShapeDescription indicatorShape =
        jewel::detail::describeShape(indicator->shape);
    CHECK(indicatorShape.localBounds.width == Catch::Approx(60.0f));
    CHECK(indicatorShape.localBounds.height == Catch::Approx(2.0f));
    CHECK(indicatorShape.localBounds.y == Catch::Approx(34.0f));

    const std::unique_ptr<jewel::style::TabItemVisual> tab =
        jewel::style::createTabItemVisual(host);
    const TabItemView tabView{
        .theme = theme,
        .header = "Tab",
        .bounds = Rect{0.0f, 0.0f, 80.0f, 36.0f},
        .dpiScale = 1.0f,
        .selected = true,
    };
    PaintContext tabContext(Size{80.0f, 36.0f});
    tab->paint(tabContext, tabView);
    const DisplayList tabList = tabContext.finish();
    CHECK_FALSE(
        findSolidShape(tabList, theme.color(ColorRole::SurfaceContainerLowest)).has_value());
}

TEST_CASE("Everyday dividers span the parent or stay inside its padding", "[everyday]") {
    JEWEL_SKIP_UNLESS_EVERYDAY();
    const Theme theme = Theme::light();
    VisualHostProbe host;
    const std::unique_ptr<jewel::style::DividerVisual> divider =
        jewel::style::createDividerVisual(host);
    const Color lineColor = theme.color(ColorRole::OutlineVariant);

    const DividerView full{
        .theme = theme,
        .bounds = Rect{16.0f, 0.0f, 168.0f, 1.0f},
        .variant = {},
        .vertical = false,
        .thickness = 0.0f,
        .hasInset = false,
        .startInset = 0.0f,
        .endInset = 0.0f,
        .parentPadding = Thickness::all(16.0f),
    };
    PaintContext fullContext(Size{200.0f, 1.0f});
    divider->paint(fullContext, full);
    const DisplayList fullList = fullContext.finish();
    const std::optional<PaintCommand> fullLine = findSolidShape(fullList, lineColor);
    REQUIRE(fullLine.has_value());
    CHECK(fullLine->shape.bounds().x == Catch::Approx(0.0f));
    CHECK(fullLine->shape.bounds().width == Catch::Approx(200.0f));

    DividerView inset = full;
    inset.variant = "inset";
    PaintContext insetContext(Size{200.0f, 1.0f});
    divider->paint(insetContext, inset);
    const DisplayList insetList = insetContext.finish();
    const std::optional<PaintCommand> insetLine = findSolidShape(insetList, lineColor);
    REQUIRE(insetLine.has_value());
    CHECK(insetLine->shape.bounds().x == Catch::Approx(16.0f));
    CHECK(insetLine->shape.bounds().width == Catch::Approx(168.0f));
}

TEST_CASE("Everyday expanders and tree items point their chevrons correctly", "[everyday]") {
    JEWEL_SKIP_UNLESS_EVERYDAY();
    const Theme theme = Theme::light();
    VisualHostProbe host;

    {
        const std::unique_ptr<jewel::style::ExpanderVisual> expander =
            jewel::style::createExpanderVisual(host);
        ExpanderView view{
            .theme = theme,
            .bounds = Rect{0.0f, 0.0f, 200.0f, 36.0f},
            .header = "高级设置",
            .hasContent = true,
            .reveal = 0.0f,
            .headerExtent = 36.0f,
        };
        PaintContext collapsedContext(Size{200.0f, 36.0f});
        expander->paint(collapsedContext, view);
        const std::optional<Shape> collapsed = findStrokedPath(collapsedContext.finish());
        REQUIRE(collapsed.has_value());
        const float centreX = 200.0f - 12.0f - 7.0f;
        CHECK(collapsed->distance(Point{centreX, 18.0f + 2.8f}) < 0.1f);
        CHECK(collapsed->distance(Point{centreX, 18.0f - 2.8f}) > 1.0f);

        view.reveal = 1.0f;
        view.expanded = true;
        PaintContext expandedContext(Size{200.0f, 36.0f});
        expander->paint(expandedContext, view);
        const std::optional<Shape> expanded = findStrokedPath(expandedContext.finish());
        REQUIRE(expanded.has_value());
        CHECK(expanded->distance(Point{centreX, 18.0f - 2.8f}) < 0.1f);
        CHECK(expanded->distance(Point{centreX, 18.0f + 2.8f}) > 1.0f);
    }

    {
        const std::unique_ptr<jewel::style::TreeViewItemVisual> tree =
            jewel::style::createTreeViewItemVisual(host);
        TreeViewItemView view{
            .theme = theme,
            .bounds = Rect{0.0f, 0.0f, 200.0f, 32.0f},
            .header = "文档",
            .expandable = true,
            .expanded = false,
            .reveal = 0.0f,
        };
        PaintContext collapsedContext(Size{200.0f, 32.0f});
        tree->paint(collapsedContext, view);
        const std::optional<Rect> collapsed = findStrokedShape(collapsedContext.finish());
        REQUIRE(collapsed.has_value());
        CHECK(collapsed->width < collapsed->height);

        view.expanded = true;
        view.reveal = 1.0f;
        PaintContext expandedContext(Size{200.0f, 32.0f});
        tree->paint(expandedContext, view);
        const std::optional<Rect> expanded = findStrokedShape(expandedContext.finish());
        REQUIRE(expanded.has_value());
        CHECK(expanded->width > expanded->height);
    }
}

TEST_CASE("Everyday title bar is seamless and uses a soft close pill on hover", "[everyday]") {
    JEWEL_SKIP_UNLESS_EVERYDAY();
    const Theme theme = Theme::light();
    VisualHostProbe host;
    const std::unique_ptr<jewel::style::TitleBarVisual> bar =
        jewel::style::createTitleBarVisual(host);
    TitleBarView view{
        .theme = theme,
        .title = {},
        .bounds = Rect{0.0f, 0.0f, 200.0f, 40.0f},
        .showMinimize = false,
        .showMaximize = false,
        .showClose = true,
    };

    bar->stateChanged(view);
    PaintContext restContext(Size{200.0f, 40.0f});
    bar->paint(restContext, view);
    const DisplayList rest = restContext.finish();
    CHECK(hasColor(rest, theme.color(ColorRole::OnSurface)));
    CHECK_FALSE(hasColor(rest, theme.color(ColorRole::Error)));
    // 标题栏背景透明，直接使用窗口背景，也不画底部分隔线。
    CHECK_FALSE(findSolidShape(rest, theme.color(ColorRole::Surface)).has_value());
    CHECK_FALSE(findSolidShape(rest, theme.color(ColorRole::OutlineVariant)).has_value());

    const auto iconDocument = jewel::SvgDocument::parse(
        R"svg(<svg viewBox="0 0 16 16"><rect width="16" height="16" fill="currentColor"/></svg>)svg");
    REQUIRE(iconDocument.hasValue());
    jewel::style::TitleBarVisual* raw = bar.get();
    const float withoutIcon = raw->measure(view, Size{400.0f, 40.0f}).width;
    view.title = "JewelUI";
    view.icon = iconDocument.value();
    CHECK(raw->measure(view, Size{400.0f, 40.0f}).width > withoutIcon + 16.0f);
    PaintContext iconContext(Size{240.0f, 40.0f});
    view.bounds = Rect{0.0f, 0.0f, 240.0f, 40.0f};
    bar->paint(iconContext, view);
    CHECK(hasColor(iconContext.finish(), theme.color(ColorRole::Primary)));
    view.title = {};
    view.icon = {};
    view.bounds = Rect{0.0f, 0.0f, 200.0f, 40.0f};

    view.hovered = TitleBarButton::Close;
    bar->stateChanged(view);
    PaintContext hotContext(Size{200.0f, 40.0f});
    bar->paint(hotContext, view);
    const DisplayList hot = hotContext.finish();
    CHECK(hasColor(hot, theme.color(ColorRole::Error)));
    CHECK_FALSE(hasColor(hot, theme.color(ColorRole::OnError)));
    CHECK_FALSE(hasColor(hot, theme.color(ColorRole::OnSurface)));
    bool softPill = false;
    for (const PaintCommand& command : hot.commands()) {
        if (command.kind != PaintCommandKind::Shape || command.stroked) {
            continue;
        }
        const jewel::SolidBrush* solid = command.brush.asSolid();
        if (solid != nullptr &&
            sameColor(solid->color.withAlpha(1.0f), theme.color(ColorRole::Error), 0.002f) &&
            solid->color.a > 0.0f && solid->color.a < 0.5f) {
            softPill = true;
        }
    }
    CHECK(softPill);
}

TEST_CASE("Everyday navigation items keep a 16 DIP icon in both forms", "[everyday]") {
    JEWEL_SKIP_UNLESS_EVERYDAY();
    const Theme theme = Theme::light();
    VisualHostProbe host;
    const std::unique_ptr<jewel::style::NavigationItemVisual> nav =
        jewel::style::createNavigationItemVisual(host);

    const NavigationItemView expanded{
        .theme = theme,
        .text = "文档",
        .bounds = Rect{0.0f, 0.0f, 200.0f, 36.0f},
        .dpiScale = 1.0f,
        .compact = false,
        .hasLeading = true,
        .leadingSize = Size{24.0f, 24.0f},
        .selected = true,
    };
    CHECK(nav->measure(expanded, Size{200.0f, 100.0f}, Size{24.0f, 24.0f}).height ==
          Catch::Approx(36.0f));
    const Rect expandedIcon = nav->leadingBounds(expanded);
    CHECK(expandedIcon.x == Catch::Approx(18.0f));
    CHECK(expandedIcon.y == Catch::Approx(10.0f));
    CHECK(expandedIcon.width == Catch::Approx(16.0f));
    CHECK(expandedIcon.height == Catch::Approx(16.0f));
    PaintContext expandedContext(Size{200.0f, 36.0f});
    nav->paint(expandedContext, expanded);
    const DisplayList expandedList = expandedContext.finish();
    const std::optional<PaintCommand> expandedFill =
        findSolidShape(expandedList, theme.color(ColorRole::PrimaryContainer));
    REQUIRE(expandedFill.has_value());
    CHECK(expandedFill->shape.bounds().x == Catch::Approx(8.0f));
    CHECK(expandedFill->shape.bounds().width == Catch::Approx(184.0f));
    bool hasText = false;
    for (const PaintCommand& command : expandedList.commands()) {
        hasText = hasText || command.kind == PaintCommandKind::Text;
    }
    CHECK(hasText);

    NavigationItemView compact = expanded;
    compact.bounds = Rect{0.0f, 0.0f, 48.0f, 36.0f};
    compact.compact = true;
    const Rect compactIcon = nav->leadingBounds(compact);
    CHECK(compactIcon.x == Catch::Approx(16.0f));
    CHECK(compactIcon.y == Catch::Approx(10.0f));
    CHECK(compactIcon.width == Catch::Approx(16.0f));
    CHECK(compactIcon.height == Catch::Approx(16.0f));
    PaintContext compactContext(Size{48.0f, 36.0f});
    nav->paint(compactContext, compact);
    const DisplayList compactList = compactContext.finish();
    const std::optional<PaintCommand> compactFill =
        findSolidShape(compactList, theme.color(ColorRole::PrimaryContainer));
    REQUIRE(compactFill.has_value());
    CHECK(compactFill->shape.bounds().x == Catch::Approx(4.0f));
    CHECK(compactFill->shape.bounds().width == Catch::Approx(40.0f));
    bool compactHasText = false;
    for (const PaintCommand& command : compactList.commands()) {
        compactHasText = compactHasText || command.kind == PaintCommandKind::Text;
    }
    CHECK_FALSE(compactHasText);
}

TEST_CASE("Everyday navigation items render headers, separators, levels and chevrons",
          "[everyday]") {
    JEWEL_SKIP_UNLESS_EVERYDAY();
    const Theme theme = Theme::light();
    VisualHostProbe host;
    const std::unique_ptr<jewel::style::NavigationItemVisual> nav =
        jewel::style::createNavigationItemVisual(host);

    const NavigationItemView separator{
        .theme = theme,
        .bounds = Rect{0.0f, 0.0f, 200.0f, 9.0f},
        .dpiScale = 1.0f,
        .separator = true,
    };
    CHECK(nav->measure(separator, Size{200.0f, 100.0f}, std::nullopt).height ==
          Catch::Approx(9.0f));
    PaintContext separatorContext(Size{200.0f, 9.0f});
    nav->paint(separatorContext, separator);
    const std::optional<PaintCommand> line =
        findSolidShape(separatorContext.finish(), theme.color(ColorRole::OutlineVariant));
    REQUIRE(line.has_value());
    CHECK(line->shape.bounds().x == Catch::Approx(8.0f));
    CHECK(line->shape.bounds().y == Catch::Approx(4.0f));
    CHECK(line->shape.bounds().width == Catch::Approx(184.0f));
    CHECK(line->shape.bounds().height == Catch::Approx(1.0f));

    const NavigationItemView header{
        .theme = theme,
        .text = "分组",
        .bounds = Rect{0.0f, 0.0f, 200.0f, 30.0f},
        .dpiScale = 1.0f,
        .header = true,
    };
    CHECK(nav->measure(header, Size{200.0f, 100.0f}, std::nullopt).height ==
          Catch::Approx(30.0f));
    PaintContext headerContext(Size{200.0f, 30.0f});
    nav->paint(headerContext, header);
    const DisplayList headerList = headerContext.finish();
    bool headerHasText = false;
    for (const PaintCommand& command : headerList.commands()) {
        headerHasText = headerHasText || command.kind == PaintCommandKind::Text;
    }
    CHECK(headerHasText);
    CHECK_FALSE(
        findSolidShape(headerList, theme.color(ColorRole::PrimaryContainer)).has_value());

    const NavigationItemView nested{
        .theme = theme,
        .text = "子项",
        .bounds = Rect{0.0f, 0.0f, 200.0f, 36.0f},
        .dpiScale = 1.0f,
        .hasLeading = true,
        .leadingSize = Size{16.0f, 16.0f},
        .level = 1,
        .expandable = true,
    };
    CHECK(nav->measure(nested, Size{200.0f, 100.0f}, Size{16.0f, 16.0f}).height ==
          Catch::Approx(36.0f));
    CHECK(nav->leadingBounds(nested).x == Catch::Approx(34.0f));
    PaintContext nestedContext(Size{200.0f, 36.0f});
    nav->paint(nestedContext, nested);
    CHECK(findStrokedShape(nestedContext.finish()).has_value());
}

TEST_CASE("Everyday navigation panes use tonal fill without a divider line", "[everyday]") {
    JEWEL_SKIP_UNLESS_EVERYDAY();
    const Theme theme = Theme::light();
    VisualHostProbe host;
    const std::unique_ptr<jewel::style::NavigationViewVisual> visual =
        jewel::style::createNavigationViewVisual(host);
    const jewel::style::NavigationViewView view{
        .theme = theme,
        .bounds = Rect{0.0f, 0.0f, 200.0f, 48.0f},
        .dpiScale = 1.0f,
        .top = true,
    };
    PaintContext context(Size{200.0f, 48.0f});
    visual->paintPane(context, view);
    const DisplayList list = context.finish();
    CHECK(findSolidShape(list, theme.color(ColorRole::SurfaceContainerLow)).has_value());
    CHECK_FALSE(findSolidShape(list, theme.color(ColorRole::OutlineVariant)).has_value());

    // 高对比度保留实线边界，帮助辨认面板与内容区。
    const Theme highContrast = theme.withContrast(jewel::style::ContrastLevel::High);
    const jewel::style::NavigationViewView contrastView{
        .theme = highContrast,
        .bounds = Rect{0.0f, 0.0f, 200.0f, 48.0f},
        .dpiScale = 1.0f,
        .top = true,
    };
    PaintContext contrastContext(Size{200.0f, 48.0f});
    visual->paintPane(contrastContext, contrastView);
    const std::optional<PaintCommand> divider =
        findSolidShape(contrastContext.finish(), highContrast.color(ColorRole::Outline));
    REQUIRE(divider.has_value());
    CHECK(divider->shape.bounds().x == Catch::Approx(0.0f));
    CHECK(divider->shape.bounds().y == Catch::Approx(47.0f));
    CHECK(divider->shape.bounds().width == Catch::Approx(200.0f));
    CHECK(divider->shape.bounds().height == Catch::Approx(1.0f));
}

TEST_CASE("Everyday number boxes align each spin arrow with its half", "[everyday]") {
    JEWEL_SKIP_UNLESS_EVERYDAY();
    const Theme theme = Theme::light();
    VisualHostProbe host;
    const std::unique_ptr<jewel::style::NumberBoxVisual> box =
        jewel::style::createNumberBoxVisual(host);
    const NumberBoxView view{
        .theme = theme,
        .bounds = Rect{0.0f, 0.0f, 160.0f, 40.0f},
        .dpiScale = 1.0f,
    };
    CHECK(box->trailingInset(view) == Catch::Approx(28.0f));
    CHECK(box->fieldBounds(view) == Rect{0.0f, 0.0f, 132.0f, 40.0f});
    CHECK(box->spinAt(view, Point{146.0f, 10.0f}) == NumberBoxView::kUpSpin);
    CHECK(box->spinAt(view, Point{146.0f, 30.0f}) == NumberBoxView::kDownSpin);

    PaintContext context(Size{160.0f, 40.0f});
    box->paint(context, view);
    const DisplayList list = context.finish();
    std::vector<Rect> arrows;
    for (const PaintCommand& command : list.commands()) {
        if (command.kind == PaintCommandKind::Shape && command.stroked) {
            arrows.push_back(command.shape.bounds());
        }
    }
    REQUIRE(arrows.size() == 2);
    CHECK(arrows[0].x + arrows[0].width * 0.5f == Catch::Approx(146.0f));
    CHECK(arrows[0].y + arrows[0].height * 0.5f == Catch::Approx(10.0f));
    CHECK(arrows[1].x + arrows[1].width * 0.5f == Catch::Approx(146.0f));
    CHECK(arrows[1].y + arrows[1].height * 0.5f == Catch::Approx(30.0f));
}

TEST_CASE("Everyday split buttons center the label inside the main segment", "[everyday]") {
    JEWEL_SKIP_UNLESS_EVERYDAY();
    const Theme theme = Theme::light();
    VisualHostProbe host;
    const std::unique_ptr<jewel::style::SplitButtonVisual> split =
        jewel::style::createSplitButtonVisual(host);
    const SplitButtonView view{
        .theme = theme,
        .text = "Save changes",
        .bounds = Rect{0.0f, 0.0f, 220.0f, 32.0f},
        .dpiScale = 1.0f,
    };
    const Size desired = split->measure(view, Size{1000.0f, 1000.0f});
    const float naturalWidth = desired.width - 2.0f * 12.0f - 28.0f;
    const float mainCenter = (view.bounds.width - 28.0f) * 0.5f;

    PaintContext context(Size{220.0f, 32.0f});
    split->paint(context, view);
    const DisplayList list = context.finish();
    bool found = false;
    for (const PaintCommand& command : list.commands()) {
        if (command.kind != PaintCommandKind::Text) {
            continue;
        }
        found = true;
        CHECK(command.origin.x + naturalWidth * 0.5f == Catch::Approx(mainCenter));
        CHECK(command.origin.x < mainCenter);
    }
    REQUIRE(found);
}

TEST_CASE("Everyday segmented buttons paint their selection before any hover", "[everyday]") {
    JEWEL_SKIP_UNLESS_EVERYDAY();
    const Theme theme = Theme::light();
    VisualHostProbe host;
    const std::unique_ptr<jewel::style::SegmentedButtonVisual> segmented =
        jewel::style::createSegmentedButtonVisual(host);
    const std::vector<std::string> items{"One", "Two", "Three"};
    jewel::style::SegmentedButtonView view{
        .theme = theme,
        .items = items,
        .bounds = Rect{0.0f, 0.0f, 180.0f, 32.0f},
        .selectedIndex = 1,
    };
    PaintContext context(Size{180.0f, 32.0f});
    segmented->paint(context, view);
    const DisplayList list = context.finish();
    const std::optional<PaintCommand> selected =
        findSolidShape(list, theme.color(ColorRole::PrimaryContainer));
    REQUIRE(selected.has_value());
    CHECK(selected->shape.bounds().x >= 60.0f);
    CHECK(selected->shape.bounds().x < 120.0f);
}

TEST_CASE("Everyday check boxes draw an indeterminate dash and a compact check", "[everyday]") {
    JEWEL_SKIP_UNLESS_EVERYDAY();
    const Theme theme = Theme::light();
    VisualHostProbe host;
    const std::unique_ptr<jewel::style::CheckBoxVisual> check =
        jewel::style::createCheckBoxVisual(host);
    jewel::style::CheckBoxView view{theme, Rect{0.0f, 0.0f, 100.0f, 32.0f}};
    view.indeterminate = true;
    check->stateChanged(view);
    const jewel::TextLayout label;
    PaintContext indeterminateContext(Size{100.0f, 32.0f});
    check->paint(indeterminateContext, view, label);
    const DisplayList indeterminateList = indeterminateContext.finish();
    const std::optional<PaintCommand> dash =
        findSolidShape(indeterminateList, theme.color(ColorRole::OnPrimary));
    REQUIRE(dash.has_value());
    CHECK(dash->shape.bounds().width == Catch::Approx(8.0f));
    CHECK(dash->shape.bounds().height == Catch::Approx(2.0f));

    view.indeterminate = false;
    view.checked = true;
    check->stateChanged(view);
    PaintContext checkedContext(Size{100.0f, 32.0f});
    check->paint(checkedContext, view, label);
    const std::optional<Shape> mark = findStrokedPath(checkedContext.finish());
    REQUIRE(mark.has_value());
    const Rect markBounds = mark->bounds();
    CHECK(markBounds.width < 9.0f);
    CHECK(markBounds.height < 7.0f);
    CHECK(markBounds.width > 6.0f);
}

TEST_CASE("Everyday menu items draw separators, headings and row tint", "[everyday]") {
    JEWEL_SKIP_UNLESS_EVERYDAY();
    const Theme theme = Theme::light();
    VisualHostProbe host;
    const std::unique_ptr<jewel::style::MenuItemVisual> item =
        jewel::style::createMenuItemVisual(host);

    const MenuItemView separatorView{
        .theme = theme,
        .bounds = Rect{0.0f, 0.0f, 160.0f, 8.0f},
        .kind = MenuItemKind::Separator,
    };
    CHECK(item->measure(separatorView, Size{300.0f, 300.0f}).height == Catch::Approx(8.0f));
    PaintContext separatorContext(Size{160.0f, 8.0f});
    item->paint(separatorContext, separatorView);
    const std::optional<PaintCommand> line =
        findSolidShape(separatorContext.finish(), theme.color(ColorRole::OutlineVariant));
    REQUIRE(line.has_value());
    CHECK(line->shape.bounds().x == Catch::Approx(8.0f));
    CHECK(line->shape.bounds().width == Catch::Approx(144.0f));
    CHECK(line->shape.bounds().height == Catch::Approx(1.0f));

    const MenuItemView headingView{
        .theme = theme,
        .bounds = Rect{0.0f, 0.0f, 160.0f, 32.0f},
        .kind = MenuItemKind::Heading,
        .label = "Group",
    };
    CHECK(item->measure(headingView, Size{300.0f, 300.0f}).height == Catch::Approx(32.0f));
    PaintContext headingContext(Size{160.0f, 32.0f});
    item->paint(headingContext, headingView);
    CHECK(hasColor(headingContext.finish(), theme.color(ColorRole::OnSurfaceVariant)));

    const MenuItemView selectedView{
        .theme = theme,
        .bounds = Rect{0.0f, 0.0f, 160.0f, 32.0f},
        .kind = MenuItemKind::Item,
        .label = "Selected",
        .selected = true,
    };
    PaintContext selectedContext(Size{160.0f, 32.0f});
    item->paint(selectedContext, selectedView);
    const DisplayList selectedList = selectedContext.finish();
    CHECK(findSolidShape(selectedList, theme.color(ColorRole::PrimaryContainer)).has_value());
    CHECK(hasColor(selectedList, theme.color(ColorRole::OnPrimaryContainer)));

    // 整列存在勾选标记时，未勾选的一行也要留下行首槽，文字不会向左跳。
    MenuItemView uncheckedView{
        .theme = theme,
        .bounds = Rect{0.0f, 0.0f, 160.0f, 32.0f},
        .kind = MenuItemKind::Item,
        .label = "Unchecked",
        .mark = jewel::MenuMark::None,
    };
    uncheckedView.marksPresent = true;
    PaintContext uncheckedContext(Size{160.0f, 32.0f});
    item->paint(uncheckedContext, uncheckedView);
    const DisplayList uncheckedList = uncheckedContext.finish();
    bool checkedTextPosition = false;
    for (const PaintCommand& command : uncheckedList.commands()) {
        if (command.kind == PaintCommandKind::Text) {
            checkedTextPosition = true;
            CHECK(command.origin.x == Catch::Approx(36.0f));
        }
    }
    CHECK(checkedTextPosition);
}

TEST_CASE("Everyday selection controls keep compact boxes, tracks and thumbs", "[everyday]") {
    JEWEL_SKIP_UNLESS_EVERYDAY();
    const Theme theme = Theme::light();
    VisualHostProbe host;

    {
        const std::unique_ptr<jewel::style::CheckBoxVisual> check =
            jewel::style::createCheckBoxVisual(host);
        jewel::style::CheckBoxView view{theme, Rect{0.0f, 0.0f, 100.0f, 32.0f}};
        CHECK(check->leadingWidth(view) == Catch::Approx(30.0f));
        const Size size = check->measure(view, Size{200.0f, 200.0f}, Size{0.0f, 0.0f});
        CHECK(size.width == Catch::Approx(30.0f));
        CHECK(size.height == Catch::Approx(32.0f));
    }

    {
        const std::unique_ptr<jewel::style::ToggleSwitchVisual> toggle =
            jewel::style::createToggleSwitchVisual(host);
        jewel::style::ToggleSwitchView view{theme, Rect{0.0f, 0.0f, 36.0f, 28.0f}};
        const Size size = toggle->measure(view, Size{200.0f, 200.0f});
        CHECK(size.width == Catch::Approx(36.0f));
        CHECK(size.height == Catch::Approx(28.0f));
    }

    {
        const std::unique_ptr<jewel::style::SliderVisual> slider =
            jewel::style::createSliderVisual(host);
        const jewel::style::SliderView view{
            .theme = theme,
            .bounds = Rect{0.0f, 0.0f, 200.0f, 32.0f},
            .dpiScale = 1.0f,
            .progress = 0.5f,
        };
        const jewel::style::SliderGeometry geometry = slider->geometry(view);
        CHECK(geometry.track.x == Catch::Approx(14.0f));
        CHECK(geometry.track.y == Catch::Approx(14.0f));
        CHECK(geometry.track.width == Catch::Approx(172.0f));
        CHECK(geometry.track.height == Catch::Approx(4.0f));
        CHECK(geometry.thumb.width == Catch::Approx(14.0f));
        CHECK(geometry.thumb.height == Catch::Approx(14.0f));
        CHECK(geometry.thumb.x == Catch::Approx(93.0f));
        CHECK(geometry.thumb.y == Catch::Approx(9.0f));
    }
}

TEST_CASE("Everyday rows and overlays reserve the popup shadow bleed", "[everyday]") {
    JEWEL_SKIP_UNLESS_EVERYDAY();
    const Theme theme = Theme::light();
    VisualHostProbe host;

    {
        const std::unique_ptr<jewel::style::TabItemVisual> tab =
            jewel::style::createTabItemVisual(host);
        const jewel::style::TabItemView view{
            .theme = theme,
            .header = "A",
            .bounds = Rect{0.0f, 0.0f, 80.0f, 36.0f},
            .dpiScale = 1.0f,
        };
        const Size size = tab->measure(view, Size{200.0f, 200.0f});
        CHECK(size.height == Catch::Approx(36.0f));
        CHECK(size.width >= Catch::Approx(64.0f));
    }

    {
        const std::unique_ptr<jewel::style::MenuItemVisual> item =
            jewel::style::createMenuItemVisual(host);
        const MenuItemView view{
            .theme = theme,
            .bounds = Rect{0.0f, 0.0f, 120.0f, 32.0f},
            .kind = MenuItemKind::Item,
            .label = "Open",
        };
        const Size size = item->measure(view, Size{300.0f, 300.0f});
        CHECK(size.height == Catch::Approx(32.0f));
    }

    const std::unique_ptr<jewel::style::MenuVisual> menu =
        jewel::style::createMenuVisual(host);
    CHECK(menu->shadowBleed() == Catch::Approx(42.0f));
    const std::unique_ptr<jewel::style::TooltipVisual> tooltip =
        jewel::style::createTooltipVisual(host);
    CHECK(tooltip->shadowBleed() == Catch::Approx(27.0f));
}

TEST_CASE("Everyday dialog uses 24 padding, 8 action gap and a flat translucent scrim",
          "[everyday]") {
    JEWEL_SKIP_UNLESS_EVERYDAY();
    const Theme light = Theme::light();
    const Theme dark = Theme::dark();
    VisualHostProbe host;
    const std::unique_ptr<jewel::style::DialogVisual> dialog =
        jewel::style::createDialogVisual(host);

    const std::vector<DialogAction> actions = {{"Cancel", DialogResult::Cancel},
                                               {"Delete", DialogResult::OK}};
    const DialogView view{
        .theme = light,
        .title = "",
        .message = "",
        .actions = std::span<const DialogAction>(actions),
        .bounds = Rect{0.0f, 0.0f, 480.0f, 360.0f},
        .hovered = DialogView::kNoAction,
        .pressed = DialogView::kNoAction,
        .active = DialogView::kNoAction,
        .dpiScale = 1.0f,
    };
    const Rect card = dialog->cardBounds(view);
    CHECK(card.width == Catch::Approx(280.0f));
    const Rect first = dialog->actionBounds(view, 0);
    const Rect second = dialog->actionBounds(view, 1);
    CHECK(first.height == Catch::Approx(32.0f));
    CHECK(second.height == Catch::Approx(32.0f));
    CHECK(second.x - (first.x + first.width) == Catch::Approx(8.0f));
    CHECK(card.x + card.width - (second.x + second.width) == Catch::Approx(24.0f));

    const auto checkScrim = [&dialog](const DialogView& target, float expectedAlpha) {
        PaintContext context(Size{480.0f, 360.0f});
        dialog->paint(context, target);
        const DisplayList list = context.finish();
        bool blurred = false;
        bool acrylic = false;
        bool scrimFound = false;
        bool radialScrim = false;
        for (const PaintCommand& command : list.commands()) {
            if (command.kind != PaintCommandKind::Shape || command.stroked) {
                continue;
            }
            if (command.brush.asBlur() != nullptr || command.brush.asAcrylic() != nullptr) {
                blurred = command.brush.asBlur() != nullptr;
                acrylic = command.brush.asAcrylic() != nullptr;
                continue;
            }
            if (command.brush.asRadialGradient() != nullptr) {
                radialScrim = true;
                continue;
            }
            if (const jewel::SolidBrush* solid = command.brush.asSolid(); solid != nullptr) {
                const Color color = solid->color;
                if (color.r == 0.0f && color.g == 0.0f && color.b == 0.0f &&
                    color.a == Catch::Approx(expectedAlpha)) {
                    scrimFound = true;
                }
            }
        }
        CHECK_FALSE(blurred);
        CHECK_FALSE(acrylic);
        CHECK(scrimFound);
        CHECK_FALSE(radialScrim);
    };
    checkScrim(view, 0.28f);
    const DialogView darkView{
        .theme = dark,
        .title = "",
        .message = "",
        .actions = std::span<const DialogAction>(actions),
        .bounds = Rect{0.0f, 0.0f, 480.0f, 360.0f},
        .hovered = DialogView::kNoAction,
        .pressed = DialogView::kNoAction,
        .active = DialogView::kNoAction,
        .dpiScale = 1.0f,
    };
    checkScrim(darkView, 0.44f);
}

TEST_CASE("Everyday solid controls stay solid while progress uses gradients", "[everyday]") {
    JEWEL_SKIP_UNLESS_EVERYDAY();
    const Theme theme = Theme::light();
    VisualHostProbe host;

    const auto countLinearGradients = [](const DisplayList& list) {
        int count = 0;
        for (const PaintCommand& command : list.commands()) {
            if (command.kind == PaintCommandKind::Shape && !command.stroked &&
                command.brush.asLinearGradient() != nullptr) {
                ++count;
            }
        }
        return count;
    };

    {
        const std::unique_ptr<jewel::style::ButtonVisual> button =
            jewel::style::createButtonVisual(host);
        jewel::style::ButtonView view{
            .theme = theme,
            .text = "",
            .bounds = Rect{0.0f, 0.0f, 64.0f, 32.0f},
            .contentBounds = Rect{0.0f, 0.0f, 64.0f, 32.0f},
            .dpiScale = 1.0f,
            .variant = "primary",
        };
        PaintContext context(Size{64.0f, 32.0f});
        button->paint(context, view);
        const DisplayList list = context.finish();
        CHECK(findSolidShape(list, theme.color(ColorRole::Primary)).has_value());
        CHECK(countLinearGradients(list) == 0);
    }

    {
        const std::unique_ptr<jewel::style::ListItemVisual> item =
            jewel::style::createListItemVisual(host);
        const jewel::style::ListItemView view{
            .theme = theme,
            .text = "Inbox",
            .bounds = Rect{0.0f, 0.0f, 200.0f, 36.0f},
            .dpiScale = 1.0f,
            .variant = "navigation",
            .selected = true,
        };
        PaintContext context(Size{200.0f, 36.0f});
        item->paint(context, view);
        const DisplayList list = context.finish();
        CHECK(findSolidShape(list, theme.color(ColorRole::PrimaryContainer)).has_value());
        CHECK(countLinearGradients(list) == 0);
    }

    {
        const std::unique_ptr<jewel::style::ProgressBarVisual> bar =
            jewel::style::createProgressBarVisual(host);
        const jewel::style::ProgressBarView view{
            .theme = theme,
            .bounds = Rect{0.0f, 0.0f, 120.0f, 6.0f},
            .dpiScale = 1.0f,
            .progress = 0.5f,
        };
        bar->stateChanged(view);
        PaintContext context(Size{120.0f, 6.0f});
        bar->paint(context, view);
        const DisplayList list = context.finish();
        CHECK(findSolidShape(list, theme.color(ColorRole::OutlineVariant)).has_value());
        bool activeGradient = false;
        for (const PaintCommand& command : list.commands()) {
            if (command.kind != PaintCommandKind::Shape || command.stroked) {
                continue;
            }
            const jewel::LinearGradientBrush* gradient = command.brush.asLinearGradient();
            if (gradient == nullptr || gradient->stops.size() < 2) {
                continue;
            }
            activeGradient = true;
            CHECK(sameColor(gradient->stops.front().color, theme.color(ColorRole::Primary)));
            CHECK_FALSE(
                sameColor(gradient->stops.back().color, gradient->stops.front().color));
        }
        CHECK(activeGradient);

        const Theme highContrast = theme.withContrast(jewel::style::ContrastLevel::High);
        const jewel::style::ProgressBarView contrastView{
            .theme = highContrast,
            .bounds = Rect{0.0f, 0.0f, 120.0f, 6.0f},
            .dpiScale = 1.0f,
            .progress = 0.5f,
        };
        bar->stateChanged(contrastView);
        PaintContext contrastContext(Size{120.0f, 6.0f});
        bar->paint(contrastContext, contrastView);
        const DisplayList contrast = contrastContext.finish();
        CHECK(countLinearGradients(contrast) == 0);
        CHECK(findSolidShape(contrast, highContrast.color(ColorRole::Primary)).has_value());
    }

    {
        const std::unique_ptr<jewel::style::NavigationViewVisual> nav =
            jewel::style::createNavigationViewVisual(host);
        const jewel::style::NavigationViewView view{
            .theme = theme,
            .bounds = Rect{0.0f, 0.0f, 320.0f, 200.0f},
            .dpiScale = 1.0f,
        };
        PaintContext context(Size{320.0f, 200.0f});
        nav->paintBackground(context, view);
        const DisplayList list = context.finish();
        CHECK(findSolidShape(list, theme.color(ColorRole::Surface)).has_value());
        CHECK(countLinearGradients(list) == 0);
        bool radialGlow = false;
        for (const PaintCommand& command : list.commands()) {
            radialGlow = radialGlow || command.brush.asRadialGradient() != nullptr;
        }
        CHECK_FALSE(radialGlow);
    }
}

TEST_CASE("Everyday cards use an acrylic surface with a fine low-contrast border",
          "[everyday]") {
    JEWEL_SKIP_UNLESS_EVERYDAY();
    const Theme theme = Theme::light();
    VisualHostProbe host;

    {
        const std::unique_ptr<jewel::style::CardVisual> card =
            jewel::style::createCardVisual(host);
        const jewel::style::CardView view{
            .theme = theme,
            .bounds = Rect{0.0f, 0.0f, 200.0f, 100.0f},
            .variant = "raised",
        };
        PaintContext context(Size{200.0f, 100.0f});
        card->paint(context, view);
        const DisplayList list = context.finish();
        const jewel::AcrylicBrush* acrylic = nullptr;
        const PaintCommand* border = nullptr;
        int gradients = 0;
        int shadows = 0;
        for (const PaintCommand& command : list.commands()) {
            if (command.kind == PaintCommandKind::Shape && !command.stroked) {
                if (command.brush.asAcrylic() != nullptr) {
                    acrylic = command.brush.asAcrylic();
                }
                if (command.brush.asLinearGradient() != nullptr) {
                    ++gradients;
                }
            }
            if (command.kind == PaintCommandKind::Border) {
                border = &command;
            }
            if (command.kind == PaintCommandKind::Shadow) {
                ++shadows;
            }
        }
        REQUIRE(acrylic != nullptr);
        CHECK(sameColor(acrylic->tint.withAlpha(1.0f),
                        theme.color(ColorRole::SurfaceContainerLowest), 0.002f));
        CHECK(acrylic->tint.a > 0.5f);
        CHECK(acrylic->tint.a < 0.8f);
        CHECK(acrylic->blurRadius > 0.0f);
        CHECK(acrylic->noiseOpacity > 0.0f);
        CHECK(gradients == 0);
        // 浮层只有单层中性冷墨阴影，不叠主色环境光。
        CHECK(shadows == 1);
        REQUIRE(border != nullptr);
        CHECK(border->border.top.width < 1.0f);
        const std::optional<Color> borderColor = border->border.top.brush.flatColor();
        REQUIRE(borderColor.has_value());
        const auto distance = [](const Color& lhs, const Color& rhs) {
            return std::abs(lhs.r - rhs.r) + std::abs(lhs.g - rhs.g) +
                   std::abs(lhs.b - rhs.b);
        };
        CHECK(distance(*borderColor, theme.color(ColorRole::Surface)) <
              distance(*borderColor, theme.color(ColorRole::OutlineVariant)));

        const jewel::style::CardView outlined{
            .theme = theme,
            .bounds = Rect{0.0f, 0.0f, 200.0f, 100.0f},
        };
        PaintContext outlinedContext(Size{200.0f, 100.0f});
        card->paint(outlinedContext, outlined);
        const DisplayList defaultList = outlinedContext.finish();
        bool defaultAcrylic = false;
        bool defaultBorder = false;
        for (const PaintCommand& command : defaultList.commands()) {
            if (command.kind == PaintCommandKind::Shape) {
                defaultAcrylic = defaultAcrylic || command.brush.asAcrylic() != nullptr;
            }
            defaultBorder = defaultBorder || command.kind == PaintCommandKind::Border;
        }
        CHECK(defaultAcrylic);
        CHECK(defaultBorder);

        const jewel::style::CardView contrastView{
            .theme = theme.withContrast(jewel::style::ContrastLevel::High),
            .bounds = Rect{0.0f, 0.0f, 200.0f, 100.0f},
            .variant = "raised",
        };
        PaintContext contrastContext(Size{200.0f, 100.0f});
        card->paint(contrastContext, contrastView);
        const DisplayList contrast = contrastContext.finish();
        for (const PaintCommand& command : contrast.commands()) {
            if (command.kind == PaintCommandKind::Shape && !command.stroked) {
                CHECK(command.brush.asAcrylic() == nullptr);
                CHECK(command.brush.asBlur() == nullptr);
            }
            CHECK(command.kind != PaintCommandKind::Shadow);
        }
    }

    {
        const std::unique_ptr<jewel::style::CardVisual> card =
            jewel::style::createCardVisual(host);
        const jewel::style::CardView interactiveView{
            .theme = theme,
            .bounds = Rect{0.0f, 0.0f, 200.0f, 100.0f},
            .variant = "filled",
            .interactive = true,
            .enabled = true,
            .hovered = true,
            .pressed = true,
            .focused = true,
        };
        card->stateChanged(interactiveView);
        card->pressed(interactiveView, Point{100.0f, 50.0f});
        card->released(interactiveView);
        PaintContext interactiveContext(Size{200.0f, 100.0f});
        card->paint(interactiveContext, interactiveView);
        const DisplayList interactive = interactiveContext.finish();
        CHECK(hasColor(interactive, theme.color(ColorRole::Primary)));
        bool stateLayer = false;
        for (const PaintCommand& command : interactive.commands()) {
            if (command.kind != PaintCommandKind::Shape || command.stroked) {
                continue;
            }
            const jewel::SolidBrush* solid = command.brush.asSolid();
            if (solid != nullptr &&
                sameColor(solid->color.withAlpha(1.0f), theme.color(ColorRole::OnSurface)) &&
                solid->color.a > 0.0f && solid->color.a < 0.3f) {
                stateLayer = true;
            }
        }
        CHECK(stateLayer);
    }

    {
        const std::unique_ptr<jewel::style::MenuVisual> menu =
            jewel::style::createMenuVisual(host);
        const jewel::style::MenuView view{
            .theme = theme,
            .bounds = Rect{0.0f, 0.0f, 220.0f, 160.0f},
            .contentSize = Size{160.0f, 100.0f},
            .dpiScale = 1.0f,
        };
        PaintContext context(Size{220.0f, 160.0f});
        menu->paint(context, view);
        const DisplayList list = context.finish();
        bool acrylic = false;
        bool blurred = false;
        bool translucent = false;
        int shadows = 0;
        for (const PaintCommand& command : list.commands()) {
            if (command.kind == PaintCommandKind::Shape && !command.stroked) {
                acrylic = acrylic || command.brush.asAcrylic() != nullptr;
                blurred = blurred || command.brush.asBlur() != nullptr;
                if (const jewel::SolidBrush* solid = command.brush.asSolid(); solid != nullptr) {
                    if (sameColor(solid->color.withAlpha(1.0f),
                                  theme.color(ColorRole::SurfaceContainerLowest), 0.002f)) {
                        translucent = solid->color.a > 0.90f && solid->color.a < 1.0f;
                    }
                }
            }
            if (command.kind == PaintCommandKind::Shadow) {
                ++shadows;
            }
        }
        CHECK_FALSE(acrylic);
        CHECK_FALSE(blurred);
        CHECK(translucent);
        CHECK(shadows == 1);
    }
}

TEST_CASE("Everyday keyboard focus paints a solid ring without glow", "[everyday]") {
    JEWEL_SKIP_UNLESS_EVERYDAY();
    const Theme theme = Theme::light();
    VisualHostProbe host;
    const std::unique_ptr<jewel::style::ButtonVisual> button =
        jewel::style::createButtonVisual(host);
    jewel::style::ButtonView view{
        .theme = theme,
        .text = "Focus",
        .bounds = Rect{0.0f, 0.0f, 80.0f, 32.0f},
        .contentBounds = Rect{0.0f, 0.0f, 80.0f, 32.0f},
        .dpiScale = 1.0f,
        .focused = true,
    };
    button->stateChanged(view);
    PaintContext context(Size{80.0f, 32.0f});
    button->paint(context, view);
    const DisplayList list = context.finish();
    bool ring = false;
    bool halo = false;
    bool gradientStroke = false;
    for (const PaintCommand& command : list.commands()) {
        if (command.kind != PaintCommandKind::Shape || !command.stroked) {
            continue;
        }
        if (command.stroke.brush.asLinearGradient() != nullptr) {
            gradientStroke = true;
            continue;
        }
        const jewel::SolidBrush* solid = command.stroke.brush.asSolid();
        if (solid == nullptr ||
            !sameColor(solid->color.withAlpha(1.0f), theme.color(ColorRole::Primary), 0.002f)) {
            continue;
        }
        if (solid->color.a == Catch::Approx(1.0f)) {
            ring = true;
        } else if (solid->color.a > 0.0f && solid->color.a < 0.5f) {
            halo = true;
        }
    }
    CHECK(ring);
    CHECK_FALSE(halo);
    CHECK_FALSE(gradientStroke);
}

TEST_CASE("Everyday split view uses tonal panes and a flat translucent scrim", "[everyday]") {
    JEWEL_SKIP_UNLESS_EVERYDAY();
    const Theme theme = Theme::light();
    VisualHostProbe host;
    const std::unique_ptr<jewel::style::SplitViewVisual> split =
        jewel::style::createSplitViewVisual(host);

    {
        const jewel::style::SplitViewView view{
            .theme = theme,
            .bounds = Rect{0.0f, 0.0f, 240.0f, 200.0f},
            .dpiScale = 1.0f,
        };
        PaintContext context(Size{240.0f, 200.0f});
        split->paintPane(context, view);
        const DisplayList list = context.finish();
        CHECK(findSolidShape(list, theme.color(ColorRole::SurfaceContainerLow)).has_value());
        CHECK_FALSE(findSolidShape(list, theme.color(ColorRole::OutlineVariant)).has_value());
        for (const PaintCommand& command : list.commands()) {
            CHECK(command.kind != PaintCommandKind::Shadow);
        }
    }

    {
        const jewel::style::SplitViewView view{
            .theme = theme,
            .bounds = Rect{0.0f, 0.0f, 240.0f, 200.0f},
            .dpiScale = 1.0f,
            .overlay = true,
        };
        PaintContext context(Size{240.0f, 200.0f});
        split->paintPane(context, view);
        const DisplayList list = context.finish();
        CHECK(findSolidShape(list, theme.color(ColorRole::SurfaceContainerLowest)).has_value());
        CHECK_FALSE(findSolidShape(list, theme.color(ColorRole::OutlineVariant)).has_value());
        int shadows = 0;
        for (const PaintCommand& command : list.commands()) {
            if (command.kind == PaintCommandKind::Shadow) {
                ++shadows;
            }
        }
        CHECK(shadows == 1);
    }

    {
        const jewel::style::SplitViewView view{
            .theme = theme,
            .bounds = Rect{0.0f, 0.0f, 600.0f, 400.0f},
            .dpiScale = 1.0f,
            .overlay = true,
            .reveal = 1.0f,
        };
        PaintContext context(Size{600.0f, 400.0f});
        split->paintScrim(context, view);
        const DisplayList list = context.finish();
        bool blur = false;
        bool acrylic = false;
        bool scrim = false;
        for (const PaintCommand& command : list.commands()) {
            if (command.kind != PaintCommandKind::Shape || command.stroked) {
                continue;
            }
            blur = blur || command.brush.asBlur() != nullptr;
            acrylic = acrylic || command.brush.asAcrylic() != nullptr;
            if (const jewel::SolidBrush* solid = command.brush.asSolid(); solid != nullptr) {
                const Color color = solid->color;
                scrim = color.r == 0.0f && color.g == 0.0f && color.b == 0.0f &&
                        color.a == Catch::Approx(0.28f);
            }
        }
        CHECK_FALSE(blur);
        CHECK_FALSE(acrylic);
        CHECK(scrim);

        const Theme highContrast = theme.withContrast(jewel::style::ContrastLevel::High);
        const jewel::style::SplitViewView contrastView{
            .theme = highContrast,
            .bounds = Rect{0.0f, 0.0f, 600.0f, 400.0f},
            .dpiScale = 1.0f,
            .overlay = true,
            .reveal = 1.0f,
        };
        PaintContext contrastContext(Size{600.0f, 400.0f});
        split->paintScrim(contrastContext, contrastView);
        CHECK(findSolidShape(contrastContext.finish(),
                             highContrast.color(ColorRole::Surface))
                  .has_value());
    }
}

TEST_CASE("Everyday scroll bar reserves 12 DIP and keeps a 24 DIP minimum thumb", "[everyday]") {
    JEWEL_SKIP_UNLESS_EVERYDAY();
    const Theme theme = Theme::light();
    VisualHostProbe host;
    const std::unique_ptr<jewel::style::ScrollBarVisual> scroll =
        jewel::style::createScrollBarVisual(host);
    CHECK(scroll->thickness(theme) == Catch::Approx(12.0f));

    const jewel::style::ScrollBarView view{
        .theme = theme,
        .bounds = Rect{0.0f, 0.0f, 12.0f, 200.0f},
        .dpiScale = 1.0f,
        .vertical = true,
        .minimum = 0.0f,
        .maximum = 100.0f,
        .viewportSize = 1.0f,
        .value = 0.0f,
    };
    const jewel::style::ScrollBarGeometry geometry = scroll->geometry(view);
    CHECK(geometry.track.width == Catch::Approx(12.0f));
    CHECK(geometry.thumb.height == Catch::Approx(24.0f));
    CHECK(geometry.thumb.width == Catch::Approx(12.0f));
}
