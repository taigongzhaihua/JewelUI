// 控件交互状态的黄金检查（设计 05 §7.1、设计 08 §5.5，S4.7）。
//
// 状态来自路由器（悬停、捕获）与焦点管理器，因此用例真的驱动输入，而不是往控件里塞一个
// "假装悬停"的标志。捕获期间悬停被冻结在捕获目标上（这是既有语义），所以悬停与按下
// 分成两帧：同一棵树上，指针先停在按钮上，再按下去。
//
// 断言比较同一位置的通道值：MD3 状态层是在填充之上叠加 OnPrimary，悬停 8%、按下 12%，
// 因此亮度严格递增；禁用换成 OnSurface 12% 的容器色，色度显著下降；焦点多一圈 2 DIP 的
// 环，边缘像素因此接近 OnPrimary。

#include <catch_amalgamated.hpp>

#include <jewel/style/color_role.hpp>
#include <jewel/style/theme.hpp>
#include <jewel/ui/controls/border.hpp>
#include <jewel/ui/controls/button.hpp>
#include <jewel/ui/controls/stack.hpp>
#include <jewel/ui/element.hpp>
#include <jewel/ui/input.hpp>
#include <jewel/ui/widget.hpp>

#include "support/golden_fixture.hpp"
#include "ui/animation_internal.hpp"
#include "ui/reconciler.hpp"
#include "ui/scene_builder.hpp"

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

// 状态层是一段短过渡（MD3 动效 token）：断言只关心稳态，所以先画一帧让绘制把目标
// 对齐到当前交互状态，再把采样时钟一步推完、让控件按终值重录，最后才采样。
Image renderSettled(Widget& root) {
    render(root);
    jewel::detail::advanceAnimationClock(1.0f);
    jewel::detail::advanceControlAnimations();
    return render(root);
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

// 药丸左端的轮廓像素：聚焦环（2 DIP）正压在这条轮廓线上。
int edgeRed(const Image& image, const Widget& widget) {
    const jewel::Rect bounds = widget.layoutBounds();
    return image.channel(static_cast<int>(bounds.x + 0.5f),
                         static_cast<int>(bounds.y + bounds.height * 0.5f), 0);
}

} // namespace

TEST_CASE("Control states paint their MD3 state layers", "[golden][ui]") {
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

    // 第一帧：指针停在最后一个按钮上，因此它是 PointerOver，焦点环在第三个上。
    router.pointerMove(centerOf(*states.target));
    REQUIRE(states.target->controlState() == jewel::ControlState::PointerOver);
    const Image hovered = renderSettled(*states.root);
    dump(hovered, "ui_states_hover");

    // 第二帧：按下同一个按钮，状态层切到 Pressed，其余按钮不变。
    router.pointerDown(centerOf(*states.target));
    REQUIRE(states.target->controlState() == jewel::ControlState::Pressed);
    const Image pressed = renderSettled(*states.root);
    dump(pressed, "ui_states_pressed");

    SECTION("the state layer brightens the fill in MD3 order") {
        CHECK(fillRed(hovered, *states.normal) < fillRed(hovered, *states.target));
        CHECK(fillRed(hovered, *states.target) < fillRed(pressed, *states.target));
        // 悬停与按下的差值就是两层状态层的差（8% 对 12%），应当仍然可见。
        CHECK(fillRed(pressed, *states.target) - fillRed(hovered, *states.target) >= 3);
    }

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

    SECTION("focus draws a ring that a pointer press does not move") {
        CHECK(edgeRed(hovered, *states.focused) > edgeRed(hovered, *states.normal) + 100);
        // 指针按下不抢焦点：第二帧里焦点环还在原来的按钮上，被按下的按钮只有状态层。
        CHECK(edgeRed(pressed, *states.focused) > 200);
        CHECK(edgeRed(pressed, *states.target) < 200);
    }
}
