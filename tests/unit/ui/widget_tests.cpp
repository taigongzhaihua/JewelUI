#include <jewel/graphics/box_shape.hpp>
#include <jewel/ui/component.hpp>
#include <jewel/ui/content_control.hpp>
#include <jewel/ui/control.hpp>
#include <jewel/ui/controls/stack.hpp>
#include <jewel/ui/element.hpp>
#include <jewel/ui/paint_context.hpp>
#include <jewel/ui/widget.hpp>

#include <algorithm>
#include <catch_amalgamated.hpp>
#include <string>
#include <utility>

#include "support/ui_probes.hpp"

using jewel::Behavior;
using jewel::BehaviorHandle;
using jewel::Component;
using jewel::ContentControl;
using jewel::Control;
using jewel::ControlTemplate;
using jewel::Dispatcher;
using jewel::Element;
using jewel::HitTestOptions;
using jewel::HitTestResult;
using jewel::HorizontalAlignment;
using jewel::PaintContext;
using jewel::Rect;
using jewel::Ref;
using jewel::Shape;
using jewel::Size;
using jewel::Thickness;
using jewel::TypeId;
using jewel::VerticalAlignment;
using jewel::Widget;
using jewel::test::FixedSizeWidget;

namespace {

using StackWidget = jewel::test::StackPanel;

/// A control that only implements measure and paint, the minimum a custom control
/// is supposed to need.
class Gauge : public Widget {
public:
    explicit Gauge(Dispatcher& dispatcher) : Widget(dispatcher) {}

    TypeId typeId() const noexcept override { return typeIdOf<Gauge>(); }

    int paintCount = 0;
    int measureCount = 0;

protected:
    Size measure(Size availableSize) override {
        ++measureCount;
        return Size{std::min(availableSize.width, 80.0f), 24.0f};
    }

    void paint(PaintContext& context) override {
        (void)context;
        ++paintCount;
    }
};

struct BehaviorLog {
    int attached = 0;
    int detached = 0;
};

class LoggingBehavior : public Behavior {
public:
    explicit LoggingBehavior(BehaviorLog& log) : log_(log) {}

    void onAttached(Control& control) override {
        (void)control;
        ++log_.attached;
    }

    void onDetached(Control& control) override {
        (void)control;
        ++log_.detached;
    }

private:
    BehaviorLog& log_;
};

class SampleContentControl : public ContentControl {
public:
    explicit SampleContentControl(Dispatcher& dispatcher) : ContentControl(dispatcher) {}

    TypeId typeId() const noexcept override { return typeIdOf<SampleContentControl>(); }
};

class HookContentControl : public ContentControl {
public:
    explicit HookContentControl(Dispatcher& dispatcher) : ContentControl(dispatcher) {}

    TypeId typeId() const noexcept override { return typeIdOf<HookContentControl>(); }

    int contentChanges = 0;

protected:
    void onContentChanged() override { ++contentChanges; }
};

class SampleControl : public Control {
public:
    explicit SampleControl(Dispatcher& dispatcher) : Control(dispatcher) {}

    TypeId typeId() const noexcept override { return typeIdOf<SampleControl>(); }

    int applyTemplateCount = 0;

protected:
    void onApplyTemplate() override { ++applyTemplateCount; }
};

class Counter : public Component {
public:
    explicit Counter(Dispatcher& dispatcher) : Component(dispatcher) {}

    TypeId typeId() const noexcept override { return typeIdOf<Counter>(); }

    int value = 0;

protected:
    Element build() override { return Element{}; }
};

Shape square(float size) {
    jewel::BoxShape box;
    box.size = {size, size};
    return static_cast<Shape>(box);
}

} // namespace

TEST_CASE("Visual properties only touch the compositor channel", "[widget]") {
    Dispatcher dispatcher;
    Ref<Widget> widget(new Widget(dispatcher));

    const auto measure = widget->measureVersion();
    const auto arrange = widget->arrangeVersion();
    const auto paint = widget->paintVersion();
    const auto visual = widget->visualVersion();

    widget->opacity(0.5f);
    CHECK(widget->visualVersion() == visual + 1);
    CHECK(widget->measureVersion() == measure);
    CHECK(widget->arrangeVersion() == arrange);
    CHECK(widget->paintVersion() == paint);

    widget->transform(jewel::Transform2D::translation({10.0f, 4.0f}));
    widget->transformOrigin(jewel::TransformOrigin::topLeft());
    widget->clipToBounds(true);
    widget->clip(square(20.0f));
    CHECK(widget->visualVersion() == visual + 5);
    CHECK(widget->measureVersion() == measure);

    // Setting the same value again is a no-op, so a rebuilt view schedules nothing.
    const auto settled = widget->visualVersion();
    widget->opacity(0.5f);
    widget->clipToBounds(true);
    CHECK(widget->visualVersion() == settled);

    // Out of range opacity clamps and only counts once.
    widget->opacity(3.0f);
    CHECK(widget->opacity() == 1.0f);
    CHECK(widget->visualVersion() == settled + 1);
}

TEST_CASE("Layout properties only touch the measure channel", "[widget]") {
    Dispatcher dispatcher;
    Ref<Widget> widget(new Widget(dispatcher));

    const auto measure = widget->measureVersion();
    const auto arrange = widget->arrangeVersion();
    const auto paint = widget->paintVersion();
    const auto visual = widget->visualVersion();

    widget->padding(Thickness::all(4.0f));
    widget->margin(Thickness::all(2.0f));
    widget->minWidth(40.0f);
    widget->maxHeight(12.0f);
    widget->horizontalAlignment(HorizontalAlignment::Center);
    widget->verticalAlignment(VerticalAlignment::Bottom);

    CHECK(widget->measureVersion() == measure + 6);
    CHECK(widget->arrangeVersion() == arrange);
    CHECK(widget->paintVersion() == paint);
    CHECK(widget->visualVersion() == visual);
    CHECK(widget->isMeasureDirty());
    CHECK(widget->isArrangeDirty());

    // Identity changes do not schedule layout at all, only the element version.
    const auto property = widget->propertyVersion();
    widget->key("first");
    widget->tag(std::string("payload"));
    CHECK(widget->propertyVersion() == property + 2);
    CHECK(widget->measureVersion() == measure + 6);
}

TEST_CASE("Unmounted setters create no resources and schedule nothing", "[widget]") {
    Dispatcher dispatcher;
    Ref<Widget> widget(new Widget(dispatcher));

    widget->padding(Thickness::all(8.0f))
        .opacity(0.25f)
        .transform(jewel::Transform2D::translation({4.0f, 0.0f}))
        .key("header");

    CHECK_FALSE(widget->isLoaded());
    CHECK(dispatcher.pendingCount() == 0);
    CHECK(widget->desiredSize().width == 0.0f);
    CHECK(widget->desiredSize().height == 0.0f);
    CHECK(widget->layoutBounds() == jewel::Rect{});

    // Even a layout pass does not reach for anything outside the tree.
    jewel::detail::measureWidget(*widget, Size{100.0f, 100.0f});
    jewel::detail::arrangeWidget(*widget, jewel::Rect{0.0f, 0.0f, 100.0f, 100.0f});
    CHECK(dispatcher.pendingCount() == 0);
    CHECK_FALSE(widget->isLoaded());
}

TEST_CASE("Measure applies padding, constraints and margins", "[widget]") {
    Dispatcher dispatcher;
    Ref<FixedSizeWidget> widget(new FixedSizeWidget(dispatcher, Size{50.0f, 20.0f}));

    CHECK(jewel::detail::measureWidget(*widget, Size{200.0f, 200.0f}) == (Size{50.0f, 20.0f}));

    widget->padding(Thickness::all(5.0f));
    CHECK(jewel::detail::measureWidget(*widget, Size{200.0f, 200.0f}) == (Size{60.0f, 30.0f}));
    CHECK(widget->desiredSize() == (Size{60.0f, 30.0f}));

    widget->margin(Thickness::all(2.0f));
    CHECK(jewel::detail::measureWidget(*widget, Size{200.0f, 200.0f}) == (Size{64.0f, 34.0f}));
    CHECK(widget->desiredSize() == (Size{60.0f, 30.0f}));

    // Constraints clamp the size including padding.
    widget->maxWidth(40.0f).minHeight(48.0f);
    const Size constrained = jewel::detail::measureWidget(*widget, Size{200.0f, 200.0f});
    CHECK(constrained.width == 44.0f);
    CHECK(constrained.height == 52.0f);

    // An invisible widget takes no space.
    widget->visible(false);
    CHECK(jewel::detail::measureWidget(*widget, Size{200.0f, 200.0f}) == (Size{}));
    CHECK(widget->desiredSize() == (Size{}));
}

TEST_CASE("Arrange honours alignment inside the slot", "[widget]") {
    Dispatcher dispatcher;
    Ref<FixedSizeWidget> widget(new FixedSizeWidget(dispatcher, Size{40.0f, 10.0f}));
    const jewel::Rect slot{10.0f, 20.0f, 100.0f, 60.0f};

    // The default is Stretch: the slot is filled.
    jewel::detail::measureWidget(*widget, Size{100.0f, 60.0f});
    jewel::detail::arrangeWidget(*widget, slot);
    CHECK(widget->layoutBounds() == slot);
    CHECK(widget->localBounds() == (jewel::Rect{0.0f, 0.0f, 100.0f, 60.0f}));

    widget->horizontalAlignment(HorizontalAlignment::Center)
        .verticalAlignment(VerticalAlignment::Bottom);
    jewel::detail::arrangeWidget(*widget, slot);
    CHECK(widget->layoutBounds().x == 10.0f + (100.0f - 40.0f) * 0.5f);
    CHECK(widget->layoutBounds().y == 20.0f + 60.0f - 10.0f);
    CHECK(widget->layoutBounds().width == 40.0f);
    CHECK(widget->layoutBounds().height == 10.0f);

    widget->horizontalAlignment(HorizontalAlignment::Right)
        .verticalAlignment(VerticalAlignment::Top);
    jewel::detail::arrangeWidget(*widget, slot);
    CHECK(widget->layoutBounds().x == 10.0f + 100.0f - 40.0f);
    CHECK(widget->layoutBounds().y == 20.0f);

    // Stretched widgets larger than the slot are clipped by the slot, not grown.
    widget->horizontalAlignment(HorizontalAlignment::Left);
    jewel::detail::arrangeWidget(*widget, jewel::Rect{0.0f, 0.0f, 20.0f, 60.0f});
    CHECK(widget->layoutBounds().width == 20.0f);
}

TEST_CASE("Hit testing returns the topmost child", "[widget]") {
    Dispatcher dispatcher;
    Ref<StackWidget> panel(new StackWidget(dispatcher));
    Ref<FixedSizeWidget> bottom(new FixedSizeWidget(dispatcher, Size{100.0f, 100.0f}));
    Ref<FixedSizeWidget> top(new FixedSizeWidget(dispatcher, Size{100.0f, 100.0f}));
    panel->add(bottom).add(top);

    jewel::detail::measureWidget(*panel, Size{100.0f, 100.0f});
    jewel::detail::arrangeWidget(*panel, jewel::Rect{0.0f, 0.0f, 100.0f, 100.0f});
    CHECK(top->layoutBounds() == (jewel::Rect{0.0f, 0.0f, 100.0f, 100.0f}));
    CHECK(top->parent() == panel.get());

    const HitTestResult hit = panel->hitTest({50.0f, 50.0f});
    REQUIRE(hit.target.get() != nullptr);
    CHECK(hit.target.get() == top.get());

    // A larger z index wins regardless of declaration order.
    bottom->zIndex(5);
    const HitTestResult stacked = panel->hitTest({50.0f, 50.0f});
    REQUIRE(stacked.target.get() != nullptr);
    CHECK(stacked.target.get() == bottom.get());

    // Outside the panel nothing is hit.
    CHECK_FALSE(panel->hitTest({150.0f, 50.0f}).inside);
}

TEST_CASE("Hit testing respects custom shapes, clips and invisibility", "[widget]") {
    Dispatcher dispatcher;
    Ref<StackWidget> panel(new StackWidget(dispatcher));
    Ref<FixedSizeWidget> child(new FixedSizeWidget(dispatcher, Size{100.0f, 100.0f}));
    Ref<FixedSizeWidget> background(new FixedSizeWidget(dispatcher, Size{100.0f, 100.0f}));
    panel->add(background).add(child);
    jewel::detail::measureWidget(*panel, Size{100.0f, 100.0f});
    jewel::detail::arrangeWidget(*panel, jewel::Rect{0.0f, 0.0f, 100.0f, 100.0f});

    // A hit shape turns the child into a 20x20 square in its top left corner.
    child->hitTestShape(square(20.0f));
    CHECK(panel->hitTest({10.0f, 10.0f}).target.get() == child.get());
    const HitTestResult fallThrough = panel->hitTest({60.0f, 60.0f});
    REQUIRE(fallThrough.target.get() != nullptr);
    CHECK(fallThrough.target.get() == background.get());

    // Making the child pointer transparent removes it from the hit tree.
    child->hitTestVisible(false);
    CHECK(panel->hitTest({10.0f, 10.0f}).target.get() == background.get());
    child->hitTestVisible(true);

    // An invisible child is skipped, unless the caller asks for it.
    child->visible(false);
    CHECK(panel->hitTest({10.0f, 10.0f}).target.get() == background.get());
    HitTestOptions options;
    options.includeInvisible = true;
    CHECK(panel->hitTest({10.0f, 10.0f}, options).target.get() == child.get());
    child->visible(true);

    // Clipping the panel to its bounds rejects points outside it.
    panel->clipToBounds(true);
    CHECK_FALSE(panel->hitTest({150.0f, 10.0f}).inside);

    // A clip shape is evaluated in local coordinates: outside it neither the child
    // nor the parent can be hit.
    panel->clip(square(50.0f));
    CHECK(panel->hitTest({10.0f, 10.0f}).target.get() == child.get());
    CHECK(panel->hitTest({70.0f, 70.0f}).target.get() == nullptr);
}

TEST_CASE("A control that only implements measure and paint works", "[widget]") {
    Dispatcher dispatcher;
    Ref<Gauge> gauge(new Gauge(dispatcher));

    jewel::detail::measureWidget(*gauge, Size{500.0f, 100.0f});
    CHECK(gauge->measureCount == 1);
    CHECK(gauge->desiredSize() == (Size{80.0f, 24.0f}));

    // No arrange override needed: the framework positions the widget in its slot.
    jewel::detail::arrangeWidget(*gauge, jewel::Rect{5.0f, 6.0f, 200.0f, 50.0f});
    CHECK(gauge->layoutBounds() == (jewel::Rect{5.0f, 6.0f, 200.0f, 50.0f}));

    PaintContext context{Size{200.0f, 50.0f}, 2.0f};
    jewel::detail::paintWidget(*gauge, context);
    CHECK(gauge->paintCount == 1);
    CHECK(context.dpiScale() == 2.0f);

    // Painting skips invisible and fully transparent widgets.
    gauge->visible(false);
    jewel::detail::paintWidget(*gauge, context);
    CHECK(gauge->paintCount == 1);
    gauge->visible(true).opacity(0.0f);
    jewel::detail::paintWidget(*gauge, context);
    CHECK(gauge->paintCount == 1);
}

TEST_CASE("Widgets snapshot into elements", "[widget]") {
    Dispatcher dispatcher;
    Ref<StackWidget> panel(new StackWidget(dispatcher));
    Ref<FixedSizeWidget> first(new FixedSizeWidget(dispatcher, Size{10.0f, 10.0f}));
    Ref<FixedSizeWidget> second(new FixedSizeWidget(dispatcher, Size{20.0f, 20.0f}));
    panel->add(first).add(second).key("panel");

    const Element element = static_cast<Element>(*panel);
    REQUIRE(element.isValid());
    CHECK(element.type() == panel->typeId());
    CHECK(element.type() != first->typeId());
    CHECK(element.key() == "panel");
    REQUIRE(element.children().size() == 2);
    CHECK(element.children()[0].type() == first->typeId());
    CHECK(element.children()[1].version() == second->propertyVersion());

    // withKey copies and only changes the key.
    const Element renamed = element.withKey("other");
    CHECK(renamed.key() == "other");
    CHECK(renamed.type() == element.type());
    CHECK(renamed.children().size() == element.children().size());
    CHECK(renamed != element);

    // Version follows the widget's property changes.
    const std::uint64_t version = element.version();
    panel->padding(Thickness::all(2.0f));
    CHECK(static_cast<Element>(*panel).version() == version + 1);

    // A default element describes nothing.
    const Element empty;
    CHECK_FALSE(empty.isValid());
    CHECK_FALSE(empty.type().isValid());
    CHECK(empty.children().empty());
    CHECK(empty.withKey("x").isValid() == false);
}

TEST_CASE("Control properties and behaviors", "[widget]") {
    Dispatcher dispatcher;
    BehaviorLog log;
    Ref<SampleControl> control(new SampleControl(dispatcher));

    CHECK(control->isEnabled());
    CHECK(control->isFocusable());
    control->enabled(false).tabIndex(3).focusable(false);
    CHECK_FALSE(control->isEnabled());
    CHECK(control->tabIndex() == 3);
    CHECK_FALSE(control->isFocusable());

    const auto measure = control->measureVersion();
    control->templateKey("button");
    CHECK(control->templateKey() == "button");
    CHECK(control->measureVersion() == measure + 1);

    // An empty template is no visual tree: nothing is instantiated, so nothing applies.
    control->templateOverride(ControlTemplate{});
    CHECK(control->applyTemplateCount == 0);
    CHECK_FALSE(control->hasTemplateInstance());

    // A real template instantiates once and reports it through onApplyTemplate.
    control->templateOverride(ControlTemplate(Element(jewel::Column())));
    CHECK(control->applyTemplateCount == 1);
    CHECK(control->hasTemplateInstance());

    BehaviorHandle handle = control->attach<LoggingBehavior>(log);
    REQUIRE(handle.isValid());
    CHECK(log.attached == 1);
    CHECK(control->behaviorCount() == 1);

    // One instance per behavior type: a second attach is rejected while one is live.
    CHECK_FALSE(control->attach<LoggingBehavior>(log).isValid());
    CHECK(log.attached == 1);

    control->detach(std::move(handle));
    CHECK(log.detached == 1);
    CHECK(control->behaviorCount() == 0);
    // The handle forgot the attachment when it was handed over.
    CHECK_FALSE(handle.isValid());

    // A handle owns its attachment, so dropping it detaches.
    {
        BehaviorHandle owned = control->attach<LoggingBehavior>(log);
        CHECK(owned.isValid());
        CHECK(control->behaviorCount() == 1);
    }
    CHECK(log.detached == 2);
    CHECK(control->behaviorCount() == 0);

    // Destroying the control detaches whatever is left.
    BehaviorHandle last = control->attach<LoggingBehavior>(log);
    CHECK(last.isValid());
    CHECK(control->behaviorCount() == 1);
    control = nullptr;
    CHECK(log.detached == 3);
    CHECK(log.attached == 3);
}

TEST_CASE("ContentControl stores content until it is mounted", "[widget]") {
    Dispatcher dispatcher;
    Ref<SampleContentControl> control(new SampleContentControl(dispatcher));
    Ref<FixedSizeWidget> child(new FixedSizeWidget(dispatcher, Size{10.0f, 10.0f}));

    CHECK_FALSE(control->content().isValid());
    const auto measure = control->measureVersion();
    control->content(static_cast<Element>(*child));
    CHECK(control->content().isValid());
    CHECK(control->measureVersion() == measure + 1);

    // Without a reconciler the content is not a child yet.
    CHECK(control->children().empty());
    jewel::detail::measureWidget(*control, Size{100.0f, 100.0f});
    CHECK(control->desiredSize() == (Size{0.0f, 0.0f}));

    control->contentTemplate(ControlTemplate{static_cast<Element>(*child)});
    CHECK(control->contentTemplate().isValid());
}

TEST_CASE("ContentControl records a ready made widget without mounting it", "[widget]") {
    Dispatcher dispatcher;
    Ref<SampleContentControl> control(new SampleContentControl(dispatcher));
    Ref<FixedSizeWidget> view(new FixedSizeWidget(dispatcher, Size{40.0f, 20.0f}));

    CHECK_FALSE(control->content().isValid());
    control->content(view);
    // The view is already built, so storing it is all a plain content control can do;
    // mounting is the host's job (a window, a scroller).
    CHECK(control->contentView().get() == view.get());
    CHECK(control->contentView()->refCount() == 2);
    CHECK_FALSE(control->content().isValid());
    CHECK(control->children().empty());

    // The element channel releases the view and stores the element instead.
    control->content(static_cast<Element>(*view));
    CHECK(control->contentView() == nullptr);
    CHECK(control->content().isValid());
    CHECK(view->refCount() == 1);
}

TEST_CASE("Content changes notify the host exactly once per channel", "[widget]") {
    Dispatcher dispatcher;
    Ref<HookContentControl> control(new HookContentControl(dispatcher));
    Ref<FixedSizeWidget> view(new FixedSizeWidget(dispatcher, Size{10.0f, 10.0f}));

    control->content(view);
    CHECK(control->contentChanges == 1);
    control->content(static_cast<Element>(*view));
    CHECK(control->contentChanges == 2);
    control->content(Element{});
    CHECK(control->contentChanges == 3);
}

TEST_CASE("Component requests a rebuild and can be cleared", "[widget]") {
    Dispatcher dispatcher;
    Ref<Counter> counter(new Counter(dispatcher));

    // A fresh component has never built, so it asks for its first pass.
    CHECK(counter->rebuildRequested());
    counter->clearRebuildRequest();
    CHECK_FALSE(counter->rebuildRequested());

    const auto measure = counter->measureVersion();

    counter->setState([&counter] { counter->value += 2; });
    CHECK(counter->value == 2);
    CHECK(counter->rebuildRequested());
    CHECK(counter->buildVersion() == 1);
    CHECK(counter->measureVersion() == measure + 1);

    counter->clearRebuildRequest();
    CHECK_FALSE(counter->rebuildRequested());
    counter->invalidate();
    CHECK(counter->buildVersion() == 2);
}

TEST_CASE("A widget outliving its parent loses the parent link", "[widget]") {
    Dispatcher dispatcher;
    Ref<Widget> child;
    {
        Ref<StackWidget> panel(new StackWidget(dispatcher));
        Ref<FixedSizeWidget> leaf(new FixedSizeWidget(dispatcher, Size{10.0f, 10.0f}));
        child = leaf;
        panel->add(leaf);
        CHECK(leaf->parent() == panel.get());
    }
    CHECK(child->parent() == nullptr);
}
