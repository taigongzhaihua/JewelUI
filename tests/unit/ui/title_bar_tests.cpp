// MD3 title bar (design 05 §7.1.21): caption layout, title fallback, hover/pressed
// feedback and delegation to the hosting window's state/close actions.

#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/style/color_role.hpp>
#include <jewel/ui/controls/title_bar.hpp>
#include <jewel/ui/input.hpp>
#include <jewel/ui/widget.hpp>
#include <jewel/ui/window.hpp>

#include <catch_amalgamated.hpp>

#include <cmath>
#include <optional>
#include <utility>
#include <vector>

#include "graphics/shape_desc.hpp"
#include "ui/input_internal.hpp"
#include "ui/scene_builder.hpp"
#include "ui/widget_internal.hpp"
#include "support/design_guard.hpp"

using jewel::Color;
using jewel::Dispatcher;
using jewel::InputRouter;
using jewel::Point;
using jewel::PointerButton;
using jewel::Rect;
using jewel::Ref;
using jewel::Size;
using jewel::TitleBar;
using jewel::Widget;
using jewel::Window;
using jewel::WindowOptions;
using jewel::WindowState;
using jewel::render::SceneSnapshot;
using jewel::render::ShapeItem;
using jewel::render::ShapePaint;
using jewel::style::ColorRole;
using jewel::style::TitleBarButton;

namespace {

constexpr float kWidth = 400.0f;
constexpr float kHeight = 48.0f;

Ref<TitleBar> makeBar(Dispatcher& dispatcher, std::string title = {}) {
    Ref<TitleBar> bar(new TitleBar(dispatcher));
    if (!title.empty()) {
        bar->title(std::move(title));
    }
    jewel::detail::measureWidget(*bar, Size{kWidth, 200.0f});
    jewel::detail::arrangeWidget(*bar, Rect{0.0f, 0.0f, kWidth, kHeight});
    return bar;
}

SceneSnapshot buildScene(Widget& root) {
    jewel::detail::SceneBuildOptions options;
    options.viewport = {kWidth, kHeight};
    jewel::detail::SceneComposer composer;
    return composer.build(root, options);
}

bool sameColor(const Color& actual, const Color& expected, float margin = 0.002f) {
    return std::abs(actual.r - expected.r) < margin &&
           std::abs(actual.g - expected.g) < margin &&
           std::abs(actual.b - expected.b) < margin &&
           std::abs(actual.a - expected.a) < margin;
}

bool hasFlatFill(const SceneSnapshot& scene, const Color& expected) {
    for (const ShapeItem& item : scene.items) {
        if (item.paint != ShapePaint::Fill) {
            continue;
        }
        if (const std::optional<Color> color = item.brush.flatColor();
            color.has_value() && sameColor(*color, expected)) {
            return true;
        }
    }
    return false;
}

bool hasFlatFillWithAlpha(const SceneSnapshot& scene,
                          const Color& base,
                          float alpha) {
    return hasFlatFill(scene, base.withAlpha(alpha));
}

Point closeCenter() { return Point{kWidth - 23.0f, kHeight * 0.5f}; }

Point maximizeCenter() { return Point{kWidth - 46.0f - 23.0f, kHeight * 0.5f}; }

Point minimizeCenter() { return Point{kWidth - 92.0f - 23.0f, kHeight * 0.5f}; }

Point captionPoint() { return Point{100.0f, kHeight * 0.5f}; }

void click(InputRouter& router, Point point, PointerButton button = PointerButton::Left) {
    router.pointerMove(point);
    router.pointerDown(point, button);
    router.pointerUp(point, button);
}

// 无原生窗口的宿主：窗口状态方法在未显示时只记录状态，足以验证标题栏转发。
struct WindowHost {
    explicit WindowHost(std::string title = "JewelUI") : window(nullptr) {
        WindowOptions options;
        options.title = std::move(title);
        options.width = kWidth;
        options.height = kHeight;
        window = Ref<Window>(new Window(options, dispatcher));
        bar = Ref<TitleBar>(new TitleBar(dispatcher));
        std::vector<Ref<Widget>> children;
        children.push_back(jewel::detail::acquireWidget(bar.get()));
        jewel::detail::WidgetAccess::setChildren(*window, std::move(children));
    }

    void layout() {
        jewel::detail::measureWidget(*window, Size{kWidth, kHeight});
        jewel::detail::arrangeWidget(*window, Rect{0.0f, 0.0f, kWidth, kHeight});
    }

    Dispatcher dispatcher;
    Ref<Window> window;
    Ref<TitleBar> bar;
};

} // namespace

TEST_CASE("A title bar measures its natural width and toggles caption buttons", "[titlebar]") {
    JEWEL_SKIP_UNLESS_MD3();
    Dispatcher dispatcher;
    Ref<TitleBar> bar(new TitleBar(dispatcher));
    CHECK_FALSE(jewel::detail::InputAccess::isFocusable(*bar));

    jewel::detail::measureWidget(*bar, Size{1000.0f, 200.0f});
    CHECK(bar->desiredSize().height == Catch::Approx(kHeight));
    const float emptyWidth = bar->desiredSize().width;

    // 标题参与自然宽度；可用宽度不足时被夹到可用宽。
    bar->title("A rather long JewelUI window title");
    jewel::detail::measureWidget(*bar, Size{1000.0f, 200.0f});
    const float titledWidth = bar->desiredSize().width;
    CHECK(titledWidth > emptyWidth);
    jewel::detail::measureWidget(*bar, Size{120.0f, 200.0f});
    CHECK(bar->desiredSize().width <= Catch::Approx(120.0f));

    // 每个系统按钮固定占 46 DIP：隐藏一个，自然宽度正好少一档。
    bar->title("");
    jewel::detail::measureWidget(*bar, Size{1000.0f, 200.0f});
    const float allButtons = bar->desiredSize().width;
    CHECK(allButtons == Catch::Approx(emptyWidth));
    bar->showMinimize(false);
    jewel::detail::measureWidget(*bar, Size{1000.0f, 200.0f});
    CHECK(bar->desiredSize().width == Catch::Approx(allButtons - 46.0f));
    bar->showMaximize(false);
    jewel::detail::measureWidget(*bar, Size{1000.0f, 200.0f});
    CHECK(bar->desiredSize().width == Catch::Approx(allButtons - 92.0f));
    bar->showClose(false);
    jewel::detail::measureWidget(*bar, Size{1000.0f, 200.0f});
    CHECK(bar->desiredSize().width == Catch::Approx(allButtons - 138.0f));

    // 属性键与手写 setter 走同一条路径。
    bar->setProperty(TitleBar::TitleProperty, std::string("Via key"));
    CHECK(bar->title() == "Via key");
    bar->setProperty(TitleBar::ShowMinimizeProperty, true);
    bar->setProperty(TitleBar::ShowMaximizeProperty, true);
    bar->setProperty(TitleBar::ShowCloseProperty, true);
    CHECK(bar->showMinimize());
    CHECK(bar->showMaximize());
    CHECK(bar->showClose());
}

TEST_CASE("A title bar paints caption hover, close error fill and disabled state", "[titlebar]") {
    JEWEL_SKIP_UNLESS_MD3();
    Dispatcher dispatcher;
    Ref<TitleBar> bar = makeBar(dispatcher, "JewelUI");
    const auto& theme = bar->theme();

    const SceneSnapshot idle = buildScene(*bar);
    CHECK(hasFlatFill(idle, theme.color(ColorRole::SurfaceContainer)));
    CHECK(hasFlatFill(idle, theme.color(ColorRole::OutlineVariant)));
    CHECK_FALSE(hasFlatFill(idle, theme.color(ColorRole::Error)));

    InputRouter router(*bar);

    // 关闭按钮悬停：Error 容器亮起，图标换成 OnError。
    router.pointerMove(closeCenter());
    CHECK(bar->hoveredButton() == TitleBarButton::Close);
    const SceneSnapshot closeHover = buildScene(*bar);
    CHECK(hasFlatFill(closeHover, theme.color(ColorRole::Error)));

    // 按下与抬起：按下态被记录，未在窗口中的点击不会产生副作用。
    router.pointerDown(closeCenter(), PointerButton::Left);
    CHECK(bar->pressedButton() == TitleBarButton::Close);
    router.pointerUp(closeCenter(), PointerButton::Left);
    CHECK(bar->pressedButton() == TitleBarButton::None);
    CHECK(bar->hoveredButton() == TitleBarButton::Close);

    // 移到最大化按钮：关闭按钮回到普通态，最大化按钮出现 8% 悬停状态层。
    router.pointerMove(maximizeCenter());
    CHECK(bar->hoveredButton() == TitleBarButton::Maximize);
    const SceneSnapshot maximizeHover = buildScene(*bar);
    CHECK_FALSE(hasFlatFill(maximizeHover, theme.color(ColorRole::Error)));
    CHECK(hasFlatFillWithAlpha(maximizeHover, theme.color(ColorRole::OnSurface), 0.08f));
    router.pointerDown(maximizeCenter(), PointerButton::Left);
    CHECK(bar->pressedButton() == TitleBarButton::Maximize);
    router.pointerCancel(maximizeCenter());
    CHECK(bar->pressedButton() == TitleBarButton::None);
    CHECK(bar->hoveredButton() == TitleBarButton::None);

    // 标题区不是按钮；离开窗口清掉悬停。
    router.pointerMove(captionPoint());
    CHECK(bar->hoveredButton() == TitleBarButton::None);
    router.pointerMove(minimizeCenter());
    CHECK(bar->hoveredButton() == TitleBarButton::Minimize);
    router.pointerLeave();
    CHECK(bar->hoveredButton() == TitleBarButton::None);

    // 隐藏关闭按钮后，最右侧位置归最大化按钮。
    bar->showClose(false);
    jewel::detail::arrangeWidget(*bar, Rect{0.0f, 0.0f, kWidth, kHeight});
    router.pointerMove(closeCenter());
    CHECK(bar->hoveredButton() == TitleBarButton::Maximize);

    // 禁用时按钮不响应，绘制也不带关闭高亮。
    bar->showClose(true);
    jewel::detail::arrangeWidget(*bar, Rect{0.0f, 0.0f, kWidth, kHeight});
    bar->enabled(false);
    router.pointerLeave();
    router.pointerMove(closeCenter());
    CHECK(bar->hoveredButton() == TitleBarButton::None);
    CHECK_FALSE(hasFlatFill(buildScene(*bar), theme.color(ColorRole::Error)));
}

TEST_CASE("A title bar follows the window title and forwards caption actions", "[titlebar]") {
    WindowHost host("A");
    host.layout();
    REQUIRE(host.bar->layoutBounds().width == Catch::Approx(kWidth));
    REQUIRE(host.bar->layoutBounds().height == Catch::Approx(kHeight));
    CHECK(host.window->state() == WindowState::Normal);

    // 自身标题为空时跟随窗口标题；窗口改标题会弄脏标题栏的测量。
    jewel::detail::measureWidget(*host.bar, Size{1000.0f, 200.0f});
    const float shortWidth = host.bar->desiredSize().width;
    host.window->title("A much longer window title");
    CHECK(host.bar->isMeasureDirty());
    jewel::detail::measureWidget(*host.bar, Size{1000.0f, 200.0f});
    CHECK(host.bar->desiredSize().width > shortWidth);

    // 自身标题非空时不再跟随窗口标题。
    host.bar->title("Fixed");
    jewel::detail::measureWidget(*host.bar, Size{1000.0f, 200.0f});
    const float fixedWidth = host.bar->desiredSize().width;
    host.window->title("An even longer window title than before");
    jewel::detail::measureWidget(*host.bar, Size{1000.0f, 200.0f});
    CHECK(host.bar->desiredSize().width == Catch::Approx(fixedWidth));
    host.layout();

    InputRouter router(*host.window);

    // 最大化按钮：切换状态并重画标题栏（还原图标）。
    const auto paintBefore = host.bar->paintVersion();
    click(router, maximizeCenter());
    CHECK(host.window->state() == WindowState::Maximized);
    CHECK(host.window->isMaximized());
    CHECK(host.bar->paintVersion() > paintBefore);
    click(router, maximizeCenter());
    CHECK(host.window->state() == WindowState::Normal);

    // 最小化与还原。
    click(router, minimizeCenter());
    CHECK(host.window->state() == WindowState::Minimized);
    CHECK(host.window->isMinimized());
    host.window->restore();
    CHECK(host.window->state() == WindowState::Normal);

    // 标题区单击不改变状态；紧接着的第二下算双击，切换最大化。
    click(router, captionPoint());
    CHECK(host.window->state() == WindowState::Normal);
    click(router, captionPoint());
    CHECK(host.window->state() == WindowState::Maximized);
    // 双击之后再来一下只是新一轮单击，不会立刻还原。
    click(router, captionPoint());
    CHECK(host.window->state() == WindowState::Maximized);
    // 按一次系统按钮结束标题区的点击序列，并把窗口还原。
    click(router, maximizeCenter());
    CHECK(host.window->state() == WindowState::Normal);
    // 再双击标题区仍能切换；按钮点击不会残留成双击的一部分。
    click(router, captionPoint());
    click(router, captionPoint());
    CHECK(host.window->state() == WindowState::Maximized);
    click(router, maximizeCenter());
    CHECK(host.window->state() == WindowState::Normal);

    // 右键标题区走系统菜单入口（无原生窗口时安全忽略）。
    router.pointerDown(captionPoint(), PointerButton::Right);
    router.pointerUp(captionPoint(), PointerButton::Right);
    CHECK_FALSE(host.window->isClosed());

    // 禁用时点击不改变状态。
    host.bar->enabled(false);
    click(router, maximizeCenter());
    CHECK(host.window->state() == WindowState::Normal);
    host.bar->enabled(true);

    // 隐藏关闭按钮后，原关闭位置落到了最大化按钮上。
    host.bar->showClose(false);
    host.layout();
    click(router, closeCenter());
    CHECK(host.window->state() == WindowState::Maximized);
    CHECK_FALSE(host.window->isClosed());
}

TEST_CASE("A title bar close button closes the hosting window", "[titlebar]") {
    WindowHost host;
    host.layout();
    InputRouter router(*host.window);

    click(router, closeCenter());
    CHECK(host.window->isClosed());
    CHECK(host.bar->pressedButton() == TitleBarButton::None);
}

TEST_CASE("Window state methods record state before the native window exists", "[titlebar]") {
    Dispatcher dispatcher;
    Window window(WindowOptions{}, dispatcher);
    CHECK(window.state() == WindowState::Normal);
    CHECK_FALSE(window.isMaximized());
    CHECK_FALSE(window.isMinimized());

    window.maximize();
    CHECK(window.state() == WindowState::Maximized);
    CHECK(window.isMaximized());
    window.restore();
    CHECK(window.state() == WindowState::Normal);
    window.minimize();
    CHECK(window.state() == WindowState::Minimized);
    CHECK(window.isMinimized());
    window.toggleMaximize();
    CHECK(window.state() == WindowState::Maximized);
    window.toggleMaximize();
    CHECK(window.state() == WindowState::Normal);
    window.restore();
    CHECK(window.state() == WindowState::Normal);
}
