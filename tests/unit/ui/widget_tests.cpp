#include <jewel/graphics/box_shape.hpp>
#include <jewel/ui/component.hpp>
#include <jewel/ui/content_control.hpp>
#include <jewel/ui/control.hpp>
#include <jewel/ui/controls/stack.hpp>
#include <jewel/ui/element.hpp>
#include <jewel/ui/paint_context.hpp>
#include <jewel/ui/widget.hpp>
#include <jewel/ui/properties.hpp>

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
using jewel::CursorShape;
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

// 只实现测量与绘制的控件，这是自定义控件应被要求的最小集合。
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

    // 再次设置相同的值是空操作，重建的视图因此不会安排任何工作。
    const auto settled = widget->visualVersion();
    widget->opacity(0.5f);
    widget->clipToBounds(true);
    CHECK(widget->visualVersion() == settled);

    // 越界的不透明度会被钳制，并且只计一次变化。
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

    // 身份变化完全不安排布局，只推进元素版本。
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

    // 即使执行布局，也不会访问树之外的任何东西。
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

    // 约束连同内边距一起钳制尺寸。
    widget->maxWidth(40.0f).minHeight(48.0f);
    const Size constrained = jewel::detail::measureWidget(*widget, Size{200.0f, 200.0f});
    CHECK(constrained.width == 44.0f);
    CHECK(constrained.height == 52.0f);

    // 不可见的控件不占空间。
    widget->visible(false);
    CHECK(jewel::detail::measureWidget(*widget, Size{200.0f, 200.0f}) == (Size{}));
    CHECK(widget->desiredSize() == (Size{}));
}

TEST_CASE("Arrange honours alignment inside the slot", "[widget]") {
    Dispatcher dispatcher;
    Ref<FixedSizeWidget> widget(new FixedSizeWidget(dispatcher, Size{40.0f, 10.0f}));
    const jewel::Rect slot{10.0f, 20.0f, 100.0f, 60.0f};

    // 默认是 Stretch：填满槽位。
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

    // 比槽位更大的拉伸控件会被槽位裁剪，而不是把槽位撑大。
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

    // z 索引更大的胜出，与声明顺序无关。
    bottom->zIndex(5);
    const HitTestResult stacked = panel->hitTest({50.0f, 50.0f});
    REQUIRE(stacked.target.get() != nullptr);
    CHECK(stacked.target.get() == bottom.get());

    // 面板之外不会命中任何对象。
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

    // 命中形状把子控件变成位于其左上角的 20x20 方形。
    child->hitTestShape(square(20.0f));
    CHECK(panel->hitTest({10.0f, 10.0f}).target.get() == child.get());
    const HitTestResult fallThrough = panel->hitTest({60.0f, 60.0f});
    REQUIRE(fallThrough.target.get() != nullptr);
    CHECK(fallThrough.target.get() == background.get());

    // 让子控件对指针透明会把它从命中树中移除。
    child->hitTestVisible(false);
    CHECK(panel->hitTest({10.0f, 10.0f}).target.get() == background.get());
    child->hitTestVisible(true);

    // 不可见的子控件会被跳过，除非调用方要求包含它。
    child->visible(false);
    CHECK(panel->hitTest({10.0f, 10.0f}).target.get() == background.get());
    HitTestOptions options;
    options.includeInvisible = true;
    CHECK(panel->hitTest({10.0f, 10.0f}, options).target.get() == child.get());
    child->visible(true);

    // `Hidden` 与 `Collapsed` 对命中测试是同一种"不命中"，区别只在布局。
    child->visibility(jewel::Visibility::Hidden);
    CHECK(panel->hitTest({10.0f, 10.0f}).target.get() == background.get());
    CHECK(panel->hitTest({10.0f, 10.0f}, options).target.get() == child.get());
    child->visibility(jewel::Visibility::Visible);
    CHECK(panel->hitTest({10.0f, 10.0f}).target.get() == child.get());

    // 把面板裁剪到自身边界后，边界外的点不再命中。
    panel->clipToBounds(true);
    CHECK_FALSE(panel->hitTest({150.0f, 10.0f}).inside);

    // 裁剪形状按局部坐标求值：在它之外，子控件与父控件都无法命中。
    panel->clip(square(50.0f));
    CHECK(panel->hitTest({10.0f, 10.0f}).target.get() == child.get());
    CHECK(panel->hitTest({70.0f, 70.0f}).target.get() == nullptr);
}

TEST_CASE("Hit tolerance and part follow the shape geometry", "[widget]") {
    Dispatcher dispatcher;
    Ref<StackWidget> panel(new StackWidget(dispatcher));
    Ref<FixedSizeWidget> background(new FixedSizeWidget(dispatcher, Size{100.0f, 100.0f}));
    Ref<FixedSizeWidget> icon(new FixedSizeWidget(dispatcher, Size{100.0f, 100.0f}));
    panel->add(background).add(icon);
    jewel::detail::measureWidget(*panel, Size{100.0f, 100.0f});
    jewel::detail::arrangeWidget(*panel, jewel::Rect{0.0f, 0.0f, 100.0f, 100.0f});

    // 只有 20x20 的可见形状：形状之外的点落到背景上，而不是图标上。
    icon->hitTestShape(square(20.0f));
    const HitTestResult inside = panel->hitTest({10.0f, 10.0f});
    REQUIRE(inside.target.get() == icon.get());
    CHECK(inside.part == jewel::HitPart::Fill);

    const HitTestResult outside = panel->hitTest({26.0f, 10.0f});
    REQUIRE(outside.target.get() == background.get());
    CHECK(outside.part == jewel::HitPart::Fill);

    // 3 DIP 容差把边界外 3 DIP 内的点纳入命中，并报告为描边部位。
    HitTestOptions wide;
    wide.tolerance = 3.0f;
    const HitTestResult band = panel->hitTest({22.0f, 10.0f}, wide);
    REQUIRE(band.target.get() == icon.get());
    CHECK(band.part == jewel::HitPart::Stroke);
    // 容差之外仍然是背景的。
    CHECK(panel->hitTest({30.0f, 10.0f}, wide).target.get() == background.get());

    // 容差对没有自定义形状的控件只放宽到矩形边界带。
    icon->hitTestShape(jewel::Shape{});
    CHECK(panel->hitTest({101.0f, 50.0f}).target.get() == nullptr);
    const HitTestResult edge = panel->hitTest({101.0f, 50.0f}, wide);
    REQUIRE(edge.target.get() == icon.get());
    CHECK(edge.part == jewel::HitPart::Stroke);
}

TEST_CASE("A control that only implements measure and paint works", "[widget]") {
    Dispatcher dispatcher;
    Ref<Gauge> gauge(new Gauge(dispatcher));

    jewel::detail::measureWidget(*gauge, Size{500.0f, 100.0f});
    CHECK(gauge->measureCount == 1);
    CHECK(gauge->desiredSize() == (Size{80.0f, 24.0f}));

    // 无需重写排列：框架会把控件放进它的槽位。
    jewel::detail::arrangeWidget(*gauge, jewel::Rect{5.0f, 6.0f, 200.0f, 50.0f});
    CHECK(gauge->layoutBounds() == (jewel::Rect{5.0f, 6.0f, 200.0f, 50.0f}));

    PaintContext context{Size{200.0f, 50.0f}, 2.0f};
    jewel::detail::paintWidget(*gauge, context);
    CHECK(gauge->paintCount == 1);
    CHECK(context.dpiScale() == 2.0f);

    // 绘制会跳过不可见与完全透明的控件。
    gauge->visible(false);
    jewel::detail::paintWidget(*gauge, context);
    CHECK(gauge->paintCount == 1);
    gauge->visible(true).opacity(0.0f);
    jewel::detail::paintWidget(*gauge, context);
    CHECK(gauge->paintCount == 1);

    // `Hidden` 也不绘制，但布局空间照旧保留。
    gauge->opacity(1.0f);
    gauge->visibility(jewel::Visibility::Hidden);
    jewel::detail::paintWidget(*gauge, context);
    CHECK(gauge->paintCount == 1);
    jewel::detail::measureWidget(*gauge, Size{500.0f, 100.0f});
    CHECK(gauge->desiredSize() == (Size{80.0f, 24.0f}));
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

    // 派生时只修改键。
    const Element renamed = element | jewel::properties::Key << "other";
    CHECK(renamed.key() == "other");
    CHECK(renamed.type() == element.type());
    CHECK(renamed.children().size() == element.children().size());
    CHECK(renamed != element);

    // 版本随控件的属性变化而推进。
    const std::uint64_t version = element.version();
    panel->padding(Thickness::all(2.0f));
    CHECK(static_cast<Element>(*panel).version() == version + 1);

    // 默认元素不描述任何内容。
    const Element empty;
    CHECK_FALSE(empty.isValid());
    CHECK_FALSE(empty.type().isValid());
    CHECK(empty.children().empty());
    CHECK(Element(empty | jewel::properties::Key << "x").isValid() == false);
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

    // 空模板不构成视觉树：不会实例化任何东西，因此也不会应用任何东西。
    control->templateOverride(ControlTemplate{});
    CHECK(control->applyTemplateCount == 0);
    CHECK_FALSE(control->hasTemplateInstance());

    // 真正的模板只实例化一次，并通过 `onApplyTemplate` 报告。
    control->templateOverride(ControlTemplate(Element(jewel::Column())));
    CHECK(control->applyTemplateCount == 1);
    CHECK(control->hasTemplateInstance());

    BehaviorHandle handle = control->attach<LoggingBehavior>(log);
    REQUIRE(handle.isValid());
    CHECK(log.attached == 1);
    CHECK(control->behaviorCount() == 1);

    // 每种行为类型只能有一个实例：已有实例存活时，第二次挂载会被拒绝。
    CHECK_FALSE(control->attach<LoggingBehavior>(log).isValid());
    CHECK(log.attached == 1);

    control->detach(std::move(handle));
    CHECK(log.detached == 1);
    CHECK(control->behaviorCount() == 0);
    // 句柄在被移交时已经忘掉了这次挂载。
    CHECK_FALSE(handle.isValid());

    // 句柄拥有它的挂载，因此丢弃句柄就会解除挂载。
    {
        BehaviorHandle owned = control->attach<LoggingBehavior>(log);
        CHECK(owned.isValid());
        CHECK(control->behaviorCount() == 1);
    }
    CHECK(log.detached == 2);
    CHECK(control->behaviorCount() == 0);

    // 销毁控件会解除所有剩余的挂载。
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

    // 没有协调器时，内容还不是子控件。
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
    // 视图已经构建完成，普通内容控件只能保存它；
    // 挂载是宿主（窗口、滚动容器）的职责。
    CHECK(control->contentView().get() == view.get());
    CHECK(control->contentView()->refCount() == 2);
    CHECK_FALSE(control->content().isValid());
    CHECK(control->children().empty());

    // 元素通道会释放视图，改为保存元素。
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

    // 新建的组件从未构建过，因此会请求首轮构建。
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

TEST_CASE("Pointer shape inherits down the widget tree", "[widget]") {
    Dispatcher dispatcher;
    // 没有任何控件表态时是箭头。
    Ref<StackWidget> standalone(new StackWidget(dispatcher));
    CHECK(standalone->cursor() == CursorShape::Default);
    CHECK(standalone->effectiveCursor() == CursorShape::Arrow);

    // 祖先表态、子控件不表态：子控件沿用祖先的形状。
    Ref<StackWidget> outer(new StackWidget(dispatcher));
    outer->cursor(CursorShape::IBeam);
    Ref<StackWidget> middle(new StackWidget(dispatcher));
    Ref<FixedSizeWidget> leaf(new FixedSizeWidget(dispatcher, Size{10.0f, 10.0f}));
    middle->add(leaf);
    outer->add(middle);
    CHECK(middle->cursor() == CursorShape::Default);
    CHECK(leaf->cursor() == CursorShape::Default);
    CHECK(leaf->effectiveCursor() == CursorShape::IBeam);

    // 子控件表态就压过祖先，包括"显式要求箭头"这种表态。
    middle->cursor(CursorShape::Hand);
    CHECK(leaf->effectiveCursor() == CursorShape::Hand);
    leaf->cursor(CursorShape::Arrow);
    CHECK(leaf->effectiveCursor() == CursorShape::Arrow);
}
