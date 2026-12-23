// 分裂按钮（设计 05 §7.1.13）：主段与下拉段各自的状态、命中与激活路径。
//
// 用例走真实的 `InputRouter` 与真实的控件树：主段执行动作、下拉段走 `onDropDownActivated()`
// 的统一出口（浮层由窗口打开，这里用探针计次数），按下与松开的落段决定这一次算不算数。

#include <catch_amalgamated.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/style/color_role.hpp>
#include <jewel/style/theme.hpp>
#include <jewel/ui/command.hpp>
#include <jewel/ui/controls/menu.hpp>
#include <jewel/ui/controls/split_button.hpp>
#include <jewel/ui/controls/stack.hpp>
#include <jewel/ui/element.hpp>
#include <jewel/ui/input.hpp>
#include <jewel/ui/paint_context.hpp>
#include <jewel/ui/widget.hpp>

#include <chrono>
#include <cmath>
#include <limits>
#include <optional>
#include <string>
#include <vector>

#include "graphics/shape_desc.hpp"
#include "ui/reconciler.hpp"
#include "ui/widget_internal.hpp"
#include "support/design_guard.hpp"

using jewel::Column;
using jewel::Dispatcher;
using jewel::Element;
using jewel::InputRouter;
using jewel::KeyCode;
using jewel::Menu;
using jewel::MenuItem;
using jewel::Modifier;
using jewel::Point;
using jewel::Ref;
using jewel::SplitButton;
using jewel::Widget;
using jewel::detail::Reconciler;
using jewel::style::ColorRole;

namespace {

constexpr float kUnbounded = std::numeric_limits<float>::infinity();
constexpr float kWidth = 200.0f;
constexpr float kHeight = 40.0f;

// 探针：记下"用户要求展开下拉"的统一出口被叫了几次，其余行为与真实控件完全一致。
class SplitButtonProbe final : public SplitButton {
public:
    using SplitButton::SplitButton;

    int dropDowns = 0;

protected:
    void onDropDownActivated() override {
        ++dropDowns;
        SplitButton::onDropDownActivated();
    }
};

void layout(SplitButton& button, float width = kWidth) {
    jewel::detail::measureWidget(button, jewel::Size{width, 200.0f});
    jewel::detail::arrangeWidget(button, jewel::Rect{0.0f, 0.0f, width, kHeight});
}

// 几何按包的分段走：下拉段固定 48 DIP、缝 2 DIP，其余留给主段。
Point mainPoint(const Widget& widget) {
    const jewel::Rect bounds = widget.layoutBounds();
    return Point{bounds.x + (bounds.width - 50.0f) * 0.5f, bounds.y + bounds.height * 0.5f};
}

Point menuPoint(const Widget& widget) {
    const jewel::Rect bounds = widget.layoutBounds();
    return Point{bounds.x + bounds.width - 24.0f, bounds.y + bounds.height * 0.5f};
}

Point gapPoint(const Widget& widget) {
    const jewel::Rect bounds = widget.layoutBounds();
    return Point{bounds.x + bounds.width - 49.0f, bounds.y + bounds.height * 0.5f};
}

void press(InputRouter& router, KeyCode code, Modifier modifiers = Modifier::None) {
    router.keyDown(code, modifiers, false);
}

std::optional<jewel::Color> flat(const jewel::Brush& brush) { return brush.flatColor(); }

} // namespace

TEST_CASE("A split button measures its two segments from MD3 tokens", "[splitbutton]") {
    JEWEL_SKIP_UNLESS_MD3();
    SplitButton empty;
    jewel::detail::measureWidget(empty, jewel::Size{kUnbounded, kUnbounded});
    // 空标签：主段最小 64 DIP + 缝 2 DIP + 下拉段 48 DIP，高 40 DIP。
    CHECK(empty.desiredSize().width == Catch::Approx(114.0f));
    CHECK(empty.desiredSize().height == Catch::Approx(40.0f));

    SplitButtonProbe button("保存");
    jewel::detail::measureWidget(button, jewel::Size{kUnbounded, kUnbounded});
    CHECK(button.desiredSize().width >= 114.0f);
    CHECK(button.desiredSize().height == Catch::Approx(40.0f));

    // 有界测量不会把宽度报得比最小宽度更小；被挤窄是排列阶段的事。
    SplitButton squeezed("保存");
    jewel::detail::measureWidget(squeezed, jewel::Size{80.0f, 80.0f});
    CHECK(squeezed.desiredSize().width >= 114.0f);
}

TEST_CASE("A split button paints two rounded segments and a dropdown arrow", "[splitbutton]") {
    JEWEL_SKIP_UNLESS_MD3();
    const jewel::Theme theme = jewel::Theme::light();
    Dispatcher dispatcher;
    Ref<SplitButton> control(new SplitButton(dispatcher));
    control->text("保存");
    layout(*control);

    jewel::PaintContext context{jewel::Size{kWidth, kHeight}};
    jewel::detail::paintWidget(*control, context);
    const jewel::DisplayList list = context.finish();

    std::vector<jewel::detail::ShapeDescription> shapes;
    std::vector<jewel::Brush> shapeBrushes;
    std::vector<jewel::Brush> labelBrushes;
    std::size_t borders = 0;
    for (std::size_t index = 0; index < list.size(); ++index) {
        const jewel::PaintCommand& command = list[index];
        if (command.kind == jewel::PaintCommandKind::Shape && !command.stroked &&
            !command.brush.isNone()) {
            shapes.push_back(jewel::detail::describeShape(command.shape));
            shapeBrushes.push_back(command.brush);
        } else if (command.kind == jewel::PaintCommandKind::Border) {
            ++borders;
        } else if (command.kind == jewel::PaintCommandKind::Text) {
            labelBrushes.push_back(command.brush);
        }
    }
    // 填充式：两段容器 + 箭头，恰好一个标签，没有轮廓。
    REQUIRE(shapes.size() == 3);
    REQUIRE(labelBrushes.size() == 1);
    CHECK(borders == 0);

    // 主段占左侧、下拉段占右侧 48 DIP，中间 2 DIP 缝。
    CHECK(shapes[0].localBounds.x == Catch::Approx(0.0f));
    CHECK(shapes[0].localBounds.width == Catch::Approx(150.0f));
    CHECK(shapes[0].localBounds.height == Catch::Approx(40.0f));
    CHECK(shapes[1].localBounds.x == Catch::Approx(152.0f));
    CHECK(shapes[1].localBounds.width == Catch::Approx(48.0f));
    CHECK(shapes[1].localBounds.height == Catch::Approx(40.0f));

    // 外角是 `corner-full`（20 DIP），内角静止是 `extra-small`（4 DIP）。
    CHECK(shapes[0].radii.topLeft == Catch::Approx(20.0f));
    CHECK(shapes[0].radii.bottomLeft == Catch::Approx(20.0f));
    CHECK(shapes[0].radii.topRight == Catch::Approx(4.0f));
    CHECK(shapes[0].radii.bottomRight == Catch::Approx(4.0f));
    CHECK(shapes[1].radii.topRight == Catch::Approx(20.0f));
    CHECK(shapes[1].radii.bottomRight == Catch::Approx(20.0f));
    CHECK(shapes[1].radii.topLeft == Catch::Approx(4.0f));
    CHECK(shapes[1].radii.bottomLeft == Catch::Approx(4.0f));

    // 箭头是实心三角：落在下拉段正中，宽约 9.2、高约 4.6 DIP（22 DIP 的 `arrow_drop_down`）。
    CHECK(shapes[2].localBounds.x >= 152.0f);
    CHECK(shapes[2].localBounds.x + shapes[2].localBounds.width <= Catch::Approx(200.0f));
    CHECK(shapes[2].localBounds.width == Catch::Approx(10.0f * 22.0f / 24.0f).margin(0.05f));
    CHECK(shapes[2].localBounds.height == Catch::Approx(5.0f * 22.0f / 24.0f).margin(0.05f));

    // 容器与标签用主题的填充令牌。
    const std::optional<jewel::Color> container = flat(shapeBrushes[0]);
    REQUIRE(container.has_value());
    const jewel::Color primary = theme.color(ColorRole::Primary);
    CHECK(container->r == Catch::Approx(primary.r));
    CHECK(container->g == Catch::Approx(primary.g));
    CHECK(container->b == Catch::Approx(primary.b));
    const std::optional<jewel::Color> label = flat(labelBrushes[0]);
    REQUIRE(label.has_value());
    const jewel::Color onPrimary = theme.color(ColorRole::OnPrimary);
    CHECK(label->r == Catch::Approx(onPrimary.r));
}

TEST_CASE("A split button maps its variants to the MD3 button tokens", "[splitbutton]") {
    JEWEL_SKIP_UNLESS_MD3();
    const jewel::Theme theme = jewel::Theme::light();
    const auto paint = [](SplitButton& control) {
        layout(control);
        jewel::PaintContext context{jewel::Size{kWidth, kHeight}};
        jewel::detail::paintWidget(control, context);
        return context.finish();
    };
    const auto countCommands = [](const jewel::DisplayList& list, jewel::PaintCommandKind kind) {
        std::size_t count = 0;
        for (std::size_t index = 0; index < list.size(); ++index) {
            if (list[index].kind == kind) {
                ++count;
            }
        }
        return count;
    };
    // 第一块不透明容器形状：抬升式在它前面还有阴影命令。
    const auto firstContainer = [](const jewel::DisplayList& list) -> std::optional<jewel::Color> {
        for (std::size_t index = 0; index < list.size(); ++index) {
            const jewel::PaintCommand& command = list[index];
            if (command.kind == jewel::PaintCommandKind::Shape && !command.stroked &&
                !command.brush.isNone()) {
                return command.brush.flatColor();
            }
        }
        return std::nullopt;
    };

    // 描边式：透明容器（只剩箭头这一块形状）、两段各画一条轮廓。
    Dispatcher dispatcher;
    Ref<SplitButton> outlined(new SplitButton(dispatcher));
    outlined->text("保存");
    outlined->variant("outlined");
    const jewel::DisplayList outlinedList = paint(*outlined);
    CHECK(countCommands(outlinedList, jewel::PaintCommandKind::Border) == 2);
    CHECK(countCommands(outlinedList, jewel::PaintCommandKind::Shape) == 1);

    // 色调式与抬升式换的是容器令牌。
    Ref<SplitButton> tonal(new SplitButton(dispatcher));
    tonal->text("保存");
    tonal->variant("tonal");
    const jewel::DisplayList tonalList = paint(*tonal);
    const std::optional<jewel::Color> tonalContainer = firstContainer(tonalList);
    REQUIRE(tonalContainer.has_value());
    const jewel::Color secondaryContainer = theme.color(ColorRole::SecondaryContainer);
    CHECK(tonalContainer->r == Catch::Approx(secondaryContainer.r));

    Ref<SplitButton> elevated(new SplitButton(dispatcher));
    elevated->text("保存");
    elevated->variant("elevated");
    const jewel::DisplayList elevatedList = paint(*elevated);
    const std::optional<jewel::Color> elevatedContainer = firstContainer(elevatedList);
    REQUIRE(elevatedContainer.has_value());
    const jewel::Color surfaceLow = theme.color(ColorRole::SurfaceContainerLow);
    CHECK(elevatedContainer->r == Catch::Approx(surfaceLow.r));

    // 不认识的名字与空串落到默认的填充式。
    Ref<SplitButton> unknown(new SplitButton(dispatcher));
    unknown->variant("does-not-exist");
    const jewel::DisplayList unknownList = paint(*unknown);
    const std::optional<jewel::Color> unknownContainer = firstContainer(unknownList);
    REQUIRE(unknownContainer.has_value());
    const jewel::Color primary = theme.color(ColorRole::Primary);
    CHECK(unknownContainer->r == Catch::Approx(primary.r));
}

TEST_CASE("A disabled split button fades both segments and ignores input", "[splitbutton]") {
    JEWEL_SKIP_UNLESS_MD3();
    const jewel::Theme theme = jewel::Theme::light();
    Dispatcher dispatcher;
    SplitButtonProbe button("保存");
    int clicks = 0;
    button.onClick([&clicks](const jewel::RoutedEventArgs&) { ++clicks; });
    button.enabled(false);
    layout(button);

    jewel::PaintContext context{jewel::Size{kWidth, kHeight}};
    jewel::detail::paintWidget(button, context);
    const jewel::DisplayList list = context.finish();
    std::vector<jewel::Brush> brushes;
    for (std::size_t index = 0; index < list.size(); ++index) {
        const jewel::PaintCommand& command = list[index];
        if (command.kind == jewel::PaintCommandKind::Shape && !command.brush.isNone()) {
            brushes.push_back(command.brush);
        } else if (command.kind == jewel::PaintCommandKind::Text) {
            brushes.push_back(command.brush);
        }
    }
    REQUIRE(!brushes.empty());
    const std::optional<jewel::Color> container = flat(brushes.front());
    REQUIRE(container.has_value());
    const jewel::Color onSurface = theme.color(ColorRole::OnSurface);
    CHECK(container->r == Catch::Approx(onSurface.r));
    CHECK(container->a == Catch::Approx(0.12f).margin(0.01f));
    const std::optional<jewel::Color> content = flat(brushes.back());
    REQUIRE(content.has_value());
    CHECK(content->a == Catch::Approx(0.38f).margin(0.01f));

    InputRouter router(button);
    router.pointerMove(mainPoint(button));
    router.pointerDown(mainPoint(button));
    router.pointerUp(mainPoint(button));
    router.pointerMove(menuPoint(button));
    router.pointerDown(menuPoint(button));
    router.pointerUp(menuPoint(button));
    // 禁用控件可能拿不到焦点；拿得到也必须什么都不做。
    router.focus().focus(button);
    press(router, KeyCode::Enter);
    press(router, KeyCode::Space);
    press(router, KeyCode::Down);
    press(router, KeyCode::F4);
    CHECK(clicks == 0);
    CHECK(button.dropDowns == 0);

    // 禁用的分裂按钮不提供下拉浮层。
    Ref<Menu> menu(new Menu(dispatcher));
    Ref<MenuItem> saveAs(new MenuItem(dispatcher));
    saveAs->label("另存为");
    menu->items({saveAs});
    button.flyout(menu);
    CHECK(jewel::detail::WidgetAccess::flyoutForOpening(button) == nullptr);
}

TEST_CASE("A split button runs the main action when pressed and released on the main segment",
          "[splitbutton]") {
    SplitButtonProbe button("保存");
    int clicks = 0;
    button.onClick([&clicks](const jewel::RoutedEventArgs&) { ++clicks; });
    layout(button);

    InputRouter router(button);
    router.pointerMove(mainPoint(button));
    CHECK(button.commonState() == SplitButton::CommonState::PointerOver);
    router.pointerDown(mainPoint(button));
    CHECK(button.commonState() == SplitButton::CommonState::Pressed);
    CHECK(button.dropDowns == 0);
    router.pointerUp(mainPoint(button));
    CHECK(clicks == 1);
    CHECK(button.dropDowns == 0);
    CHECK(button.commonState() == SplitButton::CommonState::PointerOver);

    // 程序化调用与键盘激活是同一个主动作出口。
    button.performClick();
    CHECK(clicks == 2);
    CHECK(button.dropDowns == 0);

    // 按下被取消（松手在窗口外、Esc、窗口失活）：这一下不算数。
    router.pointerMove(mainPoint(button));
    router.pointerDown(mainPoint(button));
    router.pointerCancel(mainPoint(button));
    CHECK(clicks == 2);
    CHECK(button.commonState() == SplitButton::CommonState::Normal);
}

TEST_CASE("A split button opens its dropdown only when pressed and released on the arrow segment",
          "[splitbutton]") {
    JEWEL_SKIP_UNLESS_MD3();
    SplitButtonProbe button("保存");
    int clicks = 0;
    button.onClick([&clicks](const jewel::RoutedEventArgs&) { ++clicks; });
    layout(button);

    InputRouter router(button);
    router.pointerMove(menuPoint(button));
    router.pointerDown(menuPoint(button));
    router.pointerUp(menuPoint(button));
    CHECK(button.dropDowns == 1);
    CHECK(clicks == 0);

    // 2 DIP 缝隙里的点归右侧的下拉段（半开区间，与分段按钮的分隔线同一条规则）。
    router.pointerMove(gapPoint(button));
    router.pointerDown(gapPoint(button));
    router.pointerUp(gapPoint(button));
    CHECK(button.dropDowns == 2);
    CHECK(clicks == 0);

    // 按下与松开不在同一段：既不触发主动作，也不展开下拉。
    router.pointerMove(mainPoint(button));
    router.pointerDown(mainPoint(button));
    router.pointerMove(menuPoint(button));
    router.pointerUp(menuPoint(button));
    CHECK(clicks == 0);
    CHECK(button.dropDowns == 2);

    router.pointerMove(menuPoint(button));
    router.pointerDown(menuPoint(button));
    router.pointerMove(mainPoint(button));
    router.pointerUp(mainPoint(button));
    CHECK(clicks == 0);
    CHECK(button.dropDowns == 2);

    // 松在控件外同样不算数。
    router.pointerMove(menuPoint(button));
    router.pointerDown(menuPoint(button));
    router.pointerUp(Point{kWidth + 20.0f, kHeight * 0.5f});
    CHECK(button.dropDowns == 2);
}

TEST_CASE("A split button keyboard activates the main segment and opens the dropdown with its keys",
          "[splitbutton]") {
    SplitButtonProbe button("保存");
    int clicks = 0;
    button.onClick([&clicks](const jewel::RoutedEventArgs&) { ++clicks; });
    layout(button);

    InputRouter router(button);
    REQUIRE(router.focus().focus(button));
    CHECK(button.isFocused());
    CHECK(button.focusState() == SplitButton::FocusState::Focused);

    press(router, KeyCode::Enter);
    press(router, KeyCode::Space);
    CHECK(clicks == 2);
    CHECK(button.dropDowns == 0);

    press(router, KeyCode::Down);
    press(router, KeyCode::Down, Modifier::Alt);
    press(router, KeyCode::F4);
    CHECK(button.dropDowns == 3);
    CHECK(clicks == 2);
}

TEST_CASE("A split button exposes its flyout and survives the element snapshot", "[splitbutton]") {
    Dispatcher dispatcher;
    Ref<Menu> menu(new Menu(dispatcher));
    Ref<MenuItem> saveAs(new MenuItem(dispatcher));
    saveAs->label("另存为");
    Ref<MenuItem> exportPdf(new MenuItem(dispatcher));
    exportPdf->label("导出 PDF");
    menu->items({saveAs, exportPdf});

    SplitButtonProbe button("保存");
    layout(button);
    CHECK(jewel::detail::WidgetAccess::flyoutForOpening(button) == nullptr);
    button.flyout(menu);
    CHECK(jewel::detail::WidgetAccess::flyoutForOpening(button).get() == menu.get());
    CHECK_FALSE(button.isOpen());

    // 再打开一次由窗口判成收起，`onFlyoutChanged` 更新展开态。
    jewel::detail::WidgetAccess::flyoutChanged(button, true);
    CHECK(button.isOpen());
    jewel::detail::WidgetAccess::flyoutChanged(button, false);
    CHECK_FALSE(button.isOpen());

    // 指针点箭头段在有浮层时也走同一个出口，不触达主动作。
    int clicks = 0;
    button.onClick([&clicks](const jewel::RoutedEventArgs&) { ++clicks; });
    InputRouter router(button);
    router.pointerMove(menuPoint(button));
    router.pointerDown(menuPoint(button));
    router.pointerUp(menuPoint(button));
    CHECK(button.dropDowns == 1);
    CHECK(clicks == 0);

    // 元素快照带主段文本、样式名、点击命令与浮层。
    int fired = 0;
    Reconciler reconciler;
    Ref<Widget> root = reconciler.mount(
        Column().children({Element(SplitButton("保存"))
                               .withProperty(SplitButton::TextProperty, std::string("另存为"))
                               .withProperty(SplitButton::VariantProperty, std::string("tonal"))
                               .withProperty(Widget::FlyoutProperty, Ref<Widget>(menu))
                               .withCommand(jewel::Command([&fired] { ++fired; }))}),
        dispatcher);
    REQUIRE(root);
    jewel::detail::measureWidget(*root, jewel::Size{kWidth, 120.0f});
    jewel::detail::arrangeWidget(*root, jewel::Rect{0.0f, 0.0f, kWidth, 120.0f});
    REQUIRE(root->children().size() == 1);
    auto* mounted = dynamic_cast<SplitButton*>(root->children()[0].get());
    REQUIRE(mounted != nullptr);
    CHECK(mounted->text() == "另存为");
    CHECK(mounted->variant() == "tonal");
    CHECK(mounted->flyout().get() == menu.get());

    // 声明式命令挂在主动作上：点主段跑命令，点箭头段不跑。
    InputRouter mountedRouter(*root);
    const jewel::Rect box = mounted->layoutBounds();
    const Point main{box.x + (box.width - 50.0f) * 0.5f, box.y + box.height * 0.5f};
    const Point arrow{box.x + box.width - 24.0f, box.y + box.height * 0.5f};
    mountedRouter.pointerMove(main);
    mountedRouter.pointerDown(main);
    mountedRouter.pointerUp(main);
    CHECK(fired == 1);
    mountedRouter.pointerMove(arrow);
    mountedRouter.pointerDown(arrow);
    mountedRouter.pointerUp(arrow);
    CHECK(fired == 1);
}

