// MD3 floating action button (design 05 §7.1.19): geometry, activation, MD3
// palettes/elevation and the shared interaction feedback.

#include <jewel/animation/scheduler.hpp>
#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/gradient_brush.hpp>
#include <jewel/graphics/shadow_style.hpp>
#include <jewel/graphics/svg_document.hpp>
#include <jewel/style/color_role.hpp>
#include <jewel/ui/controls/fab.hpp>
#include <jewel/ui/controls/stack.hpp>
#include <jewel/ui/controls/vector_image.hpp>
#include <jewel/ui/element.hpp>
#include <jewel/ui/input.hpp>
#include <jewel/ui/layout.hpp>
#include <jewel/ui/paint_context.hpp>
#include <jewel/ui/widget.hpp>

#include <catch_amalgamated.hpp>

#include <algorithm>
#include <cmath>
#include <functional>
#include <optional>
#include <utility>
#include <vector>

#include "graphics/shape_desc.hpp"
#include "ui/input_internal.hpp"
#include "ui/reconciler.hpp"
#include "ui/scene_builder.hpp"
#include "support/design_guard.hpp"

using jewel::Color;
using jewel::Column;
using jewel::Dispatcher;
using jewel::Element;
using jewel::Fab;
using jewel::HorizontalAlignment;
using jewel::InputRouter;
using jewel::Point;
using jewel::Rect;
using jewel::Ref;
using jewel::Size;
using jewel::Widget;
using jewel::detail::Reconciler;
using jewel::render::SceneSnapshot;
using jewel::render::ShapeItem;
using jewel::render::ShapePaint;
using jewel::style::ColorRole;
using jewel::style::ElevationLevel;
using jewel::style::FabSize;
using jewel::style::ShapeScale;

namespace {

// 24×24 的加号：`currentColor` 让 FAB 按内容色给它上色。
jewel::SvgDocument iconDocument() {
    const jewel::Result<jewel::SvgDocument> parsed = jewel::SvgDocument::parse(
        R"svg(<svg viewBox="0 0 24 24"><path d="M11 5h2v6h6v2h-6v6h-2v-6H5v-2h6z" fill="currentColor"/></svg>)svg");
    REQUIRE(parsed.hasValue());
    return parsed.value();
}

Element iconElement() {
    return Element(jewel::VectorImage(iconDocument()));
}

Ref<Widget> mountFab(Element element, Dispatcher& dispatcher, Reconciler& reconciler) {
    Ref<Widget> root = reconciler.mount(
        Column().children({element.withProperty(Widget::HorizontalAlignmentProperty,
                                                HorizontalAlignment::Left)}),
        dispatcher);
    REQUIRE(root);
    jewel::detail::measureWidget(*root, Size{400.0f, 200.0f});
    jewel::detail::arrangeWidget(*root, Rect{0.0f, 0.0f, 400.0f, 200.0f});
    return root;
}

Fab* fabOf(const Ref<Widget>& root) {
    REQUIRE(root != nullptr);
    REQUIRE(root->children().size() == 1);
    return dynamic_cast<Fab*>(root->children().front().get());
}

SceneSnapshot buildScene(Widget& root) {
    jewel::detail::SceneBuildOptions options;
    options.viewport = {400.0f, 200.0f};
    jewel::detail::SceneComposer composer;
    return composer.build(root, options);
}

bool sameColor(const jewel::Brush& brush, const Color& expected, float margin = 0.001f) {
    const std::optional<Color> flat = brush.flatColor();
    return flat.has_value() && std::abs(flat->r - expected.r) < margin &&
           std::abs(flat->g - expected.g) < margin &&
           std::abs(flat->b - expected.b) < margin &&
           std::abs(flat->a - expected.a) < margin;
}

std::vector<ShapeItem> fillsOfKind(const SceneSnapshot& scene,
                                   jewel::detail::RenderableShapeKind kind) {
    std::vector<ShapeItem> items;
    for (const ShapeItem& item : scene.items) {
        if (item.paint == ShapePaint::Fill &&
            jewel::detail::describeShape(item.shape).kind == kind) {
            items.push_back(item);
        }
    }
    return items;
}

std::optional<ShapeItem> shadowOf(const SceneSnapshot& scene) {
    for (const ShapeItem& item : scene.items) {
        if (item.paint == ShapePaint::Shadow) {
            return item;
        }
    }
    return std::nullopt;
}

float shadowAlpha(const SceneSnapshot& scene) {
    const std::optional<ShapeItem> item = shadowOf(scene);
    if (!item.has_value()) {
        return 0.0f;
    }
    const std::optional<Color> color = item->brush.flatColor();
    return color.has_value() ? color->a : 0.0f;
}

float layerAlpha(const SceneSnapshot& scene) {
    float alpha = 0.0f;
    for (const ShapeItem& item : scene.items) {
        if (item.paint != ShapePaint::Fill) {
            continue;
        }
        const std::optional<Color> color = item.brush.flatColor();
        if (color.has_value() && color->a < 0.999f) {
            alpha = (std::max)(alpha, color->a);
        }
    }
    return alpha;
}

float rippleAlpha(const SceneSnapshot& scene) {
    float alpha = 0.0f;
    for (const ShapeItem& item : scene.items) {
        if (item.paint != ShapePaint::Fill) {
            continue;
        }
        if (const jewel::RadialGradientBrush* gradient = item.brush.asRadialGradient()) {
            for (const jewel::GradientStop& stop : gradient->stops) {
                alpha = (std::max)(alpha, stop.color.a);
            }
        }
    }
    return alpha;
}

void sendKey(Fab* control, jewel::KeyCode code) {
    jewel::KeyEventArgs args;
    args.action = jewel::KeyAction::Down;
    args.phase = jewel::RoutingPhase::Target;
    args.target = control;
    args.code = code;
    jewel::detail::InputAccess::dispatchKey(*control, args);
}

} // namespace

TEST_CASE("A FAB measures the MD3 sizes and lays out its icon and extended label", "[fab]") {
    JEWEL_SKIP_UNLESS_MD3();
    Dispatcher dispatcher;
    Reconciler reconciler;

    // Small 40×40、Regular 56×56、Large 96×96；图标槽分别居中为 24 / 24 / 36。
    {
        Ref<Widget> root =
            mountFab(Element(Fab(iconElement())).withProperty(Fab::SizeProperty, FabSize::Small),
                     dispatcher, reconciler);
        Fab* fab = fabOf(root);
        REQUIRE(fab != nullptr);
        CHECK(fab->desiredSize().width == Catch::Approx(40.0f));
        CHECK(fab->desiredSize().height == Catch::Approx(40.0f));
        REQUIRE(fab->children().size() == 1);
        const Rect iconBox = fab->children().front()->layoutBounds();
        CHECK(iconBox.x == Catch::Approx(8.0f));
        CHECK(iconBox.y == Catch::Approx(8.0f));
        CHECK(iconBox.width == Catch::Approx(24.0f));
        CHECK(iconBox.height == Catch::Approx(24.0f));
    }
    {
        Ref<Widget> root = mountFab(Element(Fab(iconElement())), dispatcher, reconciler);
        Fab* fab = fabOf(root);
        REQUIRE(fab != nullptr);
        CHECK(fab->size() == FabSize::Regular);
        CHECK(fab->desiredSize().width == Catch::Approx(56.0f));
        CHECK(fab->desiredSize().height == Catch::Approx(56.0f));
        const Rect iconBox = fab->children().front()->layoutBounds();
        CHECK(iconBox.x == Catch::Approx(16.0f));
        CHECK(iconBox.y == Catch::Approx(16.0f));
        CHECK(iconBox.width == Catch::Approx(24.0f));
    }
    {
        Ref<Widget> root =
            mountFab(Element(Fab(iconElement())).withProperty(Fab::SizeProperty, FabSize::Large),
                     dispatcher, reconciler);
        Fab* fab = fabOf(root);
        REQUIRE(fab != nullptr);
        CHECK(fab->desiredSize().width == Catch::Approx(96.0f));
        CHECK(fab->desiredSize().height == Catch::Approx(96.0f));
        // Large 的图标槽是 36 DIP：24 DIP 的矢量图填满槽位后等比放大。
        const Rect iconBox = fab->children().front()->layoutBounds();
        CHECK(iconBox.x == Catch::Approx(30.0f));
        CHECK(iconBox.y == Catch::Approx(30.0f));
        CHECK(iconBox.width == Catch::Approx(36.0f));
        CHECK(iconBox.height == Catch::Approx(36.0f));
    }

    // 扩展形态：高 56、最小宽 80、图标槽 24；长标签按内容加宽。
    {
        Ref<Widget> root =
            mountFab(Element(Fab(iconElement(), "Compose a message")), dispatcher, reconciler);
        Fab* fab = fabOf(root);
        REQUIRE(fab != nullptr);
        CHECK(fab->desiredSize().height == Catch::Approx(56.0f));
        CHECK(fab->desiredSize().width > 80.0f);
        const Rect iconBox = fab->children().front()->layoutBounds();
        CHECK(iconBox.x == Catch::Approx(16.0f));
        CHECK(iconBox.y == Catch::Approx(16.0f));
        CHECK(iconBox.width == Catch::Approx(24.0f));
        CHECK(iconBox.height == Catch::Approx(24.0f));
    }
    {
        Ref<Widget> root =
            mountFab(Element(Fab(iconElement())).withProperty(Fab::SizeProperty, FabSize::Extended),
                     dispatcher, reconciler);
        Fab* fab = fabOf(root);
        REQUIRE(fab != nullptr);
        CHECK(fab->desiredSize().width == Catch::Approx(80.0f));
        CHECK(fab->desiredSize().height == Catch::Approx(56.0f));
    }
    {
        // 标签非空时即使尺寸写成 Small 也按扩展形态排版。
        Fab fab(iconElement());
        fab.size(FabSize::Small).label("A");
        CHECK(fab.label() == "A");
        Ref<Widget> root = mountFab(Element(std::move(fab)), dispatcher, reconciler);
        Fab* mounted = fabOf(root);
        REQUIRE(mounted != nullptr);
        CHECK(mounted->size() == FabSize::Small);
        CHECK(mounted->desiredSize().height == Catch::Approx(56.0f));
        CHECK(mounted->desiredSize().width >= 80.0f);
    }
    {
        // 不带图标的扩展 FAB 仍是最小宽 80、高 56，并且没有图标子节点。
        Ref<Widget> root = mountFab(Element(Fab("Reroute")), dispatcher, reconciler);
        Fab* fab = fabOf(root);
        REQUIRE(fab != nullptr);
        CHECK(fab->children().empty());
        CHECK(fab->label() == "Reroute");
        CHECK(fab->desiredSize().width >= 80.0f);
        CHECK(fab->desiredSize().height == Catch::Approx(56.0f));
    }

    // 动态改标签：从方形 FAB 变成扩展形态并重新测量。
    {
        Ref<Widget> root = mountFab(Element(Fab(iconElement())), dispatcher, reconciler);
        Fab* fab = fabOf(root);
        REQUIRE(fab != nullptr);
        CHECK(fab->desiredSize().width == Catch::Approx(56.0f));
        fab->label("Save");
        jewel::detail::measureWidget(*root, Size{400.0f, 200.0f});
        jewel::detail::arrangeWidget(*root, Rect{0.0f, 0.0f, 400.0f, 200.0f});
        CHECK(fab->desiredSize().height == Catch::Approx(56.0f));
        CHECK(fab->desiredSize().width >= 80.0f);
        CHECK(fab->label() == "Save");
    }
}

TEST_CASE("A FAB clicks, focuses and runs commands like a button", "[fab]") {
    JEWEL_SKIP_UNLESS_MD3();
    Dispatcher dispatcher;
    Reconciler reconciler;

    int clicks = 0;
    Fab fab(iconElement());
    fab.onClick([&clicks](const jewel::RoutedEventArgs&) { ++clicks; });
    Ref<Widget> root = mountFab(Element(std::move(fab)), dispatcher, reconciler);
    Fab* control = fabOf(root);
    REQUIRE(control != nullptr);

    InputRouter router(*root);
    const Rect box = control->layoutBounds();
    const Point center{box.x + box.width * 0.5f, box.y + box.height * 0.5f};

    router.pointerDown(center);
    router.pointerUp(center);
    CHECK(clicks == 1);

    REQUIRE(router.focus().focus(*control));
    sendKey(control, jewel::KeyCode::Space);
    CHECK(clicks == 2);
    CHECK(control->isFocused());
    sendKey(control, jewel::KeyCode::Enter);
    CHECK(clicks == 3);
    CHECK(control->isFocused());

    // 禁用后指针与键盘都不再响应，也不再是焦点停靠点。
    control->enabled(false);
    router.pointerMove(center);
    router.pointerDown(center);
    router.pointerUp(center);
    sendKey(control, jewel::KeyCode::Space);
    sendKey(control, jewel::KeyCode::Enter);
    CHECK(clicks == 3);
    CHECK_FALSE(jewel::detail::InputAccess::isFocusable(*control));

    // 声明式：属性、工厂类型与命令都穿过元素快照。
    int commands = 0;
    Ref<Widget> declared = mountFab(
        Element(Fab(iconElement()))
            .withProperty(Fab::SizeProperty, FabSize::Large)
            .withProperty(Fab::VariantProperty, std::string("secondary"))
            .withCommand([&commands] { ++commands; }),
        dispatcher, reconciler);
    Fab* large = fabOf(declared);
    REQUIRE(large != nullptr);
    CHECK(large->size() == FabSize::Large);
    CHECK(large->variant() == "secondary");

    InputRouter declaredRouter(*declared);
    const Rect declaredBox = large->layoutBounds();
    const Point declaredCenter{declaredBox.x + declaredBox.width * 0.5f,
                               declaredBox.y + declaredBox.height * 0.5f};
    declaredRouter.pointerDown(declaredCenter);
    declaredRouter.pointerUp(declaredCenter);
    CHECK(commands == 1);

    // 标签走 Button::TextProperty：声明式写入后同样被识别为扩展 FAB。
    Ref<Widget> labelled = mountFab(
        Element(Fab(iconElement())).withProperty(Fab::TextProperty, std::string("新建")),
        dispatcher, reconciler);
    Fab* labelledFab = fabOf(labelled);
    REQUIRE(labelledFab != nullptr);
    CHECK(labelledFab->label() == "新建");
    CHECK(labelledFab->desiredSize().height == Catch::Approx(56.0f));
    CHECK(labelledFab->desiredSize().width >= 80.0f);
}

TEST_CASE("A FAB paints the MD3 variants, shape, elevation, label and disabled state",
          "[fab]") {
    JEWEL_SKIP_UNLESS_MD3();
    using jewel::detail::RenderableShapeKind;

    const jewel::Theme theme = jewel::Theme::light();
    Dispatcher dispatcher;
    Reconciler reconciler;

    const auto build = [&](Fab&& fab) {
        Ref<Widget> root = mountFab(Element(std::move(fab)), dispatcher, reconciler);
        return buildScene(*root);
    };
    const auto containerOf = [](const SceneSnapshot& scene) {
        const std::vector<ShapeItem> containers =
            fillsOfKind(scene, RenderableShapeKind::Box);
        REQUIRE(containers.size() == 1);
        return containers.front();
    };
    const auto iconOf = [](const SceneSnapshot& scene) {
        const std::vector<ShapeItem> icons = fillsOfKind(scene, RenderableShapeKind::Path);
        REQUIRE(icons.size() == 1);
        return icons.front();
    };
    const auto glyphColor = [](const SceneSnapshot& scene) -> std::optional<Color> {
        for (const jewel::render::GlyphItem& run : scene.glyphs) {
            if (!run.glyphs.empty()) {
                return run.glyphs.front().color;
            }
        }
        return std::nullopt;
    };

    // 默认（primary）：PrimaryContainer + OnPrimaryContainer，Level3 阴影。
    {
        const SceneSnapshot scene = build(Fab(iconElement()));
        const ShapeItem container = containerOf(scene);
        CHECK(sameColor(container.brush, theme.color(ColorRole::PrimaryContainer)));
        CHECK(sameColor(iconOf(scene).brush, theme.color(ColorRole::OnPrimaryContainer)));
        CHECK(shadowOf(scene).has_value());
        const jewel::ShadowStyle level3 = theme.elevation(ElevationLevel::Level3).toShadow();
        CHECK(shadowAlpha(scene) == Catch::Approx(level3.color.a).margin(0.02f));
        CHECK(jewel::detail::describeShape(container.shape).radii.topLeft ==
              Catch::Approx(theme.cornerRadius(ShapeScale::Large)));
        CHECK(scene.glyphs.empty());
    }

    // 四种配色变体。
    {
        Fab secondary(iconElement());
        secondary.variant("secondary");
        const SceneSnapshot scene = build(std::move(secondary));
        CHECK(sameColor(containerOf(scene).brush, theme.color(ColorRole::SecondaryContainer)));
        CHECK(sameColor(iconOf(scene).brush, theme.color(ColorRole::OnSecondaryContainer)));
    }
    {
        Fab tertiary(iconElement());
        tertiary.variant("tertiary");
        const SceneSnapshot scene = build(std::move(tertiary));
        CHECK(sameColor(containerOf(scene).brush, theme.color(ColorRole::TertiaryContainer)));
        CHECK(sameColor(iconOf(scene).brush, theme.color(ColorRole::OnTertiaryContainer)));
    }
    {
        Fab surface(iconElement());
        surface.variant("surface");
        const SceneSnapshot scene = build(std::move(surface));
        CHECK(sameColor(containerOf(scene).brush, theme.color(ColorRole::SurfaceContainerHigh)));
        CHECK(sameColor(iconOf(scene).brush, theme.color(ColorRole::Primary)));
    }
    {
        Fab unknown(iconElement());
        unknown.variant("no-such-variant");
        const SceneSnapshot scene = build(std::move(unknown));
        CHECK(sameColor(containerOf(scene).brush, theme.color(ColorRole::PrimaryContainer)));
    }

    // 形状：Small Medium 12、Regular Large 16、Large ExtraLarge 28、Extended Large 16。
    {
        Fab small(iconElement());
        small.size(FabSize::Small);
        const SceneSnapshot scene = build(std::move(small));
        CHECK(jewel::detail::describeShape(containerOf(scene).shape).radii.topLeft ==
              Catch::Approx(theme.cornerRadius(ShapeScale::Medium)));
    }
    {
        Fab large(iconElement());
        large.size(FabSize::Large);
        const SceneSnapshot scene = build(std::move(large));
        CHECK(jewel::detail::describeShape(containerOf(scene).shape).radii.topLeft ==
              Catch::Approx(theme.cornerRadius(ShapeScale::ExtraLarge)));
    }
    {
        // 扩展 FAB：16 DIP 圆角，标签按 LabelLarge 以内容色绘制。
        const SceneSnapshot scene = build(Fab(iconElement(), "Compose"));
        const ShapeItem container = containerOf(scene);
        CHECK(jewel::detail::describeShape(container.shape).radii.topLeft ==
              Catch::Approx(theme.cornerRadius(ShapeScale::Large)));
        const std::optional<Color> ink = glyphColor(scene);
        REQUIRE(ink.has_value());
        const Color expected = theme.color(ColorRole::OnPrimaryContainer);
        CHECK(std::abs(ink->r - expected.r) < 0.01f);
        CHECK(std::abs(ink->g - expected.g) < 0.01f);
        CHECK(std::abs(ink->b - expected.b) < 0.01f);
    }

    // 禁用：容器 on-surface 12%、图标 38%、无阴影，也不画焦点环与状态层。
    {
        Fab disabled(iconElement(), "Compose");
        disabled.enabled(false);
        const SceneSnapshot scene = build(std::move(disabled));
        const ShapeItem container = containerOf(scene);
        const std::optional<Color> fill = container.brush.flatColor();
        REQUIRE(fill.has_value());
        CHECK(std::abs(fill->a - 0.12f) < 0.01f);
        const std::optional<Color> ink = iconOf(scene).brush.flatColor();
        REQUIRE(ink.has_value());
        CHECK(std::abs(ink->a - 0.38f) < 0.01f);
        const std::optional<Color> labelInk = glyphColor(scene);
        REQUIRE(labelInk.has_value());
        CHECK(std::abs(labelInk->a - 0.38f) < 0.01f);
        CHECK_FALSE(shadowOf(scene).has_value());
    }
}

TEST_CASE("A FAB shares the MD3 hover layer, ripple, hover elevation and focus ring",
          "[fab]") {
    JEWEL_SKIP_UNLESS_MD3();
    const jewel::Theme theme = jewel::Theme::light();
    Dispatcher dispatcher;
    Reconciler reconciler;

    const auto build =
        [&](const std::function<void(InputRouter&, Widget*, Point)>& interact) {
            Ref<Widget> root = mountFab(Element(Fab(iconElement())), dispatcher, reconciler);
            Fab* fab = fabOf(root);
            REQUIRE(fab != nullptr);
            Widget* widget = fab;
            const Rect box = fab->layoutBounds();
            const Point center{box.x + box.width * 0.5f, box.y + box.height * 0.5f};
            InputRouter router(*root);
            if (interact) {
                interact(router, widget, center);
            }
            return buildScene(*root);
        };

    const jewel::ShadowStyle level3 = theme.elevation(ElevationLevel::Level3).toShadow();
    const jewel::ShadowStyle level4 = theme.elevation(ElevationLevel::Level4).toShadow();

    const auto hoverWithCenter = [](InputRouter& router, Widget*, Point center) {
        router.pointerMove(center);
    };
    const auto pressWithCenter = [](InputRouter& router, Widget*, Point center) {
        router.pointerMove(center);
        router.pointerDown(center);
    };
    const auto focusControl = [](InputRouter& router, Widget* widget, Point) {
        REQUIRE(router.focus().focus(*widget));
    };

    // 静止：只有 Level3 阴影，没有半透明状态层。
    const SceneSnapshot rest = build({});
    CHECK(shadowAlpha(rest) == Catch::Approx(level3.color.a).margin(0.02f));
    CHECK(layerAlpha(rest) == Catch::Approx(0.0f).margin(0.001f));

    // 悬停：8% 状态层 + 阴影升到 Level4。
    const SceneSnapshot hover = build(hoverWithCenter);
    CHECK(layerAlpha(hover) == Catch::Approx(0.08f).margin(0.001f));
    CHECK(shadowAlpha(hover) == Catch::Approx(level4.color.a).margin(0.02f));

    // 按下：从按点长出 12% 水波纹，阴影回落到 Level3。
    const SceneSnapshot press = build(pressWithCenter);
    CHECK(rippleAlpha(press) == Catch::Approx(0.12f).margin(0.001f));
    CHECK(shadowAlpha(press) == Catch::Approx(level3.color.a).margin(0.02f));

    // 键盘焦点：沿容器轮廓外扩 3.5 DIP 的 3 DIP 焦点环。
    const SceneSnapshot focused = build(focusControl);
    bool hasRing = false;
    for (const ShapeItem& item : focused.items) {
        if (item.paint == ShapePaint::Stroke) {
            hasRing = true;
            CHECK(item.stroke.offset == Catch::Approx(3.5f));
            CHECK(item.stroke.width == Catch::Approx(3.0f));
        }
    }
    CHECK(hasRing);
}
