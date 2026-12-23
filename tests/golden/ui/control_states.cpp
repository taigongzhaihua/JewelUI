// 控件交互状态的黄金检查（设计 05 §7.1，S4.7）。
//
// 状态来自路由器（悬停、捕获）与焦点管理器，因此用例真的驱动输入，而不是往控件里塞一个
// "假装悬停"的标志。捕获期间悬停被冻结在捕获目标上（这是既有语义），所以悬停与按下
// 分成两帧：同一棵树上，指针先停在按钮上，再按下去。
//
// 断言覆盖框架保证的三处差别，以及按钮自己的绘制：禁用改用中性的容器色（色度显著下降），
// 焦点在容器**外面** 3.5 DIP 处画一圈 `secondary` 环，悬停叠 8% 蒙版，按下则长出一层水波纹
// （按压点为中心、径向渐变的软边）。按下还会把键盘焦点交回窗口，因此第二帧里焦点环消失。
// 测试树里没有窗口，控件拿不到动画时钟，过渡值因此直接落到终点，同一帧就能量到最终画面。

#include <catch_amalgamated.hpp>

#include <jewel/animation/scheduler.hpp>
#include <jewel/graphics/svg_document.hpp>
#include <jewel/style/color_role.hpp>
#include <jewel/style/theme.hpp>
#include <jewel/ui/controls/border.hpp>
#include <jewel/ui/controls/button.hpp>
#include <jewel/ui/controls/icon_button.hpp>
#include <jewel/ui/controls/stack.hpp>
#include <jewel/ui/controls/toggle_button.hpp>
#include <jewel/ui/controls/toggle_switch.hpp>
#include <jewel/ui/controls/vector_image.hpp>
#include <jewel/ui/element.hpp>
#include <jewel/ui/input.hpp>
#include <jewel/ui/widget.hpp>

#include "support/design_guard.hpp"
#include "support/golden_fixture.hpp"
#include "ui/reconciler.hpp"
#include "ui/scene_builder.hpp"
#include "ui/widget_factory.hpp"

namespace {

using namespace jewel::golden;

using jewel::Border;
using jewel::Brush;
using jewel::Button;
using jewel::Column;
using jewel::Dispatcher;
using jewel::Element;
using jewel::InputRouter;
using jewel::Point;
using jewel::Ref;
using jewel::Widget;
using jewel::detail::Reconciler;

constexpr std::uint32_t kSize = 360;

// 四个等宽按钮：一个留作基准，一个禁用，一个聚焦，最后一个随指针变化。
struct States {
    Ref<Widget> root;
    Button* normal = nullptr;
    Button* disabled = nullptr;
    Button* focused = nullptr;
    Button* target = nullptr;
};

States mountStates(Dispatcher& dispatcher, Reconciler& reconciler, const Brush& surface) {
    const Element buttons = Column()
                                .spacing(12.0f)
                                .padding(jewel::Thickness::all(16.0f))
                                .children({Element(Button("State")), Element(Button("State")),
                                           Element(Button("State")), Element(Button("State"))});
    States states;
    states.root = reconciler.mount(Border().background(surface).children({buttons}), dispatcher);
    REQUIRE(states.root);
    jewel::detail::measureWidget(*states.root, jewel::Size{static_cast<float>(kSize),
                                                           static_cast<float>(kSize)});
    jewel::detail::arrangeWidget(*states.root, jewel::Rect{0.0f, 0.0f,
                                                           static_cast<float>(kSize),
                                                           static_cast<float>(kSize)});

    const std::span<const Ref<Widget>> children = states.root->children();
    REQUIRE(children.size() == 1);
    const std::span<const Ref<Widget>> buttonsView = children[0]->children();
    REQUIRE(buttonsView.size() == 4);
    states.normal = dynamic_cast<Button*>(buttonsView[0].get());
    states.disabled = dynamic_cast<Button*>(buttonsView[1].get());
    states.focused = dynamic_cast<Button*>(buttonsView[2].get());
    states.target = dynamic_cast<Button*>(buttonsView[3].get());
    REQUIRE(states.normal != nullptr);
    REQUIRE(states.disabled != nullptr);
    REQUIRE(states.focused != nullptr);
    REQUIRE(states.target != nullptr);
    return states;
}

Point centerOf(const Widget& widget) {
    const jewel::Rect bounds = widget.layoutBounds();
    return Point{bounds.x + bounds.width * 0.5f, bounds.y + bounds.height * 0.5f};
}

Image render(Widget& root) {
    jewel::detail::SceneBuildOptions options;
    options.viewport = {static_cast<float>(kSize), static_cast<float>(kSize)};
    jewel::detail::SceneComposer composer;
    return fixture().render(composer.build(root, options), kSize, 1.0f);
}

// 填充内部、避开花芯文字的采样点：圆角药丸在左边缘内 10 DIP 处仍然是纯填充。
int fillRed(const Image& image, const Widget& widget) {
    const jewel::Rect bounds = widget.layoutBounds();
    return image.channel(static_cast<int>(bounds.x + 10.0f),
                         static_cast<int>(bounds.y + bounds.height * 0.5f), 0);
}

int fillBlue(const Image& image, const Widget& widget) {
    const jewel::Rect bounds = widget.layoutBounds();
    return image.channel(static_cast<int>(bounds.x + 10.0f),
                         static_cast<int>(bounds.y + bounds.height * 0.5f), 2);
}

// 药丸左边缘往外的像素：焦点环画在容器外面（描边偏移 3.5 DIP、宽 3 DIP，即 2..5 DIP
// 这一带），取最暗的那个。有环时是 `secondary` 的描边，没环时就是表面色本身。
int ringRed(const Image& image, const Widget& widget) {
    const jewel::Rect bounds = widget.layoutBounds();
    int darkest = 255;
    for (int dx = 6; dx >= 2; --dx) {
        darkest = (std::min)(darkest, static_cast<int>(image.channel(
                                          static_cast<int>(bounds.x) - dx,
                                          static_cast<int>(bounds.y + bounds.height * 0.5f), 0)));
    }
    return darkest;
}

} // namespace

TEST_CASE("Control states paint their MD3 container and focus ring", "[golden][ui]") {
    JEWEL_SKIP_UNLESS_MD3();
    jewel::golden::Fixture& target = fixture();
    if (!target.ready()) {
        return;
    }

    const jewel::Theme theme = jewel::Theme::light();
    Dispatcher dispatcher;
    Reconciler reconciler;
    const States states = mountStates(dispatcher, reconciler,
                                      theme.brush(jewel::style::ColorRole::Surface));

    states.disabled->enabled(false);
    InputRouter router(*states.root);
    REQUIRE(router.focus().focus(*states.focused));

    // 第一帧：指针停在最后一个按钮上，焦点环在第三个上。
    router.pointerMove(centerOf(*states.target));
    REQUIRE(states.target->controlState() == jewel::ControlState::PointerOver);
    const Image hovered = render(*states.root);
    dump(hovered, "ui_states_hover");

    // 第二帧：按下同一个按钮。
    router.pointerDown(centerOf(*states.target));
    REQUIRE(states.target->controlState() == jewel::ControlState::Pressed);
    const Image pressed = render(*states.root);
    dump(pressed, "ui_states_pressed");

    SECTION("a disabled button drops to the neutral container colour") {
        // MD3 禁用容器是 12% 的 on-surface：盖在浅色表面上几乎无色度，而主色容器明显
        // 偏蓝。用色度而不是亮度判定，深浅主题因此都成立。
        const int disabledChroma =
            fillBlue(hovered, *states.disabled) - fillRed(hovered, *states.disabled);
        const int normalChroma = fillBlue(hovered, *states.normal) - fillRed(hovered, *states.normal);
        CHECK(disabledChroma >= 0);
        CHECK(disabledChroma < 10);
        CHECK(normalChroma > 40);
    }

    SECTION("hover and press stack their own state masks") {
        // 悬停叠一层 8% 的蒙版，按下再由水波纹盖上一层 12%：同一块填充逐层变亮，
        // 而基准按钮一点没动。
        const int normalRed = fillRed(hovered, *states.normal);
        const int hoverRed = fillRed(hovered, *states.target);
        const int pressRed = fillRed(pressed, *states.target);
        CHECK(hoverRed > normalRed);
        CHECK(pressRed > hoverRed);
        CHECK(fillRed(pressed, *states.normal) == normalRed);
    }

    SECTION("a press returns keyboard focus to the window, so the ring goes away") {
        // 表面是浅色（红通道接近 255），`secondary` 的焦点环明显更暗。
        const int surface = ringRed(hovered, *states.normal);
        CHECK(ringRed(hovered, *states.focused) < surface - 40);
        // 指针按下不等于给被按下的控件焦点：焦点交回窗口，两个按钮都没有环。
        CHECK(ringRed(pressed, *states.focused) == surface);
        CHECK(ringRed(pressed, *states.target) == surface);
    }
}

namespace {

// 给控件一棵能拿到时钟的树：水波纹是有时长的动画，没有时钟时它只会落到终点。
jewel::anim::AnimationScheduler* gScheduler = nullptr;

class ClockedColumn final : public Column {
public:
    explicit ClockedColumn(Dispatcher& dispatcher) : Column(dispatcher) {}

    static jewel::TypeId typeTag() noexcept { return typeIdOf<ClockedColumn>(); }

    jewel::TypeId typeId() const noexcept override { return typeTag(); }

    jewel::anim::AnimationScheduler* animationScheduler() override { return gScheduler; }
};

} // namespace

TEST_CASE("A pressed button shows a ripple circle, not a flat mask", "[golden][ui]") {
    JEWEL_SKIP_UNLESS_MD3();
    jewel::golden::Fixture& target = fixture();
    if (!target.ready()) {
        return;
    }

    jewel::anim::AnimationScheduler scheduler;
    gScheduler = &scheduler;
    struct ClockGuard {
        ~ClockGuard() { gScheduler = nullptr; }
    } guard;

    Dispatcher dispatcher;
    jewel::detail::WidgetFactoryRegistry registry;
    registry.add<Button>(Button::typeTag(), "Button");
    registry.add<ClockedColumn>(ClockedColumn::typeTag(), "ClockedColumn");
    Reconciler reconciler(registry);

    ClockedColumn host(dispatcher);
    host.children({Element(Button("Ripple")).withProperty(Widget::HorizontalAlignmentProperty,
                                                          jewel::HorizontalAlignment::Left)});
    Ref<Widget> root = reconciler.mount(host, dispatcher);
    REQUIRE(root);
    jewel::detail::measureWidget(*root, jewel::Size{320.0f, 80.0f});
    jewel::detail::arrangeWidget(*root, jewel::Rect{0.0f, 0.0f, 320.0f, 80.0f});
    REQUIRE(root->children().size() == 1);
    const jewel::Rect box = root->children().front()->layoutBounds();

    // 按在左端：波纹的圆心在那里。动画中途中段应当明显比右端亮——这正是"波纹"与
    // "整块蒙版"的区别，也是按下时唯一能看出来的东西。
    InputRouter router(*root);
    router.pointerDown(Point{box.x + 14.0f, box.y + box.height * 0.5f});
    scheduler.advance(std::chrono::milliseconds(120));
    const Image mid = render(*root);
    dump(mid, "ui_states_ripple_mid");

    const auto redAt = [&mid, &box](float fraction) {
        return static_cast<int>(
            mid.channel(static_cast<int>(box.x + box.width * fraction),
                        static_cast<int>(box.y + box.height * 0.5f), 0));
    };
    CHECK(redAt(0.10f) > redAt(0.95f) + 8);
}

TEST_CASE("A focused switch draws the MD3 ring outside its track", "[golden][ui]") {
    JEWEL_SKIP_UNLESS_MD3();
    jewel::golden::Fixture& target = fixture();
    if (!target.ready()) {
        return;
    }

    const jewel::Theme theme = jewel::Theme::light();
    Dispatcher dispatcher;
    Reconciler reconciler;
    Ref<Widget> root = reconciler.mount(
        Border()
            .background(theme.brush(jewel::style::ColorRole::Surface))
            .children({Column()
                           .padding(jewel::Thickness::all(16.0f))
                           .children({Element(jewel::ToggleSwitch()).withProperty(
                               Widget::HorizontalAlignmentProperty, jewel::HorizontalAlignment::Left)})}),
        dispatcher);
    REQUIRE(root);
    jewel::detail::measureWidget(*root, jewel::Size{static_cast<float>(kSize),
                                                    static_cast<float>(kSize)});
    jewel::detail::arrangeWidget(*root, jewel::Rect{0.0f, 0.0f, static_cast<float>(kSize),
                                                    static_cast<float>(kSize)});
    const std::span<const Ref<Widget>> columns = root->children();
    REQUIRE(columns.size() == 1);
    REQUIRE(columns[0]->children().size() == 1);
    Widget* toggle = columns[0]->children()[0].get();
    const jewel::Rect box = toggle->layoutBounds();

    // 轨道左边缘外 2 DIP：聚焦前是表面色，聚焦后是 `secondary` 的环。
    const auto ringRed = [&box](const Image& image) {
        return static_cast<int>(image.channel(static_cast<int>(box.x) + 1,
                                             static_cast<int>(box.y + box.height * 0.5f), 0));
    };
    const Image idle = render(*root);
    CHECK(ringRed(idle) > 240);

    InputRouter router(*root);
    REQUIRE(router.focus().focus(*toggle));
    const Image focused = render(*root);
    dump(focused, "ui_states_switch_focus");
    CHECK(ringRed(focused) < 160);
}

TEST_CASE("A toggle button paints exactly like the button variant it forwards to",
          "[golden][ui]") {
    JEWEL_SKIP_UNLESS_MD3();
    jewel::golden::Fixture& target = fixture();
    if (!target.ready()) {
        return;
    }

    const jewel::Theme theme = jewel::Theme::light();

    // 切换按钮的外观整份转发给按钮实现，因此"同一状态、同一变体"下两边应当逐像素相同：
    // 容器、悬停蒙版、按下的水波纹与圆角形变、标签都只有一份实现。像素相同比分条目更狠
    // ——形状、颜色、alpha 任何一处漂移都会露出来。
    const auto renderControl = [&theme](const Element& control, bool pressed) {
        Dispatcher dispatcher;
        Reconciler reconciler;
        Ref<Widget> root = reconciler.mount(
            Border()
                .background(theme.brush(jewel::style::ColorRole::Surface))
                .children({Column().padding(jewel::Thickness::all(16.0f)).children({control})}),
            dispatcher);
        REQUIRE(root);
        jewel::detail::measureWidget(*root, jewel::Size{static_cast<float>(kSize),
                                                       static_cast<float>(kSize)});
        jewel::detail::arrangeWidget(*root, jewel::Rect{0.0f, 0.0f,
                                                       static_cast<float>(kSize),
                                                       static_cast<float>(kSize)});
        const std::span<const Ref<Widget>> columns = root->children();
        REQUIRE(columns.size() == 1);
        REQUIRE(columns[0]->children().size() == 1);
        Widget* widget = columns[0]->children()[0].get();

        InputRouter router(*root);
        const jewel::Rect box = widget->layoutBounds();
        const Point centre{box.x + box.width * 0.5f, box.y + box.height * 0.5f};
        router.pointerMove(centre);
        if (pressed) {
            router.pointerDown(centre);
        }
        jewel::detail::SceneBuildOptions options;
        options.viewport = {static_cast<float>(kSize), static_cast<float>(kSize)};
        jewel::detail::SceneComposer composer;
        return std::make_pair(fixture().render(composer.build(*root, options), kSize, 1.0f), box);
    };

    const Image buttonIdle =
        renderControl(Element(Button("Toggle"))
                          .withProperty(Button::VariantProperty, std::string("tonal")),
                      false)
            .first;
    const Image toggleIdle =
        renderControl(Element(jewel::ToggleButton("Toggle"))
                          .withProperty(jewel::ToggleButton::IsCheckedProperty, true),
                      false)
            .first;
    const auto [buttonPressed, box] =
        renderControl(Element(Button("Toggle"))
                          .withProperty(Button::VariantProperty, std::string("tonal")),
                      true);
    const Image togglePressed =
        renderControl(Element(jewel::ToggleButton("Toggle"))
                          .withProperty(jewel::ToggleButton::IsCheckedProperty, true),
                      true)
            .first;

    dump(toggleIdle, "ui_states_toggle_idle");
    dump(togglePressed, "ui_states_toggle_pressed");
    dump(buttonIdle, "ui_states_button_tonal_idle");
    dump(buttonPressed, "ui_states_button_tonal_pressed");

    const auto sameImage = [](const Image& left, const Image& right) {
        return left.width == right.width && left.height == right.height &&
               left.pixels == right.pixels;
    };
    CHECK(sameImage(toggleIdle, buttonIdle));
    CHECK(sameImage(togglePressed, buttonPressed));

    // 容器内部靠左的一点：避开花芯文字，也避开无时钟时水波纹的圆心。
    const auto sample = [&box](const Image& image) {
        const int x = static_cast<int>(box.x + 10.0f);
        const int y = static_cast<int>(box.y + box.height * 0.5f);
        return std::make_tuple(static_cast<int>(image.channel(x, y, 0)),
                               static_cast<int>(image.channel(x, y, 1)),
                               static_cast<int>(image.channel(x, y, 2)));
    };
    // 悬停压一层 8% 蒙版、按下再由水波纹盖一层 12%：同一个采样点逐层变深，两边一模一样。
    CHECK(sample(toggleIdle) == sample(buttonIdle));
    CHECK(sample(togglePressed) == sample(buttonPressed));
    CHECK(sample(toggleIdle) != sample(togglePressed));
}

TEST_CASE("A reused composer still repaints the hovered icon button", "[golden][ui]") {
    jewel::golden::Fixture& target = fixture();
    if (!target.ready()) {
        return;
    }

    // 同一帧里的两次构建共用一个合成器（窗口就是这样用的），第二帧必须画出悬停蒙版。
    // 曾经这里坏过：子控件的场景片段把祖先先画进尾部的条目一起冻了进去，拼接时祖先的
    // 容器被再画一遍、压在蒙版上——只有带子控件的控件（图标按钮）才踩到，纯按钮正常，
    // 于是"图标按钮点了没反应"查了很久。这条用例守着"片段只包含自己那一段"。

    const jewel::Theme theme = jewel::Theme::light();
    const jewel::Result<jewel::SvgDocument> parsed = jewel::SvgDocument::parse(
        R"svg(<svg viewBox="0 0 24 24"><path d="M11 5h2v6h6v2h-6v6h-2v-6H5v-2h6z" fill="currentColor"/></svg>)svg");
    REQUIRE(parsed.hasValue());
    const jewel::SvgDocument icon = parsed.value();

    Dispatcher dispatcher;
    Reconciler reconciler;
    jewel::IconButton button;
    button.variant("filled");
    button.content(Element(jewel::VectorImage(icon)));
    Ref<Widget> root = reconciler.mount(
        Border()
            .background(theme.brush(jewel::style::ColorRole::Surface))
            .children({Column()
                           .padding(jewel::Thickness::all(16.0f))
                           .children({Element(std::move(button)).withProperty(
                               Widget::HorizontalAlignmentProperty,
                               jewel::HorizontalAlignment::Left)})}),
        dispatcher);
    REQUIRE(root);
    jewel::detail::measureWidget(*root, jewel::Size{static_cast<float>(kSize),
                                                   static_cast<float>(kSize)});
    jewel::detail::arrangeWidget(*root, jewel::Rect{0.0f, 0.0f, static_cast<float>(kSize),
                                                   static_cast<float>(kSize)});
    const std::span<const Ref<Widget>> columns = root->children();
    REQUIRE(columns.size() == 1);
    REQUIRE(columns[0]->children().size() == 1);
    const jewel::Rect box = columns[0]->children()[0]->layoutBounds();

    jewel::detail::SceneBuildOptions options;
    options.viewport = {static_cast<float>(kSize), static_cast<float>(kSize)};
    jewel::detail::SceneComposer composer;
    const Image idle = fixture().render(composer.build(*root, options), kSize, 1.0f);

    InputRouter router(*root);
    router.pointerMove(Point{box.x + box.width * 0.5f, box.y + box.height * 0.5f});
    const Image hovered = fixture().render(composer.build(*root, options), kSize, 1.0f);
    dump(hovered, "ui_states_icon_reused_hover");

    // 容器内部靠边、避开图标的采样点：复用的合成器也必须重画这一块。
    const int x = static_cast<int>(box.x + 5.0f);
    const int y = static_cast<int>(box.y + box.height * 0.5f);
    const auto pixel = [x, y](const Image& image) {
        return std::make_tuple(static_cast<int>(image.channel(x, y, 0)),
                               static_cast<int>(image.channel(x, y, 1)),
                               static_cast<int>(image.channel(x, y, 2)));
    };
    CHECK(pixel(hovered) != pixel(idle));
}

TEST_CASE("Everyday buttons paint a ripple from the press point in every variant",
          "[golden][ui]") {
    JEWEL_SKIP_UNLESS_EVERYDAY();
    jewel::golden::Fixture& target = fixture();
    if (!target.ready()) {
        return;
    }

    jewel::anim::AnimationScheduler scheduler;
    gScheduler = &scheduler;
    struct ClockGuard {
        ~ClockGuard() { gScheduler = nullptr; }
    } guard;

    const auto renderVariant = [&scheduler](const std::string& variant) {
        Dispatcher dispatcher;
        jewel::detail::WidgetFactoryRegistry registry;
        registry.add<Button>(Button::typeTag(), "Button");
        registry.add<ClockedColumn>(ClockedColumn::typeTag(), "ClockedColumn");
        Reconciler reconciler(registry);
        ClockedColumn host(dispatcher);
        host.children({Element(Button("标准"))
                           .withProperty(Button::VariantProperty, variant)
                           .withProperty(Widget::HorizontalAlignmentProperty,
                                         jewel::HorizontalAlignment::Left)});
        Ref<Widget> root = reconciler.mount(
            Border()
                .background(jewel::Theme::light().brush(jewel::style::ColorRole::Surface))
                .children({Element(host)}),
            dispatcher);
        REQUIRE(root);
        jewel::detail::measureWidget(*root, jewel::Size{static_cast<float>(kSize),
                                                       static_cast<float>(kSize)});
        jewel::detail::arrangeWidget(*root, jewel::Rect{0.0f, 0.0f, static_cast<float>(kSize),
                                                       static_cast<float>(kSize)});
        REQUIRE(root->children().size() == 1);
        REQUIRE(root->children().front()->children().size() == 1);
        const jewel::Rect box = root->children().front()->children().front()->layoutBounds();

        jewel::detail::SceneBuildOptions options;
        options.viewport = {static_cast<float>(kSize), static_cast<float>(kSize)};
        jewel::detail::SceneComposer composer;
        const Image idle = fixture().render(composer.build(*root, options), kSize, 1.0f);

        InputRouter router(*root);
        const Point press{box.x + 12.0f, box.y + box.height * 0.5f};
        router.pointerMove(press);
        const Image hovered = fixture().render(composer.build(*root, options), kSize, 1.0f);
        router.pointerDown(press);
        scheduler.advance(std::chrono::milliseconds(120));
        const Image pressed = fixture().render(composer.build(*root, options), kSize, 1.0f);
        return std::make_tuple(idle, hovered, pressed, box);
    };

    for (const std::string& variant : {std::string{}, std::string("primary"),
                                       std::string("subtle"), std::string("outline"),
                                       std::string("danger"), std::string("danger-subtle")}) {
        INFO("variant: " << (variant.empty() ? "<default>" : variant));
        const auto [idle, hovered, pressed, box] = renderVariant(variant);
        if (variant.empty()) {
            dump(pressed, "ui_states_everyday_default_button_ripple");
        }
        const int y = static_cast<int>(box.y + box.height * 0.5f);
        const int nearX = static_cast<int>(box.x + box.width * 0.12f);
        const int farX = static_cast<int>(box.x + box.width * 0.88f);
        const auto distance = [&](const Image& left, const Image& right, int x) {
            int total = 0;
            for (int component = 0; component < 3; ++component) {
                const int a = left.channel(x, y, component);
                const int b = right.channel(x, y, component);
                total += a > b ? a - b : b - a;
            }
            return total;
        };
        const int nearDelta = distance(pressed, hovered, nearX);
        const int farDelta = distance(pressed, hovered, farX);
        CHECK(nearDelta > farDelta + 6);
        CHECK(distance(hovered, idle, nearX) == distance(hovered, idle, farX));
    }
}

TEST_CASE("An icon button paints its state layers across the whole container", "[golden][ui]") {
    jewel::golden::Fixture& target = fixture();
    if (!target.ready()) {
        return;
    }

    const jewel::Theme theme = jewel::Theme::light();
    const jewel::Result<jewel::SvgDocument> parsed = jewel::SvgDocument::parse(
        R"svg(<svg viewBox="0 0 24 24"><path d="M11 5h2v6h6v2h-6v6h-2v-6H5v-2h6z" fill="currentColor"/></svg>)svg");
    REQUIRE(parsed.hasValue());
    const jewel::SvgDocument icon = parsed.value();

    // 图标按钮的外观整份转发给按钮实现，所以四种样式在实机渲染里都必须看得到悬停的 8%
    // 蒙版与按下的水波纹。以前 filled/tonal（不透明容器）只剩圆角边缘一两个单位的抖动，
    // 看上去就是"按了没反应"。采样点在容器内部靠边、避开居中的图标墨迹。
    const int stageIdle = 0;
    const int stageHovered = 1;
    const int stagePressed = 2;
    const auto renderStage = [&](const std::string& variant, int stage) {
        Dispatcher dispatcher;
        Reconciler reconciler;
        jewel::IconButton button;
        button.variant(variant);
        button.content(Element(jewel::VectorImage(icon)));
        Ref<Widget> root = reconciler.mount(
            Border()
                .background(theme.brush(jewel::style::ColorRole::Surface))
                .children({Column()
                               .padding(jewel::Thickness::all(16.0f))
                               .children({Element(std::move(button)).withProperty(
                                   Widget::HorizontalAlignmentProperty,
                                   jewel::HorizontalAlignment::Left)})}),
            dispatcher);
        REQUIRE(root);
        jewel::detail::measureWidget(*root, jewel::Size{static_cast<float>(kSize),
                                                       static_cast<float>(kSize)});
        jewel::detail::arrangeWidget(*root, jewel::Rect{0.0f, 0.0f,
                                                       static_cast<float>(kSize),
                                                       static_cast<float>(kSize)});
        const std::span<const Ref<Widget>> columns = root->children();
        REQUIRE(columns.size() == 1);
        REQUIRE(columns[0]->children().size() == 1);
        const jewel::Rect box = columns[0]->children()[0]->layoutBounds();

        InputRouter router(*root);
        const Point centre{box.x + box.width * 0.5f, box.y + box.height * 0.5f};
        if (stage >= stageHovered) {
            router.pointerMove(centre);
        }
        if (stage >= stagePressed) {
            router.pointerDown(centre);
        }

        jewel::detail::SceneBuildOptions options;
        options.viewport = {static_cast<float>(kSize), static_cast<float>(kSize)};
        jewel::detail::SceneComposer composer;
        return std::make_pair(fixture().render(composer.build(*root, options), kSize, 1.0f), box);
    };

    const auto pixelAt = [](const Image& image, int x, int y) {
        return std::make_tuple(static_cast<int>(image.channel(x, y, 0)),
                               static_cast<int>(image.channel(x, y, 1)),
                               static_cast<int>(image.channel(x, y, 2)));
    };
    const auto difference = [](const auto& left, const auto& right) {
        const auto distance = [](int a, int b) { return a > b ? a - b : b - a; };
        return distance(std::get<0>(left), std::get<0>(right)) +
               distance(std::get<1>(left), std::get<1>(right)) +
               distance(std::get<2>(left), std::get<2>(right));
    };

    for (const std::string& variant :
         {std::string("standard"), std::string("filled"), std::string("tonal"),
          std::string("outlined")}) {
        INFO("variant: " << variant);
        const auto [idle, box] = renderStage(variant, stageIdle);
        const auto [hovered, hoveredBox] = renderStage(variant, stageHovered);
        const auto [pressed, pressedBox] = renderStage(variant, stagePressed);
        dump(hovered, "ui_states_icon_" + variant + "_hover");
        dump(pressed, "ui_states_icon_" + variant + "_pressed");

        const int y = static_cast<int>(box.y + box.height * 0.5f);
        const int leftX = static_cast<int>(box.x + 5.0f);
        const int rightX = static_cast<int>(box.x + box.width - 5.0f);
        const auto idleLeft = pixelAt(idle, leftX, y);
        const auto hoverLeft = pixelAt(hovered, leftX, y);
        const auto pressLeft = pixelAt(pressed, leftX, y);
        // 悬停是平铺的一层蒙版：容器两侧对称点上应当一模一样，否则说明只画到了边缘。
        CHECK(difference(hoverLeft, pixelAt(hovered, rightX, y)) <= 2);
        CHECK(difference(hoverLeft, idleLeft) > 6);
        CHECK(difference(pressLeft, hoverLeft) > 6);
        CHECK(hoveredBox.width == box.width);
        CHECK(pressedBox.width == box.width);
    }
}
