// MD3 badge (design 05 §7.1.20): small dot / large pill geometry, error palette,
// label trimming and non-intercepting overlay behaviour.

#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/graphics/svg_document.hpp>
#include <jewel/graphics/transform.hpp>
#include <jewel/style/color_role.hpp>
#include <jewel/ui/controls/badge.hpp>
#include <jewel/ui/controls/icon_button.hpp>
#include <jewel/ui/controls/stack.hpp>
#include <jewel/ui/controls/vector_image.hpp>
#include <jewel/ui/element.hpp>
#include <jewel/ui/input.hpp>
#include <jewel/ui/layout.hpp>
#include <jewel/ui/widget.hpp>

#include <catch_amalgamated.hpp>

#include <array>
#include <cmath>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

#include "graphics/shape_desc.hpp"
#include "ui/input_internal.hpp"
#include "ui/reconciler.hpp"
#include "ui/scene_builder.hpp"
#include "support/design_guard.hpp"

using jewel::Badge;
using jewel::BadgeOptions;
using jewel::Color;
using jewel::Column;
using jewel::Dispatcher;
using jewel::Element;
using jewel::HorizontalAlignment;
using jewel::InputRouter;
using jewel::Point;
using jewel::Rect;
using jewel::Ref;
using jewel::Size;
using jewel::Stack;
using jewel::VerticalAlignment;
using jewel::Widget;
using jewel::detail::Reconciler;
using jewel::render::SceneSnapshot;
using jewel::render::ShapeItem;
using jewel::render::ShapePaint;
using jewel::style::ColorRole;
using jewel::style::ShapeScale;

namespace {

jewel::SvgDocument iconDocument() {
    const jewel::Result<jewel::SvgDocument> parsed = jewel::SvgDocument::parse(
        R"svg(<svg viewBox="0 0 24 24"><path d="M11 5h2v6h6v2h-6v6h-2v-6H5v-2h6z" fill="currentColor"/></svg>)svg");
    REQUIRE(parsed.hasValue());
    return parsed.value();
}

Ref<Widget> mountBadge(Element element, Dispatcher& dispatcher, Reconciler& reconciler) {
    Ref<Widget> root = reconciler.mount(
        Column().children({element
                               .withProperty(Widget::HorizontalAlignmentProperty,
                                             HorizontalAlignment::Left)
                               .withProperty(Widget::VerticalAlignmentProperty,
                                             VerticalAlignment::Top)}),
        dispatcher);
    REQUIRE(root);
    jewel::detail::measureWidget(*root, Size{200.0f, 100.0f});
    jewel::detail::arrangeWidget(*root, Rect{0.0f, 0.0f, 200.0f, 100.0f});
    return root;
}

void relayout(Widget& root) {
    jewel::detail::measureWidget(root, Size{200.0f, 100.0f});
    jewel::detail::arrangeWidget(root, Rect{0.0f, 0.0f, 200.0f, 100.0f});
}

Badge* badgeOf(const Ref<Widget>& root) {
    REQUIRE(root != nullptr);
    REQUIRE(root->children().size() == 1);
    return dynamic_cast<Badge*>(root->children().front().get());
}

SceneSnapshot buildScene(Widget& root) {
    jewel::detail::SceneBuildOptions options;
    options.viewport = {200.0f, 100.0f};
    jewel::detail::SceneComposer composer;
    return composer.build(root, options);
}

std::optional<ShapeItem> boxFill(const SceneSnapshot& scene) {
    for (const ShapeItem& item : scene.items) {
        if (item.paint == ShapePaint::Fill &&
            jewel::detail::describeShape(item.shape).kind ==
                jewel::detail::RenderableShapeKind::Box) {
            return item;
        }
    }
    return std::nullopt;
}

std::optional<Color> glyphColor(const SceneSnapshot& scene) {
    for (const jewel::render::GlyphItem& run : scene.glyphs) {
        if (!run.glyphs.empty()) {
            return run.glyphs.front().color;
        }
    }
    return std::nullopt;
}

bool sameColor(const jewel::Brush& brush, const Color& expected, float margin = 0.001f) {
    const std::optional<Color> flat = brush.flatColor();
    return flat.has_value() && std::abs(flat->r - expected.r) < margin &&
           std::abs(flat->g - expected.g) < margin &&
           std::abs(flat->b - expected.b) < margin &&
           std::abs(flat->a - expected.a) < margin;
}

bool sameFlat(const Color& actual, const Color& expected, float margin = 0.001f) {
    return std::abs(actual.r - expected.r) < margin &&
           std::abs(actual.g - expected.g) < margin &&
           std::abs(actual.b - expected.b) < margin &&
           std::abs(actual.a - expected.a) < margin;
}

} // namespace

TEST_CASE("A badge measures small dots and large labels within MD3 bounds", "[badge]") {
    JEWEL_SKIP_UNLESS_MD3();
    Dispatcher dispatcher;
    Reconciler reconciler;

    // 默认构造是小徽标圆点：6×6，不可聚焦、不参与命中。
    {
        Ref<Widget> root = mountBadge(Element(Badge()), dispatcher, reconciler);
        Badge* badge = badgeOf(root);
        REQUIRE(badge != nullptr);
        CHECK(badge->text().empty());
        CHECK(badge->desiredSize().width == Catch::Approx(6.0f));
        CHECK(badge->desiredSize().height == Catch::Approx(6.0f));
        CHECK_FALSE(jewel::detail::InputAccess::isFocusable(*badge));
    }

    // 空字符串与默认相同；非空文字进入大徽标：高 16、最小宽 16。
    {
        Ref<Widget> root = mountBadge(Element(Badge("")), dispatcher, reconciler);
        Badge* badge = badgeOf(root);
        REQUIRE(badge != nullptr);
        CHECK(badge->desiredSize().width == Catch::Approx(6.0f));
        CHECK(badge->desiredSize().height == Catch::Approx(6.0f));
    }
    {
        Ref<Widget> root = mountBadge(Element(Badge("3")), dispatcher, reconciler);
        Badge* badge = badgeOf(root);
        REQUIRE(badge != nullptr);
        CHECK(badge->text() == "3");
        CHECK(badge->desiredSize().width == Catch::Approx(16.0f));
        CHECK(badge->desiredSize().height == Catch::Approx(16.0f));
    }

    // 长文字被最大宽 34 DIP 截住（MD3 最大 4 字符的容宽）。
    {
        Ref<Widget> root = mountBadge(Element(Badge("999999999")), dispatcher, reconciler);
        Badge* badge = badgeOf(root);
        REQUIRE(badge != nullptr);
        CHECK(badge->desiredSize().width == Catch::Approx(34.0f));
        CHECK(badge->desiredSize().height == Catch::Approx(16.0f));
    }

    // 动态改文字：空 / 非空切换会改形态与尺寸。
    {
        Ref<Widget> root = mountBadge(Element(Badge()), dispatcher, reconciler);
        Badge* badge = badgeOf(root);
        REQUIRE(badge != nullptr);
        CHECK(badge->desiredSize().width == Catch::Approx(6.0f));

        badge->text("12");
        relayout(*root);
        CHECK(badge->text() == "12");
        CHECK(badge->desiredSize().height == Catch::Approx(16.0f));
        CHECK(badge->desiredSize().width >= 16.0f);
        CHECK(badge->desiredSize().width <= 34.0f);

        badge->setProperty(Badge::TextProperty, std::string{});
        relayout(*root);
        CHECK(badge->text().empty());
        CHECK(badge->desiredSize().width == Catch::Approx(6.0f));
        CHECK(badge->desiredSize().height == Catch::Approx(6.0f));
    }

    // 声明式属性走 TextProperty，挂载后类型仍是 Badge。
    {
        Ref<Widget> root = mountBadge(
            Element(Badge()).withProperty(Badge::TextProperty, std::string("99+")),
            dispatcher, reconciler);
        Badge* badge = badgeOf(root);
        REQUIRE(badge != nullptr);
        CHECK(badge->text() == "99+");
        CHECK(badge->desiredSize().height == Catch::Approx(16.0f));
        CHECK(badge->desiredSize().width >= 16.0f);
        CHECK(badge->desiredSize().width <= 34.0f);
    }
}

TEST_CASE("A badge paints MD3 error colors, pill shapes and label overrides", "[badge]") {
    JEWEL_SKIP_UNLESS_MD3();
    const jewel::Theme theme = jewel::Theme::light();
    Dispatcher dispatcher;
    Reconciler reconciler;

    const auto build = [&](Element element) {
        Ref<Widget> root = mountBadge(std::move(element), dispatcher, reconciler);
        return buildScene(*root);
    };

    // 小徽标：Error 填充、6×6、3 DIP 全圆角、没有文字。
    {
        const SceneSnapshot scene = build(Element(Badge()));
        const std::optional<ShapeItem> container = boxFill(scene);
        REQUIRE(container.has_value());
        CHECK(sameColor(container->brush, theme.color(ColorRole::Error)));
        const jewel::detail::ShapeDescription description =
            jewel::detail::describeShape(container->shape);
        CHECK(description.localBounds.width == Catch::Approx(6.0f));
        CHECK(description.localBounds.height == Catch::Approx(6.0f));
        CHECK(description.radii.topLeft ==
              Catch::Approx(theme.cornerRadius(ShapeScale::Full, 6.0f)));
        CHECK(scene.glyphs.empty());
    }

    // 大徽标：Error 容器 + OnError LabelSmall 标签、16 DIP 高、8 DIP 全圆角。
    {
        const SceneSnapshot scene = build(Element(Badge("3")));
        const std::optional<ShapeItem> container = boxFill(scene);
        REQUIRE(container.has_value());
        CHECK(sameColor(container->brush, theme.color(ColorRole::Error)));
        const jewel::detail::ShapeDescription description =
            jewel::detail::describeShape(container->shape);
        CHECK(description.localBounds.width == Catch::Approx(16.0f));
        CHECK(description.localBounds.height == Catch::Approx(16.0f));
        CHECK(description.radii.topLeft ==
              Catch::Approx(theme.cornerRadius(ShapeScale::Full, 16.0f)));
        const std::optional<Color> ink = glyphColor(scene);
        REQUIRE(ink.has_value());
        CHECK(sameFlat(*ink, theme.color(ColorRole::OnError)));
        // 一个字符的字形墨迹应落在容器内部。
        for (const jewel::render::GlyphItem& run : scene.glyphs) {
            for (const jewel::render::GlyphQuad& quad : run.glyphs) {
                const Point topLeft =
                    quad.transform.transformPoint(Point{quad.bounds.x, quad.bounds.y});
                const Point bottomRight = quad.transform.transformPoint(
                    Point{quad.bounds.right(), quad.bounds.bottom()});
                CHECK(topLeft.x >= -0.5f);
                CHECK(topLeft.y >= -0.5f);
                CHECK(bottomRight.x <= 16.5f);
                CHECK(bottomRight.y <= 16.5f);
            }
        }
    }

    // 多字符保持 8 DIP 圆角，宽度在 16..34 之间。
    {
        const SceneSnapshot scene = build(Element(Badge("99+")));
        const std::optional<ShapeItem> container = boxFill(scene);
        REQUIRE(container.has_value());
        const jewel::detail::ShapeDescription description =
            jewel::detail::describeShape(container->shape);
        CHECK(description.localBounds.width > 16.0f);
        CHECK(description.localBounds.width <= 34.0f);
        CHECK(description.radii.topLeft ==
              Catch::Approx(theme.cornerRadius(ShapeScale::Full, 16.0f)));
        const std::optional<Color> ink = glyphColor(scene);
        REQUIRE(ink.has_value());
        CHECK(sameFlat(*ink, theme.color(ColorRole::OnError)));
    }

    // 超长文字：容器封顶 34 DIP，仍有字形绘制（按可用宽度省略）。
    {
        const SceneSnapshot scene = build(Element(Badge("999999999")));
        const std::optional<ShapeItem> container = boxFill(scene);
        REQUIRE(container.has_value());
        CHECK(jewel::detail::describeShape(container->shape).localBounds.width ==
              Catch::Approx(34.0f));
        CHECK(glyphColor(scene).has_value());
    }

    // 显式 background / foreground 覆盖令牌。
    {
        const Color background{0.1f, 0.4f, 0.7f, 1.0f};
        const Color foreground{0.95f, 0.9f, 0.2f, 1.0f};
        Badge badge("3");
        badge.background(jewel::SolidBrush{background})
            .foreground(jewel::SolidBrush{foreground});
        const SceneSnapshot scene = build(Element(std::move(badge)));
        const std::optional<ShapeItem> container = boxFill(scene);
        REQUIRE(container.has_value());
        CHECK(sameColor(container->brush, background));
        const std::optional<Color> ink = glyphColor(scene);
        REQUIRE(ink.has_value());
        CHECK(sameFlat(*ink, foreground));
    }
}

TEST_CASE("A standalone badge overlays an icon button without intercepting clicks", "[badge]") {
    JEWEL_SKIP_UNLESS_MD3();
    Dispatcher dispatcher;
    Reconciler reconciler;

    int clicks = 0;
    jewel::IconButton button;
    button.content(Element(jewel::VectorImage(iconDocument())));
    button.onClick([&clicks](const jewel::RoutedEventArgs&) { ++clicks; });

    jewel::Stack stack;
    stack.minWidth(40.0f)
        .maxWidth(40.0f)
        .minHeight(40.0f)
        .maxHeight(40.0f)
        .children({
            Element(std::move(button))
                .withProperty(Widget::HorizontalAlignmentProperty, HorizontalAlignment::Center)
                .withProperty(Widget::VerticalAlignmentProperty, VerticalAlignment::Center),
            Element(Badge("3"))
                .withProperty(Widget::HorizontalAlignmentProperty, HorizontalAlignment::Right)
                .withProperty(Widget::VerticalAlignmentProperty, VerticalAlignment::Top),
        });
    Ref<Widget> root = reconciler.mount(
        Column().children({Element(std::move(stack))
                               .withProperty(Widget::HorizontalAlignmentProperty,
                                             HorizontalAlignment::Left)
                               .withProperty(Widget::VerticalAlignmentProperty,
                                             VerticalAlignment::Top)}),
        dispatcher);
    REQUIRE(root);
    jewel::detail::measureWidget(*root, Size{200.0f, 100.0f});
    jewel::detail::arrangeWidget(*root, Rect{0.0f, 0.0f, 200.0f, 100.0f});
    REQUIRE(root->children().size() == 1);
    REQUIRE(root->children()[0]->children().size() == 2);

    Widget* buttonWidget = root->children()[0]->children()[0].get();
    Widget* badgeWidget = root->children()[0]->children()[1].get();
    auto* iconButton = dynamic_cast<jewel::IconButton*>(buttonWidget);
    auto* badge = dynamic_cast<Badge*>(badgeWidget);
    REQUIRE(iconButton != nullptr);
    REQUIRE(badge != nullptr);

    CHECK(iconButton->layoutBounds().width == Catch::Approx(40.0f));
    CHECK(iconButton->layoutBounds().height == Catch::Approx(40.0f));
    // 16×16 大徽标贴在 40×40 堆叠区的右上角。
    CHECK(badge->layoutBounds().x == Catch::Approx(24.0f));
    CHECK(badge->layoutBounds().y == Catch::Approx(0.0f));
    CHECK(badge->layoutBounds().width == Catch::Approx(16.0f));
    CHECK(badge->layoutBounds().height == Catch::Approx(16.0f));

    // (31, 9) 同时落在徽标与图标按钮的圆形命中区内；徽标不吃事件，点击落到按钮。
    InputRouter router(*root);
    router.pointerDown(Point{31.0f, 9.0f});
    router.pointerUp(Point{31.0f, 9.0f});
    CHECK(clicks == 1);
}

TEST_CASE("A badge decorates a plain widget in attachment order", "[badge]") {
    JEWEL_SKIP_UNLESS_MD3();
    struct Mark {
        static void draw(jewel::PaintContext& context, const Widget&, const float& width) {
            context.drawShape(jewel::rectShape(Rect{0, 0, width, 4}),
                              jewel::SolidBrush{Color::fromHex(0xFF000000)});
        }
    };
    static const jewel::DecorationProperty<float> mark{"Test.Mark", 0.0f, Mark::draw};
    Dispatcher dispatcher;
    Widget anchor(dispatcher);
    relayout(anchor);
    const auto measure = anchor.measureVersion();
    anchor.setProperty(Badge::AnchorProperty, jewel::BadgeAnchor::Center);
    CHECK(buildScene(anchor).items.empty());
    anchor.setProperty(Badge::AttachedTextProperty, std::string{}).setProperty(mark, 12.0f);
    const auto dot = buildScene(anchor);
    REQUIRE(dot.items.size() == 2);
    CHECK(dot.items[0].shape.bounds().width == Catch::Approx(6.0f));
    CHECK(dot.items[1].shape.bounds().width == Catch::Approx(12.0f));
    Badge::detach(anchor);
    REQUIRE(buildScene(anchor).items.size() == 1);
    Badge::attach(anchor, BadgeOptions{.text = "3"});
    const auto label = buildScene(anchor);
    REQUIRE(label.items.size() == 2);
    CHECK(label.items[0].shape.bounds().width == Catch::Approx(12.0f));
    CHECK(label.items[1].shape.bounds().width == Catch::Approx(16.0f));
    CHECK(anchor.measureVersion() == measure);
}

TEST_CASE("A badge attaches through attached properties and paints above the anchor", "[badge]") {
    JEWEL_SKIP_UNLESS_MD3();
    using jewel::detail::RenderableShapeKind;

    const jewel::Theme theme = jewel::Theme::light();
    Dispatcher dispatcher;
    Reconciler reconciler;

    int clicks = 0;
    jewel::IconButton button;
    button.content(Element(jewel::VectorImage(iconDocument())));
    button.onClick([&clicks](const jewel::RoutedEventArgs&) { ++clicks; });

    Ref<Widget> root = mountBadge(
        Badge::attach(Element(std::move(button)), BadgeOptions{.text = "3"}),
        dispatcher, reconciler);
    REQUIRE(root->children().size() == 1);
    // 附着不改锚点控件类型，只写入附加属性。
    auto* anchor = dynamic_cast<jewel::IconButton*>(root->children().front().get());
    REQUIRE(anchor != nullptr);
    const std::optional<BadgeOptions> options = Badge::optionsOf(*anchor);
    REQUIRE(options.has_value());
    CHECK(options->text == "3");
    CHECK(options->anchor == jewel::BadgeAnchor::TopRight);
    CHECK(options->offset.x == Catch::Approx(0.0f));
    CHECK(options->offset.y == Catch::Approx(0.0f));

    // 徽标不占布局空间：锚点保持 40×40。
    CHECK(anchor->desiredSize().width == Catch::Approx(40.0f));
    CHECK(anchor->desiredSize().height == Catch::Approx(40.0f));
    CHECK(anchor->layoutBounds().x == Catch::Approx(0.0f));
    CHECK(anchor->layoutBounds().y == Catch::Approx(0.0f));
    CHECK(anchor->layoutBounds().width == Catch::Approx(40.0f));
    CHECK(anchor->layoutBounds().height == Catch::Approx(40.0f));

    // 徽标在锚点之后绘制（前景层）：中心对准 40×40 锚点的右上角 (40, 0)，
    // 16×16 徽标因此落在 (32, -8)，一半伸出控件边界。
    const auto errorBadge = [&theme](const SceneSnapshot& scene) -> std::optional<ShapeItem> {
        for (const ShapeItem& item : scene.items) {
            if (item.paint == ShapePaint::Fill &&
                jewel::detail::describeShape(item.shape).kind == RenderableShapeKind::Box &&
                sameColor(item.brush, theme.color(ColorRole::Error))) {
                return item;
            }
        }
        return std::nullopt;
    };
    const SceneSnapshot attached = buildScene(*root);
    std::optional<std::size_t> iconIndex;
    std::optional<std::size_t> badgeIndex;
    for (std::size_t index = 0; index < attached.items.size(); ++index) {
        const ShapeItem& item = attached.items[index];
        if (item.paint != ShapePaint::Fill) {
            continue;
        }
        const RenderableShapeKind kind = jewel::detail::describeShape(item.shape).kind;
        if (kind == RenderableShapeKind::Path && !iconIndex.has_value()) {
            iconIndex = index;
        }
        if (kind == RenderableShapeKind::Box &&
            sameColor(item.brush, theme.color(ColorRole::Error))) {
            badgeIndex = index;
        }
    }
    REQUIRE(iconIndex.has_value());
    REQUIRE(badgeIndex.has_value());
    CHECK(*badgeIndex > *iconIndex);
    const std::optional<ShapeItem> badgeItem = errorBadge(attached);
    REQUIRE(badgeItem.has_value());
    const Rect badgeBounds = badgeItem->shape.transformed(badgeItem->transform).bounds();
    CHECK(badgeBounds.x == Catch::Approx(32.0f));
    CHECK(badgeBounds.y == Catch::Approx(-8.0f));
    CHECK(badgeBounds.width == Catch::Approx(16.0f));
    CHECK(badgeBounds.height == Catch::Approx(16.0f));

    // 徽标盖住的区域仍然点得到下面的锚点按钮。
    InputRouter router(*root);
    router.pointerDown(Point{31.0f, 9.0f});
    router.pointerUp(Point{31.0f, 9.0f});
    CHECK(clicks == 1);

    // 改写附加文字：前景层按新文字重录，锚点尺寸不变。
    Badge::attach(*anchor, BadgeOptions{.text = "99+"});
    relayout(*root);
    const std::optional<BadgeOptions> wideOptions = Badge::optionsOf(*anchor);
    REQUIRE(wideOptions.has_value());
    CHECK(wideOptions->text == "99+");
    const std::optional<ShapeItem> wideItem = errorBadge(buildScene(*root));
    REQUIRE(wideItem.has_value());
    CHECK(wideItem->shape.transformed(wideItem->transform).bounds().width > 16.0f);
    Badge::attach(*anchor, BadgeOptions{.text = "3"});
    relayout(*root);

    // 逐项写偏移附加属性：只平移徽标，不改变锚点布局尺寸。
    anchor->setProperty(Badge::OffsetXProperty, -4.0f);
    anchor->setProperty(Badge::OffsetYProperty, 4.0f);
    relayout(*root);
    CHECK(anchor->desiredSize().width == Catch::Approx(40.0f));
    CHECK(anchor->desiredSize().height == Catch::Approx(40.0f));
    const std::optional<BadgeOptions> movedOptions = Badge::optionsOf(*anchor);
    REQUIRE(movedOptions.has_value());
    CHECK(movedOptions->offset.x == Catch::Approx(-4.0f));
    CHECK(movedOptions->offset.y == Catch::Approx(4.0f));
    const std::optional<ShapeItem> movedItem = errorBadge(buildScene(*root));
    REQUIRE(movedItem.has_value());
    const Rect moved = movedItem->shape.transformed(movedItem->transform).bounds();
    CHECK(moved.x == Catch::Approx(28.0f));
    CHECK(moved.y == Catch::Approx(-4.0f));

    router.pointerDown(Point{31.0f, 9.0f});
    router.pointerUp(Point{31.0f, 9.0f});
    CHECK(clicks == 2);

    // detach 移除附加徽标；锚点本身保持原样。
    Badge::detach(*anchor);
    relayout(*root);
    CHECK_FALSE(Badge::optionsOf(*anchor).has_value());
    CHECK_FALSE(errorBadge(buildScene(*root)).has_value());
    CHECK(anchor->desiredSize().width == Catch::Approx(40.0f));
    Badge::attach(*anchor, BadgeOptions{.text = "3"});
    relayout(*root);
    CHECK(errorBadge(buildScene(*root)).has_value());

    // 直接逐项附加空字符串也能得到小徽标圆点：6×6 中心在右上角 (40, 0)，落在 (37, -3)。
    Ref<Widget> dotRoot = mountBadge(
        Element(jewel::IconButton())
            .withProperty(Badge::AttachedTextProperty, std::string{}),
        dispatcher, reconciler);
    REQUIRE(dotRoot->children().size() == 1);
    auto* dotAnchor = dynamic_cast<jewel::IconButton*>(dotRoot->children().front().get());
    REQUIRE(dotAnchor != nullptr);
    const std::optional<BadgeOptions> dotOptions = Badge::optionsOf(*dotAnchor);
    REQUIRE(dotOptions.has_value());
    CHECK(dotOptions->text.empty());
    CHECK(dotOptions->anchor == jewel::BadgeAnchor::TopRight);
    const std::optional<ShapeItem> dotItem = errorBadge(buildScene(*dotRoot));
    REQUIRE(dotItem.has_value());
    const Rect dotBounds = dotItem->shape.transformed(dotItem->transform).bounds();
    CHECK(dotBounds.x == Catch::Approx(37.0f));
    CHECK(dotBounds.y == Catch::Approx(-3.0f));
    CHECK(dotBounds.width == Catch::Approx(6.0f));
    CHECK(dotBounds.height == Catch::Approx(6.0f));

    // 声明式重建去掉附加属性时，协调器清除旧徽标，不会残留。
    Ref<Widget> rebuilt = mountBadge(
        Badge::attach(Element(jewel::Button("Action")), BadgeOptions{.text = "5"}),
        dispatcher, reconciler);
    REQUIRE(rebuilt->children().size() == 1);
    auto* action = dynamic_cast<jewel::Button*>(rebuilt->children().front().get());
    REQUIRE(action != nullptr);
    CHECK(Badge::optionsOf(*action).has_value());
    REQUIRE(errorBadge(buildScene(*rebuilt)).has_value());

    reconciler.reconcile(Column().children({Element(jewel::Button("Action"))}), *rebuilt);
    relayout(*rebuilt);
    auto* rebuiltAction = dynamic_cast<jewel::Button*>(rebuilt->children().front().get());
    REQUIRE(rebuiltAction != nullptr);
    CHECK_FALSE(Badge::optionsOf(*rebuiltAction).has_value());
    CHECK_FALSE(errorBadge(buildScene(*rebuilt)).has_value());
}

TEST_CASE("A badge centers on the selected anchor point", "[badge]") {
    JEWEL_SKIP_UNLESS_MD3();
    using jewel::detail::RenderableShapeKind;

    const jewel::Theme theme = jewel::Theme::light();
    Dispatcher dispatcher;
    Reconciler reconciler;
    const auto badgeBounds = [&](jewel::BadgeAnchor anchor) -> Rect {
        Ref<Widget> root = mountBadge(
            Element(jewel::IconButton())
                .withProperty(Badge::AttachedTextProperty, std::string("3"))
                .withProperty(Badge::AnchorProperty, anchor),
            dispatcher, reconciler);
        REQUIRE(root->children().size() == 1);
        auto* button = dynamic_cast<jewel::IconButton*>(root->children().front().get());
        REQUIRE(button != nullptr);
        CHECK(button->layoutBounds().width == Catch::Approx(40.0f));
        CHECK(button->layoutBounds().height == Catch::Approx(40.0f));
        const std::optional<BadgeOptions> options = Badge::optionsOf(*button);
        REQUIRE(options.has_value());
        CHECK(options->anchor == anchor);
        const SceneSnapshot scene = buildScene(*root);
        for (const ShapeItem& item : scene.items) {
            if (item.paint == ShapePaint::Fill &&
                jewel::detail::describeShape(item.shape).kind == RenderableShapeKind::Box &&
                sameColor(item.brush, theme.color(ColorRole::Error))) {
                return item.shape.transformed(item.transform).bounds();
            }
        }
        return Rect{};
    };

    struct Expectation {
        jewel::BadgeAnchor anchor;
        Point center;
    };
    const std::array<Expectation, 9> expectations{{
        {jewel::BadgeAnchor::TopLeft, Point{0.0f, 0.0f}},
        {jewel::BadgeAnchor::Top, Point{20.0f, 0.0f}},
        {jewel::BadgeAnchor::TopRight, Point{40.0f, 0.0f}},
        {jewel::BadgeAnchor::Left, Point{0.0f, 20.0f}},
        {jewel::BadgeAnchor::Center, Point{20.0f, 20.0f}},
        {jewel::BadgeAnchor::Right, Point{40.0f, 20.0f}},
        {jewel::BadgeAnchor::BottomLeft, Point{0.0f, 40.0f}},
        {jewel::BadgeAnchor::Bottom, Point{20.0f, 40.0f}},
        {jewel::BadgeAnchor::BottomRight, Point{40.0f, 40.0f}},
    }};
    for (const Expectation& expectation : expectations) {
        CAPTURE(static_cast<int>(expectation.anchor));
        const Rect bounds = badgeBounds(expectation.anchor);
        REQUIRE(bounds.width == Catch::Approx(16.0f));
        REQUIRE(bounds.height == Catch::Approx(16.0f));
        CHECK(bounds.x + bounds.width * 0.5f == Catch::Approx(expectation.center.x));
        CHECK(bounds.y + bounds.height * 0.5f == Catch::Approx(expectation.center.y));
    }
}
