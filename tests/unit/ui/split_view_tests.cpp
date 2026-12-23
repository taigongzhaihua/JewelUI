// SplitView layout modes, light dismiss and MD3 visuals (design 05 §7.1.22).

#include <jewel/animation/animated_value.hpp>
#include <jewel/animation/animation_handle.hpp>
#include <jewel/animation/scheduler.hpp>
#include <jewel/core/binding.hpp>
#include <jewel/core/property.hpp>
#include <jewel/style/control_visual.hpp>
#include <jewel/style/theme.hpp>
#include <jewel/ui/controls/border.hpp>
#include <jewel/ui/controls/button.hpp>
#include <jewel/ui/controls/split_view.hpp>
#include <jewel/ui/element.hpp>
#include <jewel/ui/input.hpp>
#include <jewel/ui/paint_context.hpp>
#include <jewel/ui/widget.hpp>
#include <jewel/ui/properties.hpp>

#include <catch_amalgamated.hpp>

#include <chrono>
#include <cmath>
#include <vector>

#include "ui/input_internal.hpp"
#include "ui/reconciler.hpp"
#include "ui/scene_builder.hpp"
#include "ui/widget_factory.hpp"
#include "support/design_guard.hpp"

using jewel::Border;
using jewel::Button;
using jewel::Dispatcher;
using jewel::Element;
using jewel::Ref;
using jewel::SplitView;
using jewel::SplitViewMode;
using jewel::SplitViewPanePlacement;
using jewel::Widget;
using jewel::detail::Reconciler;

namespace {

void relayout(Widget& root, jewel::Size size) {
    jewel::detail::measureWidget(root, size);
    jewel::detail::arrangeWidget(root, jewel::Rect{0.0f, 0.0f, size.width, size.height});
}

Widget* findByKey(Widget& widget, std::string_view key) {
    if (widget.key() == key) {
        return &widget;
    }
    for (const Ref<Widget>& child : widget.children()) {
        if (Widget* found = findByKey(*child, key); found != nullptr) {
            return found;
        }
    }
    return nullptr;
}

Widget* pageRootOf(Widget* host) {
    if (host == nullptr || host->children().empty()) {
        return nullptr;
    }
    const Ref<Widget>& slot = host->children().front();
    if (slot == nullptr || slot->children().empty()) {
        return nullptr;
    }
    return slot->children().front().get();
}

struct Parts {
    Widget* stage = nullptr;
    Widget* contentHost = nullptr;
    Widget* scrim = nullptr;
    Widget* backdrop = nullptr;
    Widget* paneHost = nullptr;
};

Parts partsOf(SplitView& view) {
    REQUIRE_FALSE(view.children().empty());
    Widget* stage = view.children().front().get();
    REQUIRE(stage != nullptr);
    REQUIRE(stage->children().size() == 4u);
    return Parts{stage,
                 stage->children()[0].get(),
                 stage->children()[1].get(),
                 stage->children()[2].get(),
                 stage->children()[3].get()};
}

jewel::anim::AnimationScheduler* gSplitScheduler = nullptr;

class ClockedSplitView final : public SplitView {
public:
    ClockedSplitView() = default;
    explicit ClockedSplitView(Dispatcher& dispatcher) : SplitView(dispatcher) {}

    static jewel::TypeId typeTag() noexcept { return typeIdOf<ClockedSplitView>(); }
    jewel::TypeId typeId() const noexcept override { return typeTag(); }

    jewel::anim::AnimationScheduler* animationScheduler() override { return gSplitScheduler; }
};

void registerClockedSplitView() {
    static const bool registered = [] {
        jewel::detail::defaultWidgetRegistry().add<ClockedSplitView>(
            ClockedSplitView::typeTag(), "ClockedSplitView");
        return true;
    }();
    (void)registered;
}

class VisualHostProbe final : public jewel::style::VisualHost {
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

} // namespace

TEST_CASE("SplitView arranges pane and content for every mode and placement", "[splitview]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    SplitView split;
    split.pane(Border() | jewel::properties::Key << "pane")
        .content(Border() | jewel::properties::Key << "content");
    Ref<Widget> root = reconciler.mount(Element(split), dispatcher);
    REQUIRE(root);
    auto* view = dynamic_cast<SplitView*>(root.get());
    REQUIRE(view != nullptr);
    const jewel::Size size{600.0f, 400.0f};
    relayout(*root, size);

    const Parts parts = partsOf(*view);
    CHECK(parts.contentHost->layoutBounds().width == Catch::Approx(600.0f));
    CHECK(parts.contentHost->layoutBounds().height == Catch::Approx(400.0f));
    CHECK_FALSE(parts.paneHost->isVisible());
    CHECK_FALSE(parts.backdrop->isVisible());
    CHECK_FALSE(parts.scrim->isVisible());
    CHECK(view->effectivePaneWidth() == Catch::Approx(0.0f));

    Widget* paneRoot = pageRootOf(parts.paneHost);
    Widget* contentRoot = pageRootOf(parts.contentHost);
    REQUIRE(paneRoot != nullptr);
    REQUIRE(contentRoot != nullptr);

    // Overlay open: pane overlays content, content stays full width, scrim covers all.
    view->isPaneOpen(true);
    relayout(*root, size);
    CHECK(view->effectivePaneWidth() == Catch::Approx(320.0f));
    CHECK(parts.paneHost->isVisible());
    CHECK(parts.backdrop->isVisible());
    CHECK(parts.scrim->isVisible());
    CHECK(parts.paneHost->layoutBounds().x == Catch::Approx(0.0f));
    CHECK(parts.paneHost->layoutBounds().width == Catch::Approx(320.0f));
    CHECK(parts.paneHost->layoutBounds().height == Catch::Approx(400.0f));
    CHECK(parts.backdrop->layoutBounds() == parts.paneHost->layoutBounds());
    CHECK(parts.contentHost->layoutBounds().width == Catch::Approx(600.0f));
    CHECK(parts.scrim->layoutBounds().width == Catch::Approx(600.0f));
    CHECK(parts.scrim->layoutBounds().height == Catch::Approx(400.0f));

    // Inline open: content gives way; no scrim.
    view->mode(SplitViewMode::Inline);
    relayout(*root, size);
    CHECK(parts.paneHost->layoutBounds().width == Catch::Approx(320.0f));
    CHECK(parts.contentHost->layoutBounds().x == Catch::Approx(320.0f));
    CHECK(parts.contentHost->layoutBounds().width == Catch::Approx(280.0f));
    CHECK_FALSE(parts.scrim->isVisible());

    // Inline closed: pane collapses, content recovers the full width.
    view->isPaneOpen(false);
    relayout(*root, size);
    CHECK_FALSE(parts.paneHost->isVisible());
    CHECK_FALSE(parts.backdrop->isVisible());
    CHECK(parts.contentHost->layoutBounds().x == Catch::Approx(0.0f));
    CHECK(parts.contentHost->layoutBounds().width == Catch::Approx(600.0f));

    // CompactOverlay closed: compact rail overlays content, no scrim.
    view->mode(SplitViewMode::CompactOverlay);
    relayout(*root, size);
    CHECK(view->effectivePaneWidth() == Catch::Approx(48.0f));
    CHECK(parts.paneHost->isVisible());
    CHECK(parts.paneHost->layoutBounds().width == Catch::Approx(48.0f));
    CHECK(parts.contentHost->layoutBounds().width == Catch::Approx(600.0f));
    CHECK_FALSE(parts.scrim->isVisible());

    view->isPaneOpen(true);
    relayout(*root, size);
    CHECK(parts.paneHost->layoutBounds().width == Catch::Approx(320.0f));
    CHECK(parts.contentHost->layoutBounds().width == Catch::Approx(600.0f));
    CHECK(parts.scrim->isVisible());

    // CompactInline closed: rail occupies space and content shrinks.
    view->mode(SplitViewMode::CompactInline);
    view->isPaneOpen(false);
    relayout(*root, size);
    CHECK(parts.paneHost->layoutBounds().width == Catch::Approx(48.0f));
    CHECK(parts.contentHost->layoutBounds().x == Catch::Approx(48.0f));
    CHECK(parts.contentHost->layoutBounds().width == Catch::Approx(552.0f));
    CHECK_FALSE(parts.scrim->isVisible());

    // Right placement mirrors the split.
    view->isPaneOpen(true);
    view->panePlacement(SplitViewPanePlacement::Right);
    relayout(*root, size);
    CHECK(parts.paneHost->layoutBounds().x == Catch::Approx(280.0f));
    CHECK(parts.paneHost->layoutBounds().width == Catch::Approx(320.0f));
    CHECK(parts.contentHost->layoutBounds().x == Catch::Approx(0.0f));
    CHECK(parts.contentHost->layoutBounds().width == Catch::Approx(280.0f));

    view->isPaneOpen(false);
    relayout(*root, size);
    CHECK(parts.paneHost->layoutBounds().x == Catch::Approx(552.0f));
    CHECK(parts.paneHost->layoutBounds().width == Catch::Approx(48.0f));
    CHECK(parts.contentHost->layoutBounds().width == Catch::Approx(552.0f));

    // Custom lengths apply to both open and compact widths.
    view->openPaneLength(240.0f).compactPaneLength(56.0f).isPaneOpen(true);
    relayout(*root, size);
    CHECK(parts.paneHost->layoutBounds().width == Catch::Approx(240.0f));
    CHECK(parts.contentHost->layoutBounds().width == Catch::Approx(360.0f));
    view->isPaneOpen(false);
    relayout(*root, size);
    CHECK(parts.paneHost->layoutBounds().width == Catch::Approx(56.0f));
    CHECK(parts.contentHost->layoutBounds().width == Catch::Approx(544.0f));

    // Collapsing the pane never unmounts its content.
    CHECK(pageRootOf(parts.paneHost) == paneRoot);
    CHECK(pageRootOf(parts.contentHost) == contentRoot);
    view->panePlacement(SplitViewPanePlacement::Left);
}

TEST_CASE("SplitView light dismiss closes overlay panes only for user actions", "[splitview]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    int closes = 0;
    SplitView split;
    split.mode(SplitViewMode::Overlay)
        .isPaneOpen(true)
        .pane(Button("pane") | jewel::properties::Key << "paneButton")
        .content(Button("content") | jewel::properties::Key << "contentButton")
        .onPaneOpenChanged([&closes](bool open) {
            if (!open) {
                ++closes;
            }
        });
    Ref<Widget> root = reconciler.mount(Element(split), dispatcher);
    REQUIRE(root);
    auto* view = dynamic_cast<SplitView*>(root.get());
    REQUIRE(view != nullptr);
    const jewel::Size size{600.0f, 400.0f};
    relayout(*root, size);
    jewel::InputRouter router(*root);

    // A click inside the pane does not dismiss it.
    router.pointerMove(jewel::Point{100.0f, 100.0f});
    router.pointerDown(jewel::Point{100.0f, 100.0f});
    router.pointerUp(jewel::Point{100.0f, 100.0f});
    CHECK(view->isPaneOpen());
    CHECK(closes == 0);

    // A click on the scrim dismisses it and notifies the callback.
    router.pointerMove(jewel::Point{500.0f, 200.0f});
    router.pointerDown(jewel::Point{500.0f, 200.0f});
    router.pointerUp(jewel::Point{500.0f, 200.0f});
    CHECK_FALSE(view->isPaneOpen());
    CHECK(closes == 1);

    // Programmatic writes do not invoke the callback.
    view->isPaneOpen(true);
    CHECK(closes == 1);
    relayout(*root, size);

    // Escape dismisses an open overlay pane when focus is inside it.
    Widget* paneButton = findByKey(*root, "paneButton");
    REQUIRE(paneButton != nullptr);
    REQUIRE(router.focus().focus(*paneButton));
    router.keyDown(jewel::KeyCode::Escape, jewel::Modifier::None, false);
    CHECK_FALSE(view->isPaneOpen());
    CHECK(closes == 2);

    // With light dismiss disabled neither scrim clicks nor Escape close the pane.
    view->lightDismissEnabled(false).isPaneOpen(true);
    relayout(*root, size);
    router.pointerMove(jewel::Point{500.0f, 200.0f});
    router.pointerDown(jewel::Point{500.0f, 200.0f});
    router.pointerUp(jewel::Point{500.0f, 200.0f});
    CHECK(view->isPaneOpen());
    REQUIRE(router.focus().focus(*paneButton));
    router.keyDown(jewel::KeyCode::Escape, jewel::Modifier::None, false);
    CHECK(view->isPaneOpen());
    CHECK(closes == 2);

    // Inline panes are not light-dismissable either.
    view->lightDismissEnabled(true).mode(SplitViewMode::Inline).isPaneOpen(true);
    relayout(*root, size);
    REQUIRE(router.focus().focus(*paneButton));
    router.keyDown(jewel::KeyCode::Escape, jewel::Modifier::None, false);
    CHECK(view->isPaneOpen());
    CHECK(closes == 2);

    // Collapsing the pane programmatically clears focus held inside it.
    view->mode(SplitViewMode::Overlay).isPaneOpen(false);
    CHECK(router.focus().focused() == nullptr);
}

TEST_CASE("SplitView scrim fades with the reveal progress", "[splitview]") {
    JEWEL_SKIP_UNLESS_MD3();
    using jewel::style::ColorRole;
    const jewel::Theme theme = jewel::Theme::light();
    VisualHostProbe host;
    const std::unique_ptr<jewel::style::SplitViewVisual> visual =
        jewel::style::createSplitViewVisual(host);

    const auto scrimAlpha = [&](float reveal) {
        jewel::style::SplitViewView view{
            .theme = theme,
            .bounds = jewel::Rect{0.0f, 0.0f, 600.0f, 400.0f},
            .dpiScale = 1.0f,
            .paneOnRight = false,
            .overlay = true,
            .reveal = reveal,
        };
        jewel::PaintContext context{jewel::Size{600.0f, 400.0f}};
        visual->paintScrim(context, view);
        const jewel::DisplayList list = context.finish();
        for (std::size_t index = 0; index < list.size(); ++index) {
            if (list[index].kind != jewel::PaintCommandKind::Shape) {
                continue;
            }
            const std::optional<jewel::Color> color = list[index].brush.flatColor();
            if (color.has_value()) {
                return color->a;
            }
        }
        return 0.0f;
    };

    CHECK(scrimAlpha(0.0f) == Catch::Approx(0.0f));
    CHECK(scrimAlpha(0.5f) == Catch::Approx(0.16f));
    CHECK(scrimAlpha(1.0f) == Catch::Approx(theme.color(ColorRole::Scrim).a * 0.32f));
}

TEST_CASE("SplitView declarative bindings and payloads keep working", "[splitview]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    jewel::Property<bool> open{false};
    jewel::Property<SplitViewMode> mode{SplitViewMode::Overlay};
    jewel::Property<SplitViewPanePlacement> placement{SplitViewPanePlacement::Left};
    int closeNotifications = 0;
    SplitView prototype;
    prototype
        .pane(Button("pane") | jewel::properties::Key << "paneButton")
        .content(Button("content") | jewel::properties::Key << "contentButton")
        .onPaneOpenChanged([&closeNotifications](bool openState) {
            if (!openState) {
                ++closeNotifications;
            }
        });
    Element element = std::move(prototype)
                          | jewel::properties::Mode << jewel::bind(mode)
                          | jewel::properties::IsPaneOpen << jewel::bind(open)
                          | jewel::properties::PanePlacement << jewel::bind(placement);
    Ref<Widget> root = reconciler.mount(element, dispatcher);
    REQUIRE(root);
    auto* view = dynamic_cast<SplitView*>(root.get());
    REQUIRE(view != nullptr);
    const jewel::Size size{600.0f, 400.0f};
    relayout(*root, size);
    CHECK_FALSE(view->isPaneOpen());
    CHECK(view->mode() == SplitViewMode::Overlay);

    open.set(true);
    relayout(*root, size);
    CHECK(view->isPaneOpen());
    const Parts parts = partsOf(*view);
    CHECK(parts.paneHost->isVisible());
    CHECK(parts.paneHost->layoutBounds().width == Catch::Approx(320.0f));

    mode.set(SplitViewMode::Inline);
    placement.set(SplitViewPanePlacement::Right);
    relayout(*root, size);
    CHECK(view->mode() == SplitViewMode::Inline);
    CHECK(view->panePlacement() == SplitViewPanePlacement::Right);
    CHECK(parts.contentHost->layoutBounds().width == Catch::Approx(280.0f));
    CHECK(parts.paneHost->layoutBounds().x == Catch::Approx(280.0f));

    // Back to overlay (still right-placed) so the scrim covers the left side and dismisses.
    mode.set(SplitViewMode::Overlay);
    relayout(*root, size);
    CHECK(parts.scrim->isVisible());
    jewel::InputRouter router(*root);
    router.pointerMove(jewel::Point{80.0f, 200.0f});
    router.pointerDown(jewel::Point{80.0f, 200.0f});
    router.pointerUp(jewel::Point{80.0f, 200.0f});
    CHECK_FALSE(view->isPaneOpen());
    CHECK(closeNotifications == 1);
}

TEST_CASE("A disabled SplitView ignores scrim and Escape dismissal", "[splitview]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    SplitView split;
    split.mode(SplitViewMode::Overlay)
        .isPaneOpen(true)
        .pane(Button("pane") | jewel::properties::Key << "paneButton")
        .content(Element(Border()));
    Ref<Widget> root = reconciler.mount(Element(split), dispatcher);
    REQUIRE(root);
    auto* view = dynamic_cast<SplitView*>(root.get());
    REQUIRE(view != nullptr);
    const jewel::Size size{600.0f, 400.0f};
    relayout(*root, size);
    jewel::InputRouter router(*root);

    view->enabled(false);
    router.pointerMove(jewel::Point{500.0f, 200.0f});
    router.pointerDown(jewel::Point{500.0f, 200.0f});
    router.pointerUp(jewel::Point{500.0f, 200.0f});
    CHECK(view->isPaneOpen());

    Widget* paneButton = findByKey(*root, "paneButton");
    REQUIRE(paneButton != nullptr);
    REQUIRE(router.focus().focus(*paneButton));
    router.keyDown(jewel::KeyCode::Escape, jewel::Modifier::None, false);
    CHECK(view->isPaneOpen());

    view->enabled(true);
    router.pointerMove(jewel::Point{500.0f, 200.0f});
    router.pointerDown(jewel::Point{500.0f, 200.0f});
    router.pointerUp(jewel::Point{500.0f, 200.0f});
    CHECK_FALSE(view->isPaneOpen());
}

TEST_CASE("SplitView animates the pane width during open and close", "[splitview]") {
    Dispatcher dispatcher;
    jewel::anim::AnimationScheduler scheduler;
    gSplitScheduler = &scheduler;
    registerClockedSplitView();
    ClockedSplitView split;
    split.mode(SplitViewMode::Overlay)
        .pane(Element(Border()))
        .content(Element(Border()));
    Reconciler reconciler;
    Ref<Widget> root = reconciler.mount(Element(split), dispatcher);
    REQUIRE(root);
    auto* view = dynamic_cast<SplitView*>(root.get());
    REQUIRE(view != nullptr);
    const jewel::Size size{600.0f, 400.0f};
    relayout(*root, size);
    const Parts parts = partsOf(*view);
    CHECK_FALSE(view->isPaneOpen());
    CHECK_FALSE(parts.paneHost->isVisible());

    view->isPaneOpen(true);
    CHECK(view->isPaneOpen());
    scheduler.advance(std::chrono::milliseconds(16));
    relayout(*root, size);
    CHECK(parts.paneHost->isVisible());
    const float openingWidth = parts.paneHost->layoutBounds().width;
    CHECK(openingWidth > 0.0f);
    CHECK(openingWidth < 320.0f);
    scheduler.advance(std::chrono::seconds(1));
    relayout(*root, size);
    CHECK(parts.paneHost->layoutBounds().width == Catch::Approx(320.0f));

    view->isPaneOpen(false);
    scheduler.advance(std::chrono::milliseconds(16));
    relayout(*root, size);
    CHECK(parts.paneHost->isVisible());
    const float closingWidth = parts.paneHost->layoutBounds().width;
    CHECK(closingWidth > 0.0f);
    CHECK(closingWidth < 320.0f);
    scheduler.advance(std::chrono::seconds(1));
    relayout(*root, size);
    CHECK_FALSE(parts.paneHost->isVisible());
    CHECK(parts.contentHost->layoutBounds().width == Catch::Approx(600.0f));
    gSplitScheduler = nullptr;
}

TEST_CASE("SplitView paints the MD3 pane surface and scrim", "[splitview]") {
    JEWEL_SKIP_UNLESS_MD3();
    using jewel::render::ShapePaint;
    using jewel::style::ColorRole;

    const jewel::Theme theme = jewel::Theme::light();
    Dispatcher dispatcher;
    Reconciler reconciler;
    SplitView split;
    split.mode(SplitViewMode::Overlay)
        .isPaneOpen(true)
        .pane(Element(Border()))
        .content(Element(Border()));
    Ref<Widget> root = reconciler.mount(Element(split), dispatcher);
    REQUIRE(root);
    const jewel::Size size{600.0f, 400.0f};
    relayout(*root, size);

    jewel::detail::SceneBuildOptions options;
    options.viewport = {size.width, size.height};
    jewel::detail::SceneComposer composer;
    const jewel::render::SceneSnapshot scene = composer.build(*root, options);
    bool paneSurface = false;
    bool scrim = false;
    const jewel::Color expectedScrim = theme.color(ColorRole::Scrim).withAlpha(0.32f);
    for (const jewel::render::ShapeItem& shape : scene.items) {
        if (shape.paint != ShapePaint::Fill || shape.brush.asRadialGradient() != nullptr) {
            continue;
        }
        const jewel::Rect bounds = shape.shape.transformed(shape.transform).bounds();
        const jewel::Color color = shape.brush.flatColor().value_or(jewel::Color{});
        if (color == theme.color(ColorRole::SurfaceContainerLow) &&
            bounds.width == Catch::Approx(320.0f) &&
            bounds.height == Catch::Approx(400.0f)) {
            paneSurface = true;
        }
        if (std::abs(color.r - expectedScrim.r) < 0.001f &&
            std::abs(color.g - expectedScrim.g) < 0.001f &&
            std::abs(color.b - expectedScrim.b) < 0.001f &&
            std::abs(color.a - expectedScrim.a) < 0.001f &&
            bounds.width == Catch::Approx(600.0f) &&
            bounds.height == Catch::Approx(400.0f)) {
            scrim = true;
        }
    }
    CHECK(paneSurface);
    CHECK(scrim);
}
