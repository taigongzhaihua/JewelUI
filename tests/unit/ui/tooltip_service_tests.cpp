// TooltipService：附加属性配置、悬停/焦点触发、显示延迟、自动收起与窗口清理。

#include <catch_amalgamated.hpp>
#include <jewel/core/frame_clock.hpp>
#include <jewel/core/result.hpp>
#include <jewel/ui/controls/button.hpp>
#include <jewel/ui/controls/stack.hpp>
#include <jewel/ui/element.hpp>
#include <jewel/ui/popup.hpp>
#include <jewel/ui/tooltip_service.hpp>
#include <jewel/ui/widget.hpp>
#include <jewel/ui/window.hpp>

#include "ui/input_internal.hpp"
#include "ui/internal.hpp"
#include "ui/reconciler.hpp"
#include "ui/tooltip_internal.hpp"
#include "ui/widget_internal.hpp"

#include <chrono>
#include <string>
#include <vector>
#include "support/design_guard.hpp"

using jewel::Button;
using jewel::Column;
using jewel::Dispatcher;
using jewel::Element;
using jewel::FrameClock;
using jewel::FrameTimePoint;
using jewel::InputRouter;
using jewel::PopupPlacement;
using jewel::Point;
using jewel::Rect;
using jewel::Ref;
using jewel::TooltipOptions;
using jewel::TooltipService;
using jewel::TooltipTrigger;
using jewel::Widget;
using jewel::Window;
using jewel::WindowOptions;

using namespace std::chrono_literals;

namespace {

struct HostServicesGuard {
    jewel::detail::HostServices services;
    explicit HostServicesGuard(TooltipService& service) {
        services.tooltips = &service;
        jewel::detail::setHostServices(&services);
    }
    ~HostServicesGuard() { jewel::detail::setHostServices(nullptr); }
    HostServicesGuard(const HostServicesGuard&) = delete;
    HostServicesGuard& operator=(const HostServicesGuard&) = delete;
};

void layoutWindow(Window& window, float width = 400.0f, float height = 300.0f) {
    jewel::detail::measureWidget(window, jewel::Size{width, height});
    jewel::detail::arrangeWidget(window, Rect{0.0f, 0.0f, width, height});
}

Point centreOf(const Widget& widget) {
    const Rect bounds = widget.boundsInRoot();
    return Point{bounds.x + bounds.width * 0.5f, bounds.y + bounds.height * 0.5f};
}

} // namespace

TEST_CASE("Tooltip attached properties round-trip strings enums and timings",
          "[tooltipservice]") {
    Dispatcher dispatcher;
    jewel::detail::Reconciler reconciler;

    TooltipOptions options;
    options.text = "删除所选项目";
    options.placement = PopupPlacement::Above;
    options.trigger = TooltipTrigger::HoverOrFocus;
    options.showDelay = 250ms;
    options.duration = 1200ms;
    options.gap = 8.0f;
    options.constrainToOwner = true;

    const Element tree =
        Column().children({TooltipService::attach(Element(Button("删除")), options)});
    Ref<Widget> root = reconciler.mount(tree, dispatcher);
    REQUIRE(root != nullptr);
    REQUIRE(root->children().size() == 1);
    auto* button = dynamic_cast<Button*>(root->children()[0].get());
    REQUIRE(button != nullptr);

    const TooltipOptions read = TooltipService::optionsOf(*button);
    CHECK(read.text == "删除所选项目");
    CHECK(read.placement == PopupPlacement::Above);
    CHECK(read.trigger == TooltipTrigger::HoverOrFocus);
    CHECK(read.showDelay == 250ms);
    CHECK(read.duration == 1200ms);
    CHECK(read.gap == Catch::Approx(8.0f));
    CHECK(read.constrainToOwner);

    // 旧的 `Widget::tooltip()` 文字作为兼容回退，其余参数取默认值。
    Button legacy;
    legacy.tooltip("旧提示");
    const TooltipOptions fallback = TooltipService::optionsOf(legacy);
    CHECK(fallback.text == "旧提示");
    CHECK(fallback.placement == PopupPlacement::Below);
    CHECK(fallback.trigger == TooltipTrigger::Hover);
    CHECK(fallback.showDelay == TooltipService::kDefaultShowDelay);
    CHECK(fallback.duration == 0ms);
    CHECK(fallback.gap == Catch::Approx(TooltipService::kDefaultGap));
    CHECK_FALSE(fallback.constrainToOwner);

    // 字符串附加属性可写、可读、可比较；重复写入相同值不会造成失效。
    TooltipService::attach(*button, options);
    button->setProperty(TooltipService::TextProperty, std::string("新提示"));
    CHECK(button->getProperty(TooltipService::TextProperty) == "新提示");
    const auto measure = button->measureVersion();
    button->setProperty(TooltipService::GapProperty, 8.0f);
    CHECK(button->measureVersion() == measure);
    CHECK(TooltipService::optionsOf(*button).text == "新提示");
}

TEST_CASE("Hovering a control with an attached tooltip shows it after the configured delay",
          "[tooltipservice]") {
    JEWEL_SKIP_UNLESS_MD3();
    Dispatcher dispatcher;
    Ref<Window> window(new Window(WindowOptions{}, dispatcher));
    TooltipService service;
    HostServicesGuard host(service);

    Ref<Button> button(new Button("保存"));
    TooltipService::attach(
        *button,
        TooltipOptions{.text = "保存文件", .placement = PopupPlacement::Above,
                       .showDelay = 300ms});
    jewel::detail::WidgetAccess::setChildren(*window, {button});
    layoutWindow(*window);
    REQUIRE(service.currentOptions(*window) == nullptr);

    InputRouter* router = jewel::detail::InputAccess::router(*window);
    REQUIRE(router != nullptr);
    router->pointerMove(centreOf(*button));
    CHECK_FALSE(service.isShowing(*window));
    REQUIRE(service.currentOptions(*window) != nullptr);
    CHECK(service.currentOptions(*window)->text == "保存文件");

    service.tick(FrameClock::now() + 200ms);
    CHECK_FALSE(service.isShowing(*window));
    service.tick(FrameClock::now() + 400ms);
    CHECK(service.isShowing(*window));
    REQUIRE(service.currentOptions(*window) != nullptr);
    CHECK(service.currentOptions(*window)->text == "保存文件");
    CHECK(service.currentOptions(*window)->placement == PopupPlacement::Above);

    // 指针移开：悬停触发的提示条收起。
    router->pointerMove(Point{390.0f, 290.0f});
    CHECK_FALSE(service.isShowing(*window));
    CHECK(service.currentOptions(*window) == nullptr);
}

TEST_CASE("Pending tooltips recheck the target and options at the original deadline",
          "[tooltipservice]") {
    JEWEL_SKIP_UNLESS_MD3();
    Dispatcher dispatcher;
    Ref<Window> window(new Window(WindowOptions{}, dispatcher));
    TooltipService service;
    HostServicesGuard host(service);
    Ref<Button> button(new Button("保存"));
    TooltipService::attach(*button, TooltipOptions{.text = "原提示", .showDelay = 300ms});
    jewel::detail::WidgetAccess::setChildren(*window, {button});
    layoutWindow(*window);
    jewel::detail::TooltipAccess::hoverChanged(service, *window, button.get());
    REQUIRE(service.currentOptions(*window) != nullptr);
    const auto start = FrameClock::now();
    SECTION("latest text and timing without restarting the wait") {
        button->setProperty(TooltipService::TextProperty, std::string("新提示"));
        button->setProperty(TooltipService::ShowDelayProperty, 2000ms);
        button->setProperty(TooltipService::DurationProperty, 100ms);
        service.tick(start + 400ms);
        REQUIRE(service.isShowing(*window));
        CHECK(service.currentOptions(*window)->text == "新提示");
        service.tick(start + 550ms);
        CHECK_FALSE(service.isShowing(*window));
    }
    SECTION("hover no longer enabled") {
        button->setProperty(TooltipService::TriggerProperty, TooltipTrigger::Focus);
        service.tick(start + 400ms);
        CHECK(service.currentOptions(*window) == nullptr);
    }
    SECTION("a removed focus declaration cannot show its old text") {
        jewel::detail::TooltipAccess::hoverChanged(service, *window, nullptr);
        button->setProperty(TooltipService::TriggerProperty, TooltipTrigger::Focus);
        jewel::detail::TooltipAccess::focusChanged(service, *window, button.get());
        REQUIRE(service.currentOptions(*window) != nullptr);
        button->clearAttached(TooltipService::TextProperty);
        service.tick(FrameClock::now() + 400ms);
        CHECK(service.currentOptions(*window) == nullptr);
    }
    SECTION("retained widget no longer belongs to the window") {
        jewel::detail::WidgetAccess::setChildren(*window, {});
        service.tick(start + 400ms);
        CHECK(service.currentOptions(*window) == nullptr);
    }
}

TEST_CASE("Focus and hover triggers follow the configured trigger mask", "[tooltipservice]") {
    Dispatcher dispatcher;
    Ref<Window> window(new Window(WindowOptions{}, dispatcher));
    TooltipService service;
    HostServicesGuard host(service);

    TooltipOptions hoverOptions;
    hoverOptions.text = "仅悬停";
    hoverOptions.showDelay = 0ms;
    TooltipOptions focusOptions;
    focusOptions.text = "仅焦点";
    focusOptions.trigger = TooltipTrigger::Focus;
    focusOptions.showDelay = 100ms;
    jewel::detail::Reconciler reconciler;
    Ref<Widget> root = reconciler.mount(
        Column().children({
            TooltipService::attach(Element(Button("悬停")), hoverOptions),
            TooltipService::attach(Element(Button("焦点")), focusOptions),
        }),
        dispatcher);
    REQUIRE(root != nullptr);
    REQUIRE(root->children().size() == 2);
    auto* hoverOnly = dynamic_cast<Button*>(root->children()[0].get());
    auto* focusOnly = dynamic_cast<Button*>(root->children()[1].get());
    REQUIRE(hoverOnly != nullptr);
    REQUIRE(focusOnly != nullptr);
    jewel::detail::WidgetAccess::setChildren(*window, {root});
    layoutWindow(*window);

    InputRouter* router = jewel::detail::InputAccess::router(*window);
    REQUIRE(router != nullptr);

    // 仅有悬停触发条件的提示条不因焦点显示。
    REQUIRE(router->focus().focus(*hoverOnly));
    service.tick(FrameClock::now() + 1s);
    CHECK_FALSE(service.isShowing(*window));

    // 焦点触发：延迟到达后显示。
    REQUIRE(router->focus().focus(*focusOnly));
    const FrameTimePoint focusBase = FrameClock::now();
    service.tick(focusBase + 40ms);
    CHECK_FALSE(service.isShowing(*window));
    service.tick(focusBase + 160ms);
    CHECK(service.isShowing(*window));
    REQUIRE(service.currentOptions(*window) != nullptr);
    CHECK(service.currentOptions(*window)->text == "仅焦点");

    service.hide(*window);
    CHECK_FALSE(service.isShowing(*window));

    // 悬停有自己触发条件的提示条：悬停优先于焦点。
    router->pointerMove(centreOf(*hoverOnly));
    CHECK(service.isShowing(*window));
    REQUIRE(service.currentOptions(*window) != nullptr);
    CHECK(service.currentOptions(*window)->text == "仅悬停");

    // 离开悬停回到焦点锚点：焦点提示条重新等待延迟。
    router->pointerMove(Point{390.0f, 290.0f});
    CHECK_FALSE(service.isShowing(*window));
    service.tick(FrameClock::now() + 150ms);
    CHECK(service.isShowing(*window));
    REQUIRE(service.currentOptions(*window) != nullptr);
    CHECK(service.currentOptions(*window)->text == "仅焦点");
}

TEST_CASE("A tooltip with duration hides itself and dismiss suppresses the same anchor",
          "[tooltipservice]") {
    JEWEL_SKIP_UNLESS_MD3();
    Dispatcher dispatcher;
    Ref<Window> window(new Window(WindowOptions{}, dispatcher));
    TooltipService service;
    HostServicesGuard host(service);

    Ref<Button> button(new Button("操作"));
    TooltipService::attach(
        *button,
        TooltipOptions{.text = "有驻留时间", .showDelay = 0ms, .duration = 500ms});
    jewel::detail::WidgetAccess::setChildren(*window, {button});
    layoutWindow(*window);

    InputRouter* router = jewel::detail::InputAccess::router(*window);
    REQUIRE(router != nullptr);
    router->pointerMove(centreOf(*button));
    CHECK(service.isShowing(*window));
    const FrameTimePoint shownAt = FrameClock::now();
    service.tick(shownAt + 300ms);
    CHECK(service.isShowing(*window));
    service.tick(shownAt + 600ms);
    CHECK_FALSE(service.isShowing(*window));

    // 离开再进入：重新显示。
    router->pointerMove(Point{390.0f, 290.0f});
    router->pointerMove(centreOf(*button));
    CHECK(service.isShowing(*window));

    // dismiss 收起并抑制同一锚点；指针离开之前不会再次弹出。
    service.dismiss(*window);
    CHECK_FALSE(service.isShowing(*window));
    router->pointerMove(centreOf(*button));
    service.tick(FrameClock::now() + 1s);
    CHECK_FALSE(service.isShowing(*window));

    // 离开之后抑制解除，再进入重新显示。
    router->pointerMove(Point{390.0f, 290.0f});
    router->pointerMove(centreOf(*button));
    CHECK(service.isShowing(*window));
}

TEST_CASE("Manual tooltips auto-hide, hide and stay exclusive across windows",
          "[tooltipservice]") {
    Dispatcher dispatcher;
    Ref<Window> first(new Window(WindowOptions{}, dispatcher));
    Ref<Window> second(new Window(WindowOptions{}, dispatcher));
    TooltipService service;
    HostServicesGuard host(service);

    Ref<Button> buttonA(new Button("A"));
    Ref<Button> buttonB(new Button("B"));
    jewel::detail::WidgetAccess::setChildren(*first, {buttonA});
    jewel::detail::WidgetAccess::setChildren(*second, {buttonB});
    layoutWindow(*first);
    layoutWindow(*second);

    service.show(*first, *buttonA, TooltipOptions{.text = "手动", .duration = 200ms});
    CHECK(service.isShowing(*first));
    REQUIRE(service.currentOptions(*first) != nullptr);
    CHECK(service.currentOptions(*first)->text == "手动");
    const FrameTimePoint base = FrameClock::now();
    service.tick(base + 100ms);
    CHECK(service.isShowing(*first));
    service.tick(base + 250ms);
    CHECK_FALSE(service.isShowing(*first));

    // 第二个窗口手动显示时，第一个窗口的提示条让位。
    service.show(*first, *buttonA, TooltipOptions{.text = "常驻"});
    CHECK(service.isShowing(*first));
    service.show(*second, *buttonB, TooltipOptions{.text = "新窗口"});
    CHECK_FALSE(service.isShowing(*first));
    CHECK(service.isShowing(*second));
    REQUIRE(service.currentOptions(*second) != nullptr);
    CHECK(service.currentOptions(*second)->text == "新窗口");

    service.hideAll();
    CHECK_FALSE(service.isShowing(*first));
    CHECK_FALSE(service.isShowing(*second));

    // 隐藏与关闭窗口都清理对应状态。
    service.show(*second, *buttonB, TooltipOptions{.text = "清理"});
    CHECK(service.isShowing(*second));
    second->hide();
    CHECK_FALSE(service.isShowing(*second));
    CHECK(service.currentOptions(*second) == nullptr);

    service.show(*first, *buttonA, TooltipOptions{.text = "关闭清理"});
    CHECK(service.isShowing(*first));
    first->close();
    CHECK_FALSE(service.isShowing(*first));
    CHECK(service.currentOptions(*first) == nullptr);
    CHECK_THROWS_AS(service.show(*first, *buttonA, TooltipOptions{.text = "太晚"}),
                    jewel::Error);
}

TEST_CASE("Tooltip trigger from an ancestor control resolves the nearest tooltip",
          "[tooltipservice]") {
    JEWEL_SKIP_UNLESS_MD3();
    Dispatcher dispatcher;
    Ref<Window> window(new Window(WindowOptions{}, dispatcher));
    TooltipService service;
    HostServicesGuard host(service);

    jewel::detail::Reconciler reconciler;
    TooltipOptions outerOptions;
    outerOptions.text = "祖先提示";
    outerOptions.showDelay = 0ms;
    TooltipOptions innerOptions;
    innerOptions.text = "内部提示";
    innerOptions.showDelay = 0ms;
    Ref<Widget> root =
        reconciler.mount(Column().children({TooltipService::attach(Element(Button("子")),
                                                                   innerOptions)}),
                         dispatcher);
    REQUIRE(root != nullptr);
    REQUIRE(root->children().size() == 1);
    TooltipService::attach(*root, outerOptions);
    jewel::detail::WidgetAccess::setChildren(*window, {root});
    layoutWindow(*window);

    InputRouter* router = jewel::detail::InputAccess::router(*window);
    REQUIRE(router != nullptr);
    Widget* child = root->children()[0].get();
    router->pointerMove(centreOf(*child));
    CHECK(service.isShowing(*window));
    REQUIRE(service.currentOptions(*window) != nullptr);
    CHECK(service.currentOptions(*window)->text == "内部提示");

    // 去掉子控件的提示后，最近的带提示祖先（列容器）接手。
    TooltipService::attach(*child, TooltipOptions{});
    child->setProperty(TooltipService::TextProperty, std::string{});
    router->pointerMove(Point{2.0f, 2.0f});
    router->pointerMove(centreOf(*child));
    CHECK(service.isShowing(*window));
    REQUIRE(service.currentOptions(*window) != nullptr);
    CHECK(service.currentOptions(*window)->text == "祖先提示");
}
