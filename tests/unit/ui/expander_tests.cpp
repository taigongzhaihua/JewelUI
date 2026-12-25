// Expander（设计 05 §7.1.25）：标题与内容布局、展开方向、指针/键盘交互、动画、
// 元素绑定与回调载荷，以及 MD3 容器/箭头/状态层渲染。

#include <catch_amalgamated.hpp>

#include <jewel/animation/scheduler.hpp>
#include <jewel/core/binding.hpp>
#include <jewel/core/property.hpp>
#include <jewel/graphics/box_shape.hpp>
#include <jewel/ui/properties.hpp>
#include <render/api/scene.hpp>
#include <jewel/style/theme.hpp>
#include <jewel/ui/command.hpp>
#include <jewel/ui/controls/button.hpp>
#include <jewel/ui/controls/expander.hpp>
#include <jewel/ui/controls/stack.hpp>
#include <jewel/ui/controls/text_block.hpp>
#include <jewel/ui/element.hpp>
#include <jewel/ui/input.hpp>
#include <jewel/ui/widget.hpp>

#include <chrono>
#include <cmath>
#include <optional>
#include <string>
#include <vector>

#include "ui/input_internal.hpp"
#include "ui/reconciler.hpp"
#include "ui/scene_builder.hpp"
#include "ui/widget_factory.hpp"
#include "support/design_guard.hpp"

using jewel::Button;
using jewel::Color;
using jewel::Column;
using jewel::Command;
using jewel::Dispatcher;
using jewel::Element;
using jewel::Expander;
using jewel::ExpanderExpandDirection;
using jewel::InputRouter;
using jewel::KeyCode;
using jewel::Modifier;
using jewel::Point;
using jewel::Property;
using jewel::Rect;
using jewel::Ref;
using jewel::Size;
using jewel::TextBlock;
using jewel::Widget;
using jewel::detail::Reconciler;
using jewel::style::ColorRole;

namespace {

void relayout(Widget& root, Size size) {
    jewel::detail::measureWidget(root, size);
    jewel::detail::arrangeWidget(root, Rect{0.0f, 0.0f, size.width, size.height});
}

Widget* findByKey(Widget& widget, std::string_view key) {
    if (widget.key() == key) {
        return &widget;
    }
    for (const Ref<Widget>& child : widget.children()) {
        if (child == nullptr) {
            continue;
        }
        if (Widget* found = findByKey(*child, key); found != nullptr) {
            return found;
        }
    }
    return nullptr;
}

Element columnWith(Element child, std::string_view key) {
    return Element(Column().children({std::move(child) | jewel::properties::Key << std::string(key)}));
}

bool approx(float lhs, float rhs, float tolerance = 0.6f) {
    return std::abs(lhs - rhs) <= tolerance;
}

bool approxRect(const Rect& lhs, const Rect& rhs, float tolerance = 0.6f) {
    return approx(lhs.x, rhs.x, tolerance) && approx(lhs.y, rhs.y, tolerance) &&
           approx(lhs.width, rhs.width, tolerance) &&
           approx(lhs.height, rhs.height, tolerance);
}

bool approxColor(const Color& lhs, const Color& rhs, float tolerance = 0.002f) {
    return std::abs(lhs.r - rhs.r) <= tolerance && std::abs(lhs.g - rhs.g) <= tolerance &&
           std::abs(lhs.b - rhs.b) <= tolerance && std::abs(lhs.a - rhs.a) <= tolerance;
}

jewel::render::SceneSnapshot buildScene(Widget& root, Size viewport) {
    jewel::detail::SceneBuildOptions options;
    options.viewport = {viewport.width, viewport.height};
    jewel::detail::SceneComposer composer;
    return composer.build(root, options);
}

std::optional<jewel::render::ShapeItem> findFill(const jewel::render::SceneSnapshot& scene,
                                                 const Rect& bounds, const Color& color) {
    for (const jewel::render::ShapeItem& item : scene.items) {
        // 与边框合并后的纯色底填充改由 Border 条目携带，仍按填充条目检查。
        const bool fill = item.paint == jewel::render::ShapePaint::Fill ||
                          (item.paint == jewel::render::ShapePaint::Border &&
                           item.brush.asSolid() != nullptr);
        if (!fill) {
            continue;
        }
        if (!approxRect(item.shape.transformed(item.transform).bounds(), bounds)) {
            continue;
        }
        const std::optional<Color> flat = item.brush.flatColor();
        if (flat.has_value() && approxColor(*flat, color)) {
            return item;
        }
    }
    return std::nullopt;
}

bool hasBorder(const jewel::render::SceneSnapshot& scene, const Rect& bounds) {
    for (const jewel::render::ShapeItem& item : scene.items) {
        if (item.paint != jewel::render::ShapePaint::Border) {
            continue;
        }
        if (approxRect(item.shape.transformed(item.transform).bounds(), bounds)) {
            return true;
        }
    }
    return false;
}

std::optional<Color> glyphColor(const jewel::render::SceneSnapshot& scene) {
    for (const jewel::render::GlyphItem& run : scene.glyphs) {
        if (!run.glyphs.empty()) {
            return run.glyphs.front().color;
        }
    }
    return std::nullopt;
}

jewel::anim::AnimationScheduler* gExpanderScheduler = nullptr;

class ClockedExpander final : public Expander {
public:
    ClockedExpander() = default;
    explicit ClockedExpander(Dispatcher& dispatcher) : Expander(dispatcher) {}
    explicit ClockedExpander(std::string header) : Expander(std::move(header)) {}

    static jewel::TypeId typeTag() noexcept { return typeIdOf<ClockedExpander>(); }
    jewel::TypeId typeId() const noexcept override { return typeTag(); }

    jewel::anim::AnimationScheduler* animationScheduler() override { return gExpanderScheduler; }
};

void registerClockedExpander() {
    static const bool registered = [] {
        jewel::detail::defaultWidgetRegistry().add<ClockedExpander>(
            ClockedExpander::typeTag(), "ClockedExpander");
        return true;
    }();
    (void)registered;
}

} // namespace

TEST_CASE("Expander measures and arranges its header and content in both directions",
          "[expander]") {
    JEWEL_SKIP_UNLESS_MD3();
    Dispatcher dispatcher;
    Reconciler reconciler;
    Expander expander("高级设置", TextBlock("内容") | jewel::properties::Key << "body");
    Ref<Widget> root = reconciler.mount(
        Column().children({std::move(expander) | jewel::properties::Key << "expander"}), dispatcher);
    REQUIRE(root);
    auto* view = dynamic_cast<Expander*>(findByKey(*root, "expander"));
    REQUIRE(view != nullptr);
    const Size size{320.0f, 400.0f};
    relayout(*root, size);

    CHECK_FALSE(view->isExpanded());
    CHECK(view->header() == "高级设置");
    CHECK(view->expandDirection() == ExpanderExpandDirection::Down);
    CHECK(view->layoutBounds().width == Catch::Approx(320.0f));
    CHECK(view->layoutBounds().height == Catch::Approx(56.0f));
    CHECK(view->desiredSize().height == Catch::Approx(56.0f));
    CHECK(findByKey(*root, "body") == nullptr);

    view->isExpanded(true);
    CHECK(view->isExpanded());
    relayout(*root, size);
    Widget* body = findByKey(*root, "body");
    REQUIRE(body != nullptr);
    const float bodyHeight = body->desiredSize().height;
    REQUIRE(bodyHeight > 0.0f);
    const float expandedHeight = 56.0f + 16.0f + bodyHeight + 16.0f;
    CHECK(view->desiredSize().height == Catch::Approx(expandedHeight));
    CHECK(view->layoutBounds().height == Catch::Approx(expandedHeight));
    const Rect bodyRect = body->boundsInRoot();
    CHECK(bodyRect.x == Catch::Approx(16.0f));
    CHECK(bodyRect.y == Catch::Approx(72.0f));
    CHECK(bodyRect.width == Catch::Approx(288.0f));
    CHECK(bodyRect.height == Catch::Approx(bodyHeight));

    view->expandDirection(ExpanderExpandDirection::Up);
    relayout(*root, size);
    CHECK(view->layoutBounds().height == Catch::Approx(expandedHeight));
    const Rect upBodyRect = body->boundsInRoot();
    CHECK(upBodyRect.x == Catch::Approx(16.0f));
    CHECK(upBodyRect.y == Catch::Approx(16.0f));
    CHECK(view->layoutBounds().height - (upBodyRect.y + upBodyRect.height) ==
          Catch::Approx(72.0f));

    // 收起只折叠内容宿主，不卸载内容；再次展开仍是同一个控件。
    view->isExpanded(false);
    relayout(*root, size);
    CHECK(view->layoutBounds().height == Catch::Approx(56.0f));
    CHECK(findByKey(*root, "body") == body);
    view->expandDirection(ExpanderExpandDirection::Down).isExpanded(true);
    relayout(*root, size);
    CHECK(findByKey(*root, "body") == body);

    // 替换内容会释放旧槽并挂载新内容。
    view->content(TextBlock("新内容") | jewel::properties::Key << "replacement");
    relayout(*root, size);
    CHECK(findByKey(*root, "body") == nullptr);
    CHECK(findByKey(*root, "replacement") != nullptr);
}

TEST_CASE("Expander paints and routes input through one padded template surface", "[expander]") {
    JEWEL_SKIP_UNLESS_MD3();
    Dispatcher dispatcher;
    Reconciler reconciler;
    Expander prototype("Header", Button("Action") | jewel::properties::Key << "action");
    prototype.padding(jewel::Thickness::all(8.0f));
    Ref<Widget> root = reconciler.mount(columnWith(Element(prototype), "expander"), dispatcher);
    REQUIRE(root);
    auto* view = dynamic_cast<Expander*>(findByKey(*root, "expander"));
    REQUIRE(view != nullptr);
    const Size size{320.0f, 400.0f};
    relayout(*root, size);

    Widget* surface = view->part<Widget>("PART_Surface");
    Widget* host = view->part<Widget>("PART_ContentHost");
    REQUIRE(surface != nullptr);
    REQUIRE(host != nullptr);
    CHECK(surface->parent() == view);
    CHECK(host->parent() == surface);
    const Rect bounds{8.0f, 8.0f, 304.0f, 56.0f};
    CHECK(approxRect(surface->boundsInRoot(), bounds));
    CHECK(findFill(buildScene(*root, size), bounds,
                   view->theme().color(ColorRole::SurfaceContainerLow)).has_value());

    InputRouter router(*root);
    router.pointerDown(Point{120.0f, 36.0f});
    router.pointerUp(Point{120.0f, 36.0f});
    REQUIRE(view->isExpanded());
    relayout(*root, size);
    Widget* action = findByKey(*root, "action");
    REQUIRE(action != nullptr);
    CHECK(action->boundsInRoot().x == Catch::Approx(24.0f));
    CHECK(action->boundsInRoot().y == Catch::Approx(80.0f));
}

TEST_CASE("Expander rejects templates that omit its internal hosts", "[expander]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    Expander prototype("Header", TextBlock("content") | jewel::properties::Key << "body");
    prototype.isExpanded(true);
    prototype.templateOverride(jewel::ControlTemplate(Element(Column())));
    Ref<Widget> root = reconciler.mount(Element(prototype), dispatcher);
    REQUIRE(root);
    auto* view = dynamic_cast<Expander*>(root.get());
    REQUIRE(view != nullptr);
    relayout(*view, Size{320.0f, 400.0f});
    Widget* body = findByKey(*view, "body");
    REQUIRE(body != nullptr);
    view->templateOverride(jewel::ControlTemplate(Element(TextBlock("invalid"))));
    relayout(*view, Size{320.0f, 400.0f});
    CHECK(findByKey(*view, "body") == body);
    CHECK(view->isExpanded());
}

TEST_CASE("Expander toggles from the header and keeps content input separate", "[expander]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    std::vector<bool> events;
    int innerClicks = 0;
    Expander expander(
        "设置",
        Button("内部按钮") | jewel::properties::Key << "innerButton" | jewel::properties::OnCommand << [&innerClicks] {
            ++innerClicks;
        });
    expander.onExpandedChanged([&events](bool expanded) { events.push_back(expanded); });
    Ref<Widget> root = reconciler.mount(
        Column().children({std::move(expander) | jewel::properties::Key << "expander"}), dispatcher);
    REQUIRE(root);
    auto* view = dynamic_cast<Expander*>(findByKey(*root, "expander"));
    REQUIRE(view != nullptr);
    const Size size{320.0f, 400.0f};
    relayout(*root, size);
    InputRouter router(*root);

    const Point headerPoint{120.0f, 28.0f};
    router.pointerMove(headerPoint);
    router.pointerDown(headerPoint);
    router.pointerUp(headerPoint);
    CHECK(view->isExpanded());
    REQUIRE(events.size() == 1);
    CHECK(events.back());

    relayout(*root, size);
    Widget* inner = findByKey(*root, "innerButton");
    REQUIRE(inner != nullptr);
    const Rect innerRect = inner->boundsInRoot();
    const Point innerPoint{innerRect.x + innerRect.width * 0.5f,
                           innerRect.y + innerRect.height * 0.5f};
    router.pointerMove(innerPoint);
    router.pointerDown(innerPoint);
    router.pointerUp(innerPoint);
    CHECK(innerClicks == 1);
    CHECK(view->isExpanded());
    CHECK(events.size() == 1);

    // 程序化写入不回调；键盘在焦点上切换。
    view->isExpanded(false);
    CHECK_FALSE(view->isExpanded());
    CHECK(events.size() == 1);
    relayout(*root, size);
    REQUIRE(router.focus().focus(*view));
    router.keyDown(KeyCode::Space, Modifier::None, false);
    CHECK(view->isExpanded());
    REQUIRE(events.size() == 2);
    CHECK(events.back());
    router.keyDown(KeyCode::Enter, Modifier::None, false);
    CHECK_FALSE(view->isExpanded());
    REQUIRE(events.size() == 3);
    CHECK_FALSE(events.back());

    // `toggle()` 与用户操作同语义，也会通知回调。
    view->toggle();
    CHECK(view->isExpanded());
    REQUIRE(events.size() == 4);
    CHECK(events.back());

    // 禁用后标题点击与键盘都不起作用；恢复后重新响应。
    view->enabled(false);
    router.pointerMove(headerPoint);
    router.pointerDown(headerPoint);
    router.pointerUp(headerPoint);
    router.keyDown(KeyCode::Space, Modifier::None, false);
    CHECK(view->isExpanded());
    CHECK(events.size() == 4);
    view->enabled(true);
    router.pointerMove(headerPoint);
    router.pointerDown(headerPoint);
    router.pointerUp(headerPoint);
    CHECK_FALSE(view->isExpanded());
    REQUIRE(events.size() == 5);
    CHECK_FALSE(events.back());
}

TEST_CASE("Expander animates reveal, preserves content and clears content focus on collapse",
          "[expander]") {
    JEWEL_SKIP_UNLESS_MD3();
    Dispatcher dispatcher;
    Reconciler reconciler;
    jewel::anim::AnimationScheduler scheduler;
    gExpanderScheduler = &scheduler;
    registerClockedExpander();
    int clicks = 0;
    ClockedExpander expander("动画");
    expander.content(
        Button("内部按钮") | jewel::properties::Key << "innerButton" | jewel::properties::OnCommand << [&clicks] {
            ++clicks;
        });
    Ref<Widget> root = reconciler.mount(
        Column().children({std::move(expander) | jewel::properties::Key << "expander"}), dispatcher);
    REQUIRE(root);
    auto* view = dynamic_cast<ClockedExpander*>(findByKey(*root, "expander"));
    REQUIRE(view != nullptr);
    const Size size{320.0f, 400.0f};
    relayout(*root, size);
    CHECK(view->layoutBounds().height == Catch::Approx(56.0f));
    CHECK(findByKey(*root, "innerButton") == nullptr);

    view->isExpanded(true);
    scheduler.advance(std::chrono::milliseconds(16));
    relayout(*root, size);
    const float opening = view->layoutBounds().height;
    CHECK(opening > 56.0f);
    CHECK(opening < 100.0f);
    Widget* body = findByKey(*root, "innerButton");
    REQUIRE(body != nullptr);

    scheduler.advance(std::chrono::seconds(1));
    relayout(*root, size);
    const float opened = view->layoutBounds().height;
    CHECK(opened > opening);
    const float bodyHeight = body->desiredSize().height;
    CHECK(opened == Catch::Approx(56.0f + 32.0f + bodyHeight));

    InputRouter router(*root);
    REQUIRE(router.focus().focus(*body));
    view->isExpanded(false);
    scheduler.advance(std::chrono::milliseconds(16));
    relayout(*root, size);
    const float closing = view->layoutBounds().height;
    CHECK(closing < opened);
    CHECK(closing > 56.0f);
    CHECK(findByKey(*root, "innerButton") == body);

    scheduler.advance(std::chrono::seconds(1));
    relayout(*root, size);
    CHECK(view->layoutBounds().height == Catch::Approx(56.0f));
    CHECK(findByKey(*root, "innerButton") == body);
    CHECK(router.focus().focused() == nullptr);

    view->isExpanded(true);
    scheduler.advance(std::chrono::seconds(1));
    relayout(*root, size);
    CHECK(view->layoutBounds().height == Catch::Approx(opened));
    CHECK(findByKey(*root, "innerButton") == body);
    CHECK(clicks == 0);
    gExpanderScheduler = nullptr;
}

TEST_CASE("An expander element carries bindings, commands and payload callbacks", "[expander]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    Property<bool> expanded{false};
    Property<ExpanderExpandDirection> direction{ExpanderExpandDirection::Down};
    int events = 0;
    Expander prototype("高级");
    prototype.content(TextBlock("内容") | jewel::properties::Key << "body")
        .onExpandedChanged([&events](bool) { ++events; });
    Ref<Widget> root = reconciler.mount(
        std::move(prototype)
            | jewel::properties::Key << "expander"
            | jewel::properties::IsExpanded << jewel::bindTwoWay(expanded)
            | jewel::properties::ExpandDirection << jewel::bind(direction),
        dispatcher);
    REQUIRE(root);
    auto* view = dynamic_cast<Expander*>(root.get());
    REQUIRE(view != nullptr);
    const Size size{320.0f, 400.0f};
    relayout(*root, size);
    CHECK_FALSE(view->isExpanded());
    CHECK(view->expandDirection() == ExpanderExpandDirection::Down);

    expanded.set(true);
    relayout(*root, size);
    CHECK(view->isExpanded());
    CHECK(events == 0);
    CHECK(findByKey(*root, "body") != nullptr);

    direction.set(ExpanderExpandDirection::Up);
    relayout(*root, size);
    CHECK(view->expandDirection() == ExpanderExpandDirection::Up);
    const float height = view->layoutBounds().height;
    InputRouter router(*root);
    const Point headerPoint{120.0f, height - 28.0f};
    router.pointerMove(headerPoint);
    router.pointerDown(headerPoint);
    router.pointerUp(headerPoint);
    CHECK_FALSE(view->isExpanded());
    CHECK_FALSE(expanded.get());
    CHECK(events == 1);

    int fired = 0;
    Expander commandPrototype("命令");
    commandPrototype.content(Element(TextBlock("内容")));
    Ref<Widget> commandRoot = reconciler.mount(
        std::move(commandPrototype)
            | jewel::properties::Key << "commandExpander"
            | jewel::properties::OnCommand << [&fired] { ++fired; },
        dispatcher);
    REQUIRE(commandRoot);
    auto* commandView = dynamic_cast<Expander*>(commandRoot.get());
    REQUIRE(commandView != nullptr);
    relayout(*commandRoot, size);
    InputRouter commandRouter(*commandRoot);
    commandRouter.pointerDown(Point{120.0f, 28.0f});
    commandRouter.pointerUp(Point{120.0f, 28.0f});
    CHECK(commandView->isExpanded());
    CHECK(fired == 1);

    int payloadEvents = 0;
    Expander payloadPrototype("载荷");
    payloadPrototype.content(Element(TextBlock("内容")))
        .onExpandedChanged([&payloadEvents](bool) { ++payloadEvents; });
    Ref<Widget> payloadRoot = reconciler.mount(
        columnWith(Element(std::move(payloadPrototype)), "payloadExpander"), dispatcher);
    REQUIRE(payloadRoot);
    relayout(*payloadRoot, size);
    InputRouter payloadRouter(*payloadRoot);
    payloadRouter.pointerDown(Point{120.0f, 28.0f});
    payloadRouter.pointerUp(Point{120.0f, 28.0f});
    CHECK(payloadEvents == 1);
}

TEST_CASE("Everyday expander hover only covers the header while the pointer is on it",
          "[expander]") {
    JEWEL_SKIP_UNLESS_EVERYDAY();
    Dispatcher dispatcher;
    Reconciler reconciler;
    jewel::anim::AnimationScheduler scheduler;
    gExpanderScheduler = &scheduler;
    registerClockedExpander();
    ClockedExpander expander("高级设置");
    expander.content(TextBlock("内容") | jewel::properties::Key << "body");
    Ref<Widget> root = reconciler.mount(
        Column().children({std::move(expander) | jewel::properties::Key << "expander"}), dispatcher);
    REQUIRE(root);
    auto* view = dynamic_cast<ClockedExpander*>(findByKey(*root, "expander"));
    REQUIRE(view != nullptr);
    const Size size{320.0f, 400.0f};
    relayout(*root, size);
    const Rect header = view->boundsInRoot();
    const Color onSurface = view->theme().color(ColorRole::OnSurface);
    InputRouter router(*root);

    router.pointerMove(Point{120.0f, 18.0f});
    (void)buildScene(*root, size);
    scheduler.advance(std::chrono::milliseconds(500));
    const jewel::render::SceneSnapshot hovered = buildScene(*root, size);
    CHECK(findFill(hovered, header, onSurface.withAlpha(0.04f)).has_value());

    router.pointerMove(Point{120.0f, 120.0f});
    (void)buildScene(*root, size);
    scheduler.advance(std::chrono::milliseconds(500));
    const jewel::render::SceneSnapshot rest = buildScene(*root, size);
    CHECK_FALSE(findFill(rest, header, onSurface.withAlpha(0.04f)).has_value());
    gExpanderScheduler = nullptr;
}

TEST_CASE("Expander paints the MD3 surface, header, chevron and disabled palette",
          "[expander]") {
    JEWEL_SKIP_UNLESS_MD3();
    const jewel::Theme theme = jewel::Theme::light();
    Dispatcher dispatcher;
    Reconciler reconciler;
    Expander expander("高级设置", TextBlock("内容") | jewel::properties::Key << "body");
    Ref<Widget> root = reconciler.mount(
        Column().children({std::move(expander) | jewel::properties::Key << "expander"}), dispatcher);
    REQUIRE(root);
    auto* view = dynamic_cast<Expander*>(findByKey(*root, "expander"));
    REQUIRE(view != nullptr);
    const Size size{320.0f, 400.0f};
    relayout(*root, size);

    const Rect collapsedBounds{0.0f, 0.0f, 320.0f, 56.0f};
    const jewel::render::SceneSnapshot collapsed = buildScene(*root, size);
    CHECK(findFill(collapsed, collapsedBounds, theme.color(ColorRole::SurfaceContainerLow))
              .has_value());
    CHECK(hasBorder(collapsed, collapsedBounds));
    const std::optional<Color> titleColor = glyphColor(collapsed);
    REQUIRE(titleColor.has_value());
    CHECK(approxColor(*titleColor, theme.color(ColorRole::OnSurface)));

    const auto hasChevronFill = [](const jewel::render::SceneSnapshot& scene,
                                   const Color& color) {
        for (const jewel::render::ShapeItem& item : scene.items) {
            if (item.paint != jewel::render::ShapePaint::Fill) {
                continue;
            }
            const std::optional<Color> flat = item.brush.flatColor();
            if (!flat.has_value() || !approxColor(*flat, color)) {
                continue;
            }
            const Rect bounds = item.shape.transformed(item.transform).bounds();
            const Point center{bounds.x + bounds.width * 0.5f,
                               bounds.y + bounds.height * 0.5f};
            if (approx(center.x, 292.0f) && approx(center.y, 28.0f) &&
                bounds.width <= 20.0f && bounds.height <= 16.0f) {
                return true;
            }
        }
        return false;
    };
    CHECK(hasChevronFill(collapsed, theme.color(ColorRole::OnSurfaceVariant)));

    // 悬停标题栏画 8% OnSurface 状态层，且不覆盖整个展开器。
    InputRouter router(*root);
    router.pointerMove(Point{120.0f, 28.0f});
    const jewel::render::SceneSnapshot hovered = buildScene(*root, size);
    const Color onSurface = theme.color(ColorRole::OnSurface);
    CHECK(findFill(hovered, collapsedBounds, onSurface.withAlpha(0.08f)).has_value());
    router.pointerLeave();

    // 展开后容器变高，标题与内容之间出现 OutlineVariant 分隔线。
    view->isExpanded(true);
    relayout(*root, size);
    const float expandedHeight = view->layoutBounds().height;
    const Rect expandedBounds{0.0f, 0.0f, 320.0f, expandedHeight};
    const jewel::render::SceneSnapshot expanded = buildScene(*root, size);
    const jewel::Color container = theme.color(ColorRole::SurfaceContainerLow);
    CHECK(findFill(expanded, expandedBounds, container).has_value());
    CHECK(hasBorder(expanded, expandedBounds));
    CHECK(findFill(expanded, Rect{1.0f, 56.0f, 318.0f, 1.0f},
                   theme.color(ColorRole::OutlineVariant))
              .has_value());
    const std::optional<Color> expandedTitle = glyphColor(expanded);
    REQUIRE(expandedTitle.has_value());
    CHECK(approxColor(*expandedTitle, onSurface));

    // 禁用配色：容器 4%、描边 12%、标题/箭头 38% OnSurface。
    view->enabled(false);
    const jewel::render::SceneSnapshot disabled = buildScene(*root, size);
    CHECK(findFill(disabled, expandedBounds, onSurface.withAlpha(0.04f)).has_value());
    CHECK(hasBorder(disabled, expandedBounds));
    const std::optional<Color> disabledTitle = glyphColor(disabled);
    REQUIRE(disabledTitle.has_value());
    CHECK(approxColor(*disabledTitle, onSurface.withAlpha(0.38f)));
    CHECK(hasChevronFill(disabled, onSurface.withAlpha(0.38f)));
}
