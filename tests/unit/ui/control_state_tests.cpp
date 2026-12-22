// 控件交互状态（设计 05 §7.1）：Normal / PointerOver / Pressed / Focused /
// Disabled 的判定顺序、禁用态对所有指针状态的压制，以及状态变化必须让画面失效。
//
// 状态由路由器推出（悬停与捕获）而不是控件自己记录，因此用例通过真实的路由事件来驱动，
// 不新增测试专用后门。

#include <jewel/ui/controls/button.hpp>
#include <jewel/ui/controls/check_box.hpp>
#include <jewel/ui/controls/radio_button.hpp>
#include <jewel/ui/controls/stack.hpp>
#include <jewel/ui/controls/text_box.hpp>
#include <jewel/ui/controls/toggle_switch.hpp>
#include <jewel/graphics/gradient_brush.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/style/color_role.hpp>
#include <jewel/ui/element.hpp>
#include <jewel/ui/input.hpp>
#include <jewel/ui/widget.hpp>
#include <catch_amalgamated.hpp>
#include "ui/reconciler.hpp"
#include "ui/scene_builder.hpp"
#include "render/api/scene.hpp"
#include <cstdio>
#include <optional>
#include <string>
#include <tuple>
#include <utility>
#include <vector>
#include "support/design_guard.hpp"

using jewel::Button;
using jewel::CheckBox;
using jewel::Column;
using jewel::ControlState;
using jewel::Dispatcher;
using jewel::Element;
using jewel::InputRouter;
using jewel::Point;
using jewel::RadioButton;
using jewel::Ref;
using jewel::TextBox;
using jewel::ToggleSwitch;
using jewel::Widget;
using jewel::detail::Reconciler;

namespace {

// 两个上下排列的按钮。`root` 是唯一所有者，按钮用裸指针借用：`Ref<T>(T*)` 会接管
// 所有权，用 `get()` 出来的指针再包一层会重复释放。
struct StatePage {
    Ref<Widget> root;
    Button* top = nullptr;
    Button* bottom = nullptr;
};

StatePage mountButtons(Dispatcher& dispatcher, Reconciler& reconciler) {
    const Element tree = Column().spacing(0.0f).children({Element(Button("A")), Element(Button("B"))});
    StatePage page;
    page.root = reconciler.mount(tree, dispatcher);
    REQUIRE(page.root);
    jewel::detail::measureWidget(*page.root, jewel::Size{200.0f, 200.0f});
    jewel::detail::arrangeWidget(*page.root, jewel::Rect{0.0f, 0.0f, 200.0f, 200.0f});

    REQUIRE(page.root->children().size() == 2);
    page.top = dynamic_cast<Button*>(page.root->children()[0].get());
    page.bottom = dynamic_cast<Button*>(page.root->children()[1].get());
    REQUIRE(page.top != nullptr);
    REQUIRE(page.bottom != nullptr);
    return page;
}

Point centerOf(const Widget& widget) {
    const jewel::Rect bounds = widget.layoutBounds();
    return Point{bounds.x + bounds.width * 0.5f, bounds.y + bounds.height * 0.5f};
}

} // namespace

TEST_CASE("Check box snapshots defer feedback until first measurement", "[controlstate]") {
    struct Probe : CheckBox {
        int allocations = 0;
        jewel::anim::AnimatedValue<float> createAnimatedValue(float initial) override {
            ++allocations;
            return animatedValue(initial);
        }
    };
    Probe box;
    const auto version = box.paintVersion();
    box.checkState(CheckBox::CheckState::Indeterminate);
    CHECK(box.stateGroup() == CheckBox::CheckState::Indeterminate);
    box.checkState(CheckBox::CheckState::Indeterminate);
    CHECK(box.paintVersion() == version + 1);
    const Element declaration = box;
    REQUIRE(declaration.isValid());
    CHECK(box.allocations == 0);

    jewel::detail::measureWidget(box, jewel::Size{200.0f, 100.0f});
    const int first = box.allocations;
    REQUIRE(first > 0);
    jewel::detail::measureWidget(box, jewel::Size{150.0f, 100.0f});
    CHECK(box.allocations == first);
}

TEST_CASE("Pointer states drive the control state in order", "[controlstate]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    const StatePage page = mountButtons(dispatcher, reconciler);
    // 关掉焦点，用例只看指针阶梯；焦点在下一个用例里单独覆盖。
    page.top->focusable(false);
    page.bottom->focusable(false);
    InputRouter router(*page.root);
    CHECK(page.top->controlState() == ControlState::Normal);

    // 悬停：指针进入按钮范围。
    router.pointerMove(centerOf(*page.top));
    CHECK(page.top->isPointerOver());
    CHECK(page.top->controlState() == ControlState::PointerOver);

    // 按下：捕获目标就是被按下的控件，状态优先于悬停。
    router.pointerDown(centerOf(*page.top));
    CHECK(page.top->isPressed());
    CHECK(page.top->controlState() == ControlState::Pressed);

    // 抬起后回到悬停态。
    router.pointerUp(centerOf(*page.top));
    CHECK_FALSE(page.top->isPressed());
    CHECK(page.top->controlState() == ControlState::PointerOver);

    // 离开到另一个按钮：前者归零，后者悬停。
    router.pointerMove(centerOf(*page.bottom));
    CHECK_FALSE(page.top->isPointerOver());
    CHECK(page.top->controlState() == ControlState::Normal);
    CHECK(page.bottom->controlState() == ControlState::PointerOver);
}

TEST_CASE("A button keeps hover, press and focus in independent state groups", "[controlstate]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    StatePage page = mountButtons(dispatcher, reconciler);
    InputRouter router(*page.root);

    REQUIRE(page.top->commonState() == Button::CommonState::Normal);
    REQUIRE(page.top->focusState() == Button::FocusState::Unfocused);

    // 悬停：主状态组前进，焦点组不动。
    router.pointerMove(centerOf(*page.top));
    CHECK(page.top->commonState() == Button::CommonState::PointerOver);
    CHECK(page.top->focusState() == Button::FocusState::Unfocused);

    // 按下：仍在悬停之上，再叠一层按下。
    router.pointerDown(centerOf(*page.top));
    CHECK(page.top->commonState() == Button::CommonState::Pressed);

    // 焦点与按下并行：两组同时成立，互不覆盖。
    REQUIRE(router.focus().focus(*page.top));
    CHECK(page.top->focusState() == Button::FocusState::Focused);
    CHECK(page.top->commonState() == Button::CommonState::Pressed);

    // 松手回到悬停，焦点还在。
    router.pointerUp(centerOf(*page.top));
    CHECK(page.top->commonState() == Button::CommonState::PointerOver);
    CHECK(page.top->focusState() == Button::FocusState::Focused);

    // 移开指针：主状态组回到普通，焦点组仍独立成立。
    router.pointerMove(centerOf(*page.bottom));
    CHECK(page.top->commonState() == Button::CommonState::Normal);
    CHECK(page.top->focusState() == Button::FocusState::Focused);

    CHECK(router.focus().focus(*page.bottom));
    CHECK(page.top->focusState() == Button::FocusState::Unfocused);
    CHECK(page.bottom->focusState() == Button::FocusState::Focused);
}

TEST_CASE("A button overlays its state layers on the container fill", "[controlstate]") {
    JEWEL_SKIP_UNLESS_MD3();
    Dispatcher dispatcher;
    Reconciler reconciler;
    StatePage page = mountButtons(dispatcher, reconciler);
    InputRouter router(*page.root);

    // 测试树没有窗口，控件拿不到动画时钟，过渡值直接落到终点：同一帧就能量到最终画面。
    // 条目形状处于控件自己的坐标里，按钮之间靠 `transform` 分开，因此这里按绘制顺序看
    // 全部填充：纯色记成 `S/alpha`，水波纹的径向渐变记成 `G`——填、蒙版、下一个按钮的填。
    const auto fills = [&page] {
        jewel::detail::SceneBuildOptions options;
        options.viewport = {200.0f, 200.0f};
        jewel::detail::SceneComposer composer;
        std::vector<std::string> layers;
        for (const jewel::render::ShapeItem& item : composer.build(*page.root, options).items) {
            if (item.paint != jewel::render::ShapePaint::Fill) {
                continue;
            }
            if (const jewel::SolidBrush* solid = item.brush.asSolid(); solid != nullptr) {
                char text[32] = {};
                std::snprintf(text, sizeof(text), "S/%.2f", static_cast<double>(solid->color.a));
                layers.emplace_back(text);
            } else if (item.brush.asRadialGradient() != nullptr) {
                layers.emplace_back("G");
            }
        }
        return layers;
    };

    CHECK(fills() == std::vector<std::string>{"S/1.00", "S/1.00"});

    router.pointerMove(centerOf(*page.top));
    CHECK(fills() == std::vector<std::string>{"S/1.00", "S/0.08", "S/1.00"});

    // 按下：悬停蒙版之上再盖一层水波纹，它是从按压点扩散的径向渐变，不是整块蒙版。
    router.pointerDown(centerOf(*page.top));
    CHECK(fills() == std::vector<std::string>{"S/1.00", "S/0.08", "G", "S/1.00"});

    // 换到另一个按钮：先松手（捕获期间悬停被冻结在捕获目标上），水波纹淡出，蒙版跟着
    // 状态走，前一个按钮回到纯填充。
    router.pointerUp(centerOf(*page.top));
    router.pointerMove(centerOf(*page.bottom));
    CHECK(fills() == std::vector<std::string>{"S/1.00", "S/1.00", "S/0.08"});
}

TEST_CASE("Focus is the fallback state when no pointer state applies", "[controlstate]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    const StatePage page = mountButtons(dispatcher, reconciler);
    InputRouter router(*page.root);

    // 键盘/程序化焦点：按钮亮起焦点环，与指针无关。
    REQUIRE(router.focus().focus(*page.bottom));
    CHECK(page.bottom->isFocused());
    CHECK(page.bottom->controlState() == ControlState::Focused);

    // 悬停压过焦点。
    router.pointerMove(centerOf(*page.bottom));
    CHECK(page.bottom->controlState() == ControlState::PointerOver);
    router.pointerMove(Point{190.0f, 190.0f});
    CHECK(page.bottom->controlState() == ControlState::Focused);

    // 按下压过悬停；指针按下把焦点交回窗口（它只交给 `focusOnPress` 的控件），
    // 因此按下之后这个按钮既没有键盘焦点、也不该再画焦点环。
    router.pointerDown(centerOf(*page.bottom));
    CHECK(page.bottom->controlState() == ControlState::Pressed);
    CHECK_FALSE(page.bottom->isFocused());
    CHECK(router.focus().focused() == nullptr);
    router.pointerUp(centerOf(*page.bottom));
    CHECK(page.bottom->controlState() == ControlState::PointerOver);

    // 移开指针后落到普通态：焦点已经被按下交回窗口，不会自己长回来。
    router.pointerMove(Point{190.0f, 190.0f});
    CHECK_FALSE(page.bottom->isFocused());
    CHECK(page.bottom->controlState() == ControlState::Normal);
}

TEST_CASE("Only input controls take focus from a pointer press", "[controlstate]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    Ref<Widget> root = reconciler.mount(
        Column().spacing(0.0f).children({Element(jewel::TextBox()), Element(Button("Go"))}),
        dispatcher);
    REQUIRE(root);
    jewel::detail::measureWidget(*root, jewel::Size{200.0f, 200.0f});
    jewel::detail::arrangeWidget(*root, jewel::Rect{0.0f, 0.0f, 200.0f, 200.0f});
    REQUIRE(root->children().size() == 2);
    auto* box = dynamic_cast<jewel::TextBox*>(root->children()[0].get());
    auto* button = dynamic_cast<Button*>(root->children()[1].get());
    REQUIRE(box != nullptr);
    REQUIRE(button != nullptr);
    InputRouter router(*root);

    // 输入控件：点击就聚焦，否则没法打字。
    CHECK(box->isFocusOnPress());
    router.pointerDown(centerOf(*box));
    CHECK(box->isFocused());
    router.pointerUp(centerOf(*box));

    // 按钮不接管鼠标焦点，但按下它等于把焦点交回窗口：正在进行的编辑结束，焦点环也
    // 跟着消失。
    CHECK_FALSE(button->isFocusOnPress());
    router.pointerDown(centerOf(*button));
    CHECK_FALSE(button->isFocused());
    CHECK_FALSE(box->isFocused());
    CHECK(router.focus().focused() == nullptr);
    router.pointerUp(centerOf(*button));

    // 键盘焦点在按钮上（Tab / 程序化）时同理：按下空白处也交回窗口。
    REQUIRE(router.focus().focus(*button));
    REQUIRE(button->isFocused());
    router.pointerDown(Point{190.0f, 190.0f});
    CHECK_FALSE(button->isFocused());
    CHECK(router.focus().focused() == nullptr);
    router.pointerUp(Point{190.0f, 190.0f});

    // 点回输入控件又会把焦点拿回来。
    router.pointerDown(centerOf(*box));
    CHECK(box->isFocused());
    router.pointerUp(centerOf(*box));
}

TEST_CASE("A disabled control ignores every pointer state", "[controlstate]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    const StatePage page = mountButtons(dispatcher, reconciler);
    InputRouter router(*page.root);

    router.pointerMove(centerOf(*page.top));
    CHECK(page.top->controlState() == ControlState::PointerOver);

    page.top->enabled(false);
    // 禁用压过悬停与按下：即便指针仍在上面，状态也只有一个答案。
    CHECK(page.top->controlState() == ControlState::Disabled);
    // 禁用控件对输入透明，按下命中的是父级并产生捕获；必须释放，否则悬停会被冻结在
    // 捕获目标上（路由器的既有语义）。
    router.pointerDown(centerOf(*page.top));
    CHECK(page.top->controlState() == ControlState::Disabled);
    router.pointerUp(centerOf(*page.top));

    // 禁用的控件也拿不到焦点。
    CHECK_FALSE(router.focus().focus(*page.top));

    page.top->enabled(true);
    // 禁用期间指针命中的是父级，所以恢复启用后要先重新悬停。
    CHECK(page.top->controlState() == ControlState::Normal);
    router.pointerMove(centerOf(*page.top));
    CHECK(page.top->controlState() == ControlState::PointerOver);
}

TEST_CASE("A switch layers masks and moves its knob from three state groups", "[controlstate]") {
    JEWEL_SKIP_UNLESS_MD3();
    Dispatcher dispatcher;
    Reconciler reconciler;
    Ref<Widget> root = reconciler.mount(Column().children({Element(ToggleSwitch())}), dispatcher);
    REQUIRE(root);
    jewel::detail::measureWidget(*root, jewel::Size{200.0f, 200.0f});
    jewel::detail::arrangeWidget(*root, jewel::Rect{0.0f, 0.0f, 200.0f, 200.0f});
    REQUIRE(root->children().size() == 1);
    auto* toggle = dynamic_cast<ToggleSwitch*>(root->children()[0].get());
    REQUIRE(toggle != nullptr);
    InputRouter router(*root);

    // 控件自己的坐标里，轨道是 52×32、滑块 24 见方；按绘制顺序读填充条目，
    // 蒙版与轨道同形，滑块永远是最小的一条。
    const auto fills = [&root] {
        jewel::detail::SceneBuildOptions options;
        options.viewport = {200.0f, 200.0f};
        jewel::detail::SceneComposer composer;
        std::vector<jewel::Rect> rects;
        std::vector<float> alphas;
        for (const jewel::render::ShapeItem& item : composer.build(*root, options).items) {
            // 与边框合并后的纯色底填充改由 Border 条目携带，仍按填充条目检查。
            const bool fill = item.paint == jewel::render::ShapePaint::Fill ||
                              (item.paint == jewel::render::ShapePaint::Border &&
                               item.brush.asSolid() != nullptr);
            if (!fill) {
                continue;
            }
            rects.push_back(item.shape.bounds());
            alphas.push_back(item.brush.asSolid() != nullptr
                                 ? item.brush.asSolid()->color.a
                                 : 1.0f);
        }
        return std::pair{rects, alphas};
    };

    // 关闭、未交互：只有轨道与左侧滑块。控件本体 60×48（MD3 触摸目标，轨道 52×32 居中，
    // 每边留 4 DIP 给 40 DIP 的状态层圆），因此轨道从 (4, 8) 起。
    const float width = toggle->layoutBounds().width;
    REQUIRE(toggle->checkState() == ToggleSwitch::CheckState::Off);
    REQUIRE(toggle->commonState() == ToggleSwitch::CommonState::Normal);
    auto [rects, alphas] = fills();
    REQUIRE(rects.size() == 2);
    CHECK(rects[0] == jewel::Rect{4.0f, 8.0f, width - 8.0f, 32.0f});
    CHECK(rects[1] == jewel::Rect{12.0f, 16.0f, 16.0f, 16.0f});

    // 选中：滑块滑到右侧内缩位置并长到 24 DIP，勾选状态组与主状态组互不影响。
    toggle->checked(true);
    CHECK(toggle->checkState() == ToggleSwitch::CheckState::On);
    CHECK(toggle->commonState() == ToggleSwitch::CommonState::Normal);
    std::tie(rects, alphas) = fills();
    REQUIRE(rects.size() == 2);
    CHECK(rects[1] == jewel::Rect{width - 32.0f, 12.0f, 24.0f, 24.0f});

    // 悬停：MD3 的状态层是压在滑块下面的 40 DIP 圆，轨道本身不染色；滑块同时换成活动色。
    router.pointerMove(centerOf(*toggle));
    CHECK(toggle->commonState() == ToggleSwitch::CommonState::PointerOver);
    CHECK(toggle->checkState() == ToggleSwitch::CheckState::On);
    std::tie(rects, alphas) = fills();
    REQUIRE(rects.size() == 3);
    CHECK(rects[1] == jewel::Rect{width - 40.0f, 4.0f, 40.0f, 40.0f});
    CHECK(alphas[1] == Catch::Approx(0.08f));

    // 按下：圆不动、强度升到 12%，滑块放大到 28 DIP（左右各外扩 2 DIP）。
    router.pointerDown(centerOf(*toggle));
    CHECK(toggle->commonState() == ToggleSwitch::CommonState::Pressed);
    std::tie(rects, alphas) = fills();
    REQUIRE(rects.size() == 3);
    CHECK(alphas[1] == Catch::Approx(0.12f));
    CHECK(rects.back() == jewel::Rect{width - 34.0f, 10.0f, 28.0f, 28.0f});

    // 焦点与上面两组并行：强度取最大值而不是相加，因此仍是 12%。
    REQUIRE(router.focus().focus(*toggle));
    CHECK(toggle->focusState() == ToggleSwitch::FocusState::Focused);
    CHECK(toggle->commonState() == ToggleSwitch::CommonState::Pressed);
    CHECK(toggle->checkState() == ToggleSwitch::CheckState::On);
    std::tie(rects, alphas) = fills();
    REQUIRE(rects.size() == 3);
    CHECK(alphas[1] == Catch::Approx(0.12f));

    // 松手后回到悬停；关回去时滑块滑回左侧并缩到 16 DIP，状态层跟着滑块走。
    router.pointerUp(centerOf(*toggle));
    toggle->checked(false);
    CHECK(toggle->checkState() == ToggleSwitch::CheckState::Off);
    CHECK(toggle->commonState() == ToggleSwitch::CommonState::PointerOver);
    std::tie(rects, alphas) = fills();
    REQUIRE(rects.size() == 3);
    CHECK(rects[1] == jewel::Rect{0.0f, 4.0f, 40.0f, 40.0f});
    CHECK(rects.back() == jewel::Rect{12.0f, 16.0f, 16.0f, 16.0f});

    // 未选中时按下要长到同一个 28：小滑块长得更多，圆心不动。
    router.pointerDown(centerOf(*toggle));
    std::tie(rects, alphas) = fills();
    CHECK(rects.back() == jewel::Rect{6.0f, 10.0f, 28.0f, 28.0f});
    router.pointerUp(centerOf(*toggle));
}

TEST_CASE("A check box fills its box under three state groups", "[controlstate]") {
    JEWEL_SKIP_UNLESS_MD3();
    Dispatcher dispatcher;
    Reconciler reconciler;
    Ref<Widget> root =
        reconciler.mount(Column().children({Element(CheckBox("同意")),}), dispatcher);
    REQUIRE(root);
    jewel::detail::measureWidget(*root, jewel::Size{300.0f, 200.0f});
    jewel::detail::arrangeWidget(*root, jewel::Rect{0.0f, 0.0f, 300.0f, 200.0f});
    REQUIRE(root->children().size() == 1);
    auto* check = dynamic_cast<CheckBox*>(root->children()[0].get());
    REQUIRE(check != nullptr);
    InputRouter router(*root);
    const jewel::Rect bounds = check->layoutBounds();

    // 按绘制顺序读填充条目：状态层、方框实心、对勾/横杠。
    const auto fills = [&root] {
        jewel::detail::SceneBuildOptions options;
        options.viewport = {300.0f, 200.0f};
        jewel::detail::SceneComposer composer;
        std::vector<jewel::Rect> rects;
        std::vector<float> alphas;
        for (const jewel::render::ShapeItem& item : composer.build(*root, options).items) {
            if (item.paint != jewel::render::ShapePaint::Fill) {
                continue;
            }
            rects.push_back(item.shape.bounds());
            alphas.push_back(item.brush.asSolid() != nullptr ? item.brush.asSolid()->color.a : 1.0f);
        }
        return std::pair{rects, alphas};
    };

    // 未选中且未交互：方框只有 2 DIP 轮廓，没有实心也没有状态层。
    REQUIRE(check->checkState() == CheckBox::CheckState::Unchecked);
    auto [rects, alphas] = fills();
    CHECK(rects.empty());

    // 勾上：方框换成主色实心。方框 18×18，左边贴着 40 DIP 状态层圆的内侧，竖直居中。
    check->checkState(CheckBox::CheckState::Checked);
    std::tie(rects, alphas) = fills();
    REQUIRE(rects.size() >= 1);
    CHECK(rects[0] == jewel::Rect{11.0f, (bounds.height - 18.0f) * 0.5f, 18.0f, 18.0f});

    // 悬停：状态层是 40 DIP 的圆，画面顺序在方框之下，强度 8%。
    router.pointerMove(centerOf(*check));
    CHECK(check->commonState() == CheckBox::CommonState::PointerOver);
    CHECK(check->checkState() == CheckBox::CheckState::Checked);
    std::tie(rects, alphas) = fills();
    REQUIRE(rects.size() >= 2);
    CHECK(rects[0] == jewel::Rect{0.0f, (bounds.height - 40.0f) * 0.5f, 40.0f, 40.0f});
    CHECK(alphas[0] == Catch::Approx(0.08f));
    CHECK(rects[1] == jewel::Rect{11.0f, (bounds.height - 18.0f) * 0.5f, 18.0f, 18.0f});

    // 按下：圆不动、强度升到 12%；焦点与它并行，强度取最大值而不是相加。
    router.pointerDown(centerOf(*check));
    CHECK(check->commonState() == CheckBox::CommonState::Pressed);
    REQUIRE(router.focus().focus(*check));
    CHECK(check->focusState() == CheckBox::FocusState::Focused);
    std::tie(rects, alphas) = fills();
    REQUIRE(rects.size() >= 2);
    CHECK(alphas[0] == Catch::Approx(0.12f));

    // 不确定态也是"填满"，只是把对勾换成横杠：方框还是那块实心。
    router.pointerUp(centerOf(*check));
    check->checkState(CheckBox::CheckState::Indeterminate);
    CHECK_FALSE(check->isChecked());
    CHECK(check->stateGroup() == CheckBox::CheckState::Indeterminate);
    std::tie(rects, alphas) = fills();
    REQUIRE(rects.size() >= 2);
    CHECK(rects[1] == jewel::Rect{11.0f, (bounds.height - 18.0f) * 0.5f, 18.0f, 18.0f});
}

TEST_CASE("A radio button grows its dot under three state groups", "[controlstate]") {
    JEWEL_SKIP_UNLESS_MD3();
    Dispatcher dispatcher;
    Reconciler reconciler;
    Ref<Widget> root =
        reconciler.mount(Column().children({Element(RadioButton("标准")),}), dispatcher);
    REQUIRE(root);
    jewel::detail::measureWidget(*root, jewel::Size{300.0f, 200.0f});
    jewel::detail::arrangeWidget(*root, jewel::Rect{0.0f, 0.0f, 300.0f, 200.0f});
    REQUIRE(root->children().size() == 1);
    auto* radio = dynamic_cast<RadioButton*>(root->children()[0].get());
    REQUIRE(radio != nullptr);
    InputRouter router(*root);
    const jewel::Rect bounds = radio->layoutBounds();

    // 按绘制顺序读填充条目：状态层、选中圆点（轮廓是描边，不在其中）。
    const auto fills = [&root] {
        jewel::detail::SceneBuildOptions options;
        options.viewport = {300.0f, 200.0f};
        jewel::detail::SceneComposer composer;
        std::vector<jewel::Rect> rects;
        std::vector<float> alphas;
        for (const jewel::render::ShapeItem& item : composer.build(*root, options).items) {
            if (item.paint != jewel::render::ShapePaint::Fill) {
                continue;
            }
            rects.push_back(item.shape.bounds());
            alphas.push_back(item.brush.asSolid() != nullptr ? item.brush.asSolid()->color.a : 1.0f);
        }
        return std::pair{rects, alphas};
    };

    // 未选中且未交互：只有 2 DIP 轮廓，没有状态层也没有圆点。
    REQUIRE_FALSE(radio->isChecked());
    auto [rects, alphas] = fills();
    CHECK(rects.empty());

    // 选中：圆点从圆心长到 10 DIP。圆圈 20×20 贴着 40 DIP 状态层圆的内侧，竖直居中。
    radio->checked(true);
    CHECK(radio->stateGroup() == RadioButton::CheckState::Checked);
    std::tie(rects, alphas) = fills();
    REQUIRE(rects.size() == 1);
    CHECK(rects[0] == jewel::Rect{15.0f, (bounds.height - 10.0f) * 0.5f, 10.0f, 10.0f});

    // 悬停：状态层是 40 DIP 的圆，画面顺序在圆点之下，强度 8%。
    router.pointerMove(centerOf(*radio));
    CHECK(radio->commonState() == RadioButton::CommonState::PointerOver);
    std::tie(rects, alphas) = fills();
    REQUIRE(rects.size() == 2);
    CHECK(rects[0] == jewel::Rect{0.0f, (bounds.height - 40.0f) * 0.5f, 40.0f, 40.0f});
    CHECK(alphas[0] == Catch::Approx(0.08f));
    CHECK(rects[1] == jewel::Rect{15.0f, (bounds.height - 10.0f) * 0.5f, 10.0f, 10.0f});

    // 按下：圆不动、强度升到 12%；焦点与它并行，强度取最大值而不是相加。
    router.pointerDown(centerOf(*radio));
    CHECK(radio->commonState() == RadioButton::CommonState::Pressed);
    REQUIRE(router.focus().focus(*radio));
    CHECK(radio->focusState() == RadioButton::FocusState::Focused);
    std::tie(rects, alphas) = fills();
    REQUIRE(rects.size() == 2);
    CHECK(alphas[0] == Catch::Approx(0.12f));

    // 取消选中：状态层还在（仍在悬停/按下），圆点收回去。
    router.pointerUp(centerOf(*radio));
    radio->checked(false);
    CHECK(radio->stateGroup() == RadioButton::CheckState::Unchecked);
    std::tie(rects, alphas) = fills();
    CHECK(rects.size() == 1);
    CHECK(rects[0] == jewel::Rect{0.0f, (bounds.height - 40.0f) * 0.5f, 40.0f, 40.0f});
}

TEST_CASE("A focused switch draws the MD3 focus ring around its track", "[controlstate]") {
    JEWEL_SKIP_UNLESS_MD3();
    Dispatcher dispatcher;
    Reconciler reconciler;
    Ref<Widget> root = reconciler.mount(Column().children({Element(ToggleSwitch())}), dispatcher);
    REQUIRE(root);
    jewel::detail::measureWidget(*root, jewel::Size{200.0f, 200.0f});
    jewel::detail::arrangeWidget(*root, jewel::Rect{0.0f, 0.0f, 200.0f, 200.0f});
    REQUIRE(root->children().size() == 1);
    auto* toggle = dynamic_cast<ToggleSwitch*>(root->children()[0].get());
    REQUIRE(toggle != nullptr);
    InputRouter router(*root);

    // 与按钮共用同一份实现：环是轨道轮廓上的一条描边，靠偏移落在容器外面。
    const auto ring = [&root]() -> std::optional<jewel::render::ShapeItem> {
        jewel::detail::SceneBuildOptions options;
        options.viewport = {200.0f, 200.0f};
        jewel::detail::SceneComposer composer;
        for (const jewel::render::ShapeItem& item : composer.build(*root, options).items) {
            if (item.paint == jewel::render::ShapePaint::Stroke) {
                return item;
            }
        }
        return std::nullopt;
    };

    CHECK_FALSE(ring().has_value());

    REQUIRE(router.focus().focus(*toggle));
    const std::optional<jewel::render::ShapeItem> focused = ring();
    REQUIRE(focused.has_value());
    // 轨道是"控件本体每边收 4 DIP、上下居中 32 DIP"，环因此就是轨道那一条轮廓。
    const float width = toggle->layoutBounds().width;
    CHECK(focused->shape.bounds() == jewel::Rect{4.0f, 8.0f, width - 8.0f, 32.0f});
    CHECK(focused->stroke.offset == Catch::Approx(3.5f));
    CHECK(focused->stroke.width == Catch::Approx(3.0f));
    const std::optional<jewel::Color> color = focused->stroke.brush.flatColor();
    REQUIRE(color.has_value());
    CHECK(*color == toggle->theme().color(jewel::style::ColorRole::Secondary));

    // 失焦：环直接消失，不做反向动画。
    router.focus().clear();
    CHECK_FALSE(ring().has_value());
}

TEST_CASE("State changes invalidate the paint channel", "[controlstate]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    const StatePage page = mountButtons(dispatcher, reconciler);
    InputRouter router(*page.root);

    // 悬停由路由器通知失效：控件本身没有 setter 可以忘记这件事。
    const std::uint64_t beforeHover = page.top->paintVersion();
    router.pointerMove(centerOf(*page.top));
    CHECK(page.top->paintVersion() > beforeHover);

    const std::uint64_t beforePress = page.top->paintVersion();
    router.pointerDown(centerOf(*page.top));
    CHECK(page.top->paintVersion() > beforePress);

    // 启用状态走属性键，只失效绘制。
    const std::uint64_t beforeDisable = page.top->paintVersion();
    const std::uint64_t measureBefore = page.top->measureVersion();
    page.top->enabled(false);
    CHECK(page.top->paintVersion() > beforeDisable);
    CHECK(page.top->measureVersion() == measureBefore);
}

TEST_CASE("Hit testing follows the rounded surface, not its box", "[controlstate]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    const StatePage page = mountButtons(dispatcher, reconciler);
    InputRouter router(*page.root);

    // 药丸按钮的左上角落在圆角之外：那一小块属于矩形但不属于画面。
    const jewel::Rect bounds = page.top->layoutBounds();
    const Point corner{bounds.x + 1.0f, bounds.y + 1.0f};
    CHECK_FALSE(page.top->hitTest(corner).inside);
    router.pointerDown(corner);
    CHECK_FALSE(page.top->isPressed());
    CHECK_FALSE(router.isCaptured(*page.top));

    // 标签区域的中心仍然命中。
    CHECK(page.top->hitTest(centerOf(*page.top)).inside);
    router.pointerUp(corner);
}