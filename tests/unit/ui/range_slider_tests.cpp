// 范围滑杆（设计 05 §7.1.14）：两个拇指的取值、指针拖拽、键盘步进与活动拇指。
//
// 用例通过真实的 `InputRouter` 与实际绘制出来的几何驱动：轨道长度、拇指位置、状态层
// 与焦点的换算都来自设计包的 `RangeSliderVisual`，控件侧不另算一份。

#include <catch_amalgamated.hpp>
#include <jewel/core/binding.hpp>
#include <jewel/core/property.hpp>
#include <jewel/graphics/box_shape.hpp>
#include <jewel/ui/command.hpp>
#include <jewel/ui/controls/button.hpp>
#include <jewel/ui/controls/range_slider.hpp>
#include <jewel/ui/controls/stack.hpp>
#include <jewel/ui/element.hpp>
#include <jewel/ui/input.hpp>
#include <jewel/ui/widget.hpp>

#include <string>
#include <utility>
#include <vector>

#include <render/api/scene.hpp>

#include "ui/reconciler.hpp"
#include "ui/scene_builder.hpp"
#include "ui/widget_factory.hpp"
#include "support/design_guard.hpp"

using jewel::Button;
using jewel::Column;
using jewel::Dispatcher;
using jewel::Element;
using jewel::InputRouter;
using jewel::KeyCode;
using jewel::Modifier;
using jewel::Point;
using jewel::RangeSlider;
using jewel::Ref;
using jewel::Widget;
using jewel::detail::Reconciler;

namespace {

constexpr float kWidth = 300.0f;
constexpr float kHeight = 120.0f;

struct Page {
    Ref<Widget> root;
    RangeSlider* slider = nullptr;
};

Page mountRange(Dispatcher& dispatcher, Reconciler& reconciler) {
    Page page;
    page.root = reconciler.mount(Column().children({Element(RangeSlider())}), dispatcher);
    REQUIRE(page.root);
    jewel::detail::measureWidget(*page.root, jewel::Size{kWidth, kHeight});
    jewel::detail::arrangeWidget(*page.root, jewel::Rect{0.0f, 0.0f, kWidth, kHeight});
    REQUIRE(page.root->children().size() == 1);
    page.slider = dynamic_cast<RangeSlider*>(page.root->children()[0].get());
    REQUIRE(page.slider != nullptr);
    return page;
}

std::vector<jewel::Rect> fills(Widget& root) {
    jewel::detail::SceneBuildOptions options;
    options.viewport = {kWidth, kHeight};
    jewel::detail::SceneComposer composer;
    std::vector<jewel::Rect> rects;
    for (const jewel::render::ShapeItem& item : composer.build(root, options).items) {
        if (item.paint == jewel::render::ShapePaint::Fill) {
            rects.push_back(item.shape.bounds());
        }
    }
    return rects;
}

} // namespace

TEST_CASE("A range slider keeps two ordered values inside its range", "[rangeslider]") {
    JEWEL_SKIP_UNLESS_MD3();
    Dispatcher dispatcher;
    Reconciler reconciler;
    Ref<Widget> mounted = reconciler.mount(
        Column().children({Element(RangeSlider())
                               .withProperty(RangeSlider::LowProperty, 25.0f)
                               .withProperty(RangeSlider::HighProperty, 75.0f)}),
        dispatcher);
    REQUIRE(mounted);
    jewel::detail::measureWidget(*mounted, jewel::Size{kWidth, kHeight});
    jewel::detail::arrangeWidget(*mounted, jewel::Rect{0.0f, 0.0f, kWidth, kHeight});
    REQUIRE(mounted->children().size() == 1);
    auto* slider = dynamic_cast<RangeSlider*>(mounted->children()[0].get());
    REQUIRE(slider != nullptr);

    CHECK(slider->minimum() == 0.0f);
    CHECK(slider->maximum() == 100.0f);
    CHECK(slider->low() == 25.0f);
    CHECK(slider->high() == 75.0f);
    CHECK(slider->step() == 1.0f);
    CHECK(slider->largeStep() == 10.0f);
    CHECK(slider->lowProgress() == Catch::Approx(0.25f));
    CHECK(slider->highProgress() == Catch::Approx(0.75f));
    CHECK(slider->activeThumb() == RangeSlider::Thumb::Low);
    // 一行触摸目标：44 DIP 高，横向铺满。
    CHECK(slider->layoutBounds().height == 44.0f);
    CHECK(slider->layoutBounds().width == kWidth);

    // 画出来的几何：整条轨道、两拇指之间选中的一段与两个拇指。
    const std::vector<jewel::Rect> painted = fills(*mounted);
    REQUIRE(painted.size() == 4);
    CHECK(painted[0] == jewel::Rect{20.0f, 20.0f, 260.0f, 4.0f});
    CHECK(painted[1] == jewel::Rect{85.0f, 20.0f, 130.0f, 4.0f});
    CHECK(painted[2] == jewel::Rect{75.0f, 12.0f, 20.0f, 20.0f});
    CHECK(painted[3] == jewel::Rect{205.0f, 12.0f, 20.0f, 20.0f});

    // 程序化写入夹进范围并保持 low <= high，不回调。
    int reported = 0;
    slider->onValueChanged([&reported](float, float) { ++reported; });
    slider->low(150.0f);
    CHECK(slider->low() == 75.0f);
    slider->high(-5.0f);
    CHECK(slider->high() == 75.0f);
    slider->low(-10.0f);
    CHECK(slider->low() == 0.0f);
    slider->high(120.0f);
    CHECK(slider->high() == 100.0f);
    CHECK(reported == 0);

    // 范围变化把两个值夹回去：抬下界、压上界、范围倒挂都按滑杆的同一条规则处理。
    slider->minimum(90.0f);
    CHECK(slider->minimum() == 90.0f);
    CHECK(slider->low() == 90.0f);
    CHECK(slider->high() == 100.0f);
    slider->maximum(95.0f);
    CHECK(slider->high() == 95.0f);
    slider->minimum(150.0f);
    CHECK(slider->maximum() == 150.0f);
    CHECK(slider->low() == 150.0f);
    CHECK(slider->high() == 150.0f);

    // 步长写负数按 0 处理。
    slider->step(-3.0f);
    CHECK(slider->step() == 0.0f);
}

TEST_CASE("A range slider drags whichever thumb the pointer is near", "[rangeslider]") {
    JEWEL_SKIP_UNLESS_MD3();
    Dispatcher dispatcher;
    Reconciler reconciler;
    Page page = mountRange(dispatcher, reconciler);
    RangeSlider& slider = *page.slider;
    slider.low(25.0f).high(75.0f);
    std::vector<std::pair<float, float>> reported;
    slider.onValueChanged(
        [&reported](float low, float high) { reported.emplace_back(low, high); });

    InputRouter router(*page.root);
    // 按在高拇指上往右拖到最右：上界到 100，活动拇指跟着换成上界。
    router.pointerDown(Point{215.0f, 22.0f});
    CHECK(slider.activeThumb() == RangeSlider::Thumb::High);
    router.pointerMove(Point{280.0f, 22.0f});
    CHECK(slider.high() == Catch::Approx(100.0f));
    CHECK(slider.low() == 25.0f);
    router.pointerUp(Point{280.0f, 22.0f});
    REQUIRE(!reported.empty());
    CHECK(reported.back().first == 25.0f);
    CHECK(reported.back().second == Catch::Approx(100.0f));

    // 按在轨道中间偏左：离下界拇指更近，下界跟到指针那里，不会越过高界。
    router.pointerDown(Point{150.0f, 22.0f});
    CHECK(slider.activeThumb() == RangeSlider::Thumb::Low);
    CHECK(slider.low() == Catch::Approx(50.0f));
    // 按住往左拖出控件：值夹到范围下界，松手在外面也算数。
    router.pointerMove(Point{-40.0f, 22.0f});
    CHECK(slider.low() == 0.0f);
    router.pointerUp(Point{-40.0f, 22.0f});
    CHECK(slider.low() == 0.0f);

    // 拖上界撞向下界：停在下界上，不推着下界走。
    slider.low(50.0f).high(100.0f);
    router.pointerDown(Point{280.0f, 22.0f});
    router.pointerMove(Point{20.0f, 22.0f});
    CHECK(slider.high() == 50.0f);
    CHECK(slider.low() == 50.0f);
    router.pointerUp(Point{20.0f, 22.0f});

    // 两个拇指重合时：按在中心左边拖下界、右边拖上界。
    slider.low(50.0f).high(50.0f);
    router.pointerDown(Point{145.0f, 22.0f});
    CHECK(slider.activeThumb() == RangeSlider::Thumb::Low);
    router.pointerMove(Point{124.0f, 22.0f});
    CHECK(slider.low() == Catch::Approx(40.0f));
    CHECK(slider.high() == 50.0f);
    router.pointerUp(Point{124.0f, 22.0f});

    slider.low(50.0f).high(50.0f);
    router.pointerDown(Point{155.0f, 22.0f});
    CHECK(slider.activeThumb() == RangeSlider::Thumb::High);
    router.pointerMove(Point{176.0f, 22.0f});
    CHECK(slider.high() == Catch::Approx(60.0f));
    CHECK(slider.low() == 50.0f);
    router.pointerUp(Point{176.0f, 22.0f});

    // 按下被取消：拖动到此为止，之后的移动不再改值。
    slider.low(25.0f).high(75.0f);
    router.pointerDown(Point{85.0f, 22.0f});
    router.pointerMove(Point{111.0f, 22.0f});
    const float cancelledLow = slider.low();
    router.pointerCancel(Point{111.0f, 22.0f});
    router.pointerMove(Point{200.0f, 22.0f});
    CHECK(slider.low() == cancelledLow);
}

TEST_CASE("A range slider shows a state layer on the thumb under the pointer", "[rangeslider]") {
    JEWEL_SKIP_UNLESS_MD3();
    Dispatcher dispatcher;
    Reconciler reconciler;
    Page page = mountRange(dispatcher, reconciler);
    RangeSlider& slider = *page.slider;
    slider.low(0.0f).high(100.0f);
    InputRouter router(*page.root);

    // 悬停下界拇指（最左端）：40 DIP 的整圆落在控件里。
    router.pointerMove(Point{20.0f, 22.0f});
    std::vector<jewel::Rect> painted = fills(*page.root);
    REQUIRE(painted.size() == 5);
    CHECK(painted[0] == jewel::Rect{0.0f, 2.0f, 40.0f, 40.0f});

    // 悬停上界拇指：状态层跟着移过去。
    router.pointerMove(Point{280.0f, 22.0f});
    painted = fills(*page.root);
    REQUIRE(painted.size() == 5);
    CHECK(painted[0] == jewel::Rect{260.0f, 2.0f, 40.0f, 40.0f});

    // 移出控件：状态层消失。
    router.pointerLeave();
    painted = fills(*page.root);
    CHECK(painted.size() == 4);

    // 两个拇指重合时状态层只画一个（不与焦点层叠成双份），选中段宽度为 0 也不画。
    slider.low(50.0f).high(50.0f);
    router.pointerMove(Point{150.0f, 22.0f});
    painted = fills(*page.root);
    REQUIRE(painted.size() == 4);
    CHECK(painted[0] == jewel::Rect{130.0f, 2.0f, 40.0f, 40.0f});
}

TEST_CASE("A range slider steps its active thumb and roves between thumbs with Tab",
          "[rangeslider]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    Ref<Widget> root = reconciler.mount(
        Column().children({
            Element(Button("前")),
            Element(RangeSlider())
                .withProperty(RangeSlider::LowProperty, 25.0f)
                .withProperty(RangeSlider::HighProperty, 75.0f),
            Element(Button("后")),
        }),
        dispatcher);
    REQUIRE(root);
    jewel::detail::measureWidget(*root, jewel::Size{kWidth, 200.0f});
    jewel::detail::arrangeWidget(*root, jewel::Rect{0.0f, 0.0f, kWidth, 200.0f});
    REQUIRE(root->children().size() == 3);
    auto* before = dynamic_cast<Button*>(root->children()[0].get());
    auto* slider = dynamic_cast<RangeSlider*>(root->children()[1].get());
    auto* after = dynamic_cast<Button*>(root->children()[2].get());
    REQUIRE(before != nullptr);
    REQUIRE(slider != nullptr);
    REQUIRE(after != nullptr);

    std::vector<std::pair<float, float>> reported;
    slider->onValueChanged([&reported](float low, float high) {
        reported.emplace_back(low, high);
    });

    InputRouter router(*root);
    REQUIRE(router.focus().focus(*before));
    router.keyDown(KeyCode::Tab, Modifier::None, false);
    CHECK(slider->isFocused());
    CHECK(slider->activeThumb() == RangeSlider::Thumb::Low);

    // 方向键只动活动拇指（下界），碰到上界就停下。
    router.keyDown(KeyCode::Right, Modifier::None, false);
    CHECK(slider->low() == 26.0f);
    router.keyDown(KeyCode::Up, Modifier::None, false);
    CHECK(slider->low() == 27.0f);
    router.keyDown(KeyCode::Down, Modifier::None, false);
    router.keyDown(KeyCode::Left, Modifier::None, false);
    CHECK(slider->low() == 25.0f);
    router.keyDown(KeyCode::PageUp, Modifier::None, false);
    CHECK(slider->low() == 35.0f);
    router.keyDown(KeyCode::PageDown, Modifier::None, false);
    CHECK(slider->low() == 25.0f);
    router.keyDown(KeyCode::End, Modifier::None, false);
    CHECK(slider->low() == 75.0f);
    CHECK(slider->high() == 75.0f);
    router.keyDown(KeyCode::Home, Modifier::None, false);
    CHECK(slider->low() == 0.0f);
    REQUIRE(!reported.empty());
    CHECK(reported.back().first == 0.0f);
    CHECK(reported.back().second == 75.0f);

    // 到头再按不会变，也不会回调。
    const std::size_t countAtEdge = reported.size();
    router.keyDown(KeyCode::Left, Modifier::None, false);
    CHECK(reported.size() == countAtEdge);

    // Tab 从下界走到上界（焦点留在本控件），再按一次才离开到下一个控件。
    router.keyDown(KeyCode::Tab, Modifier::None, false);
    CHECK(slider->isFocused());
    CHECK(slider->activeThumb() == RangeSlider::Thumb::High);
    router.keyDown(KeyCode::Left, Modifier::None, false);
    CHECK(slider->high() == 74.0f);
    CHECK(slider->low() == 0.0f);
    router.keyDown(KeyCode::Tab, Modifier::None, false);
    CHECK_FALSE(slider->isFocused());
    CHECK(after->isFocused());
    CHECK(slider->activeThumb() == RangeSlider::Thumb::High);

    // Shift+Tab 回来先落到记住的上界拇指，再按一次切到下界，第三次才离开到前一个控件。
    router.keyDown(KeyCode::Tab, Modifier::Shift, false);
    CHECK(slider->isFocused());
    CHECK(slider->activeThumb() == RangeSlider::Thumb::High);
    router.keyDown(KeyCode::Tab, Modifier::Shift, false);
    CHECK(slider->isFocused());
    CHECK(slider->activeThumb() == RangeSlider::Thumb::Low);
    router.keyDown(KeyCode::Tab, Modifier::Shift, false);
    CHECK_FALSE(slider->isFocused());
    CHECK(before->isFocused());
}

TEST_CASE("A range slider element carries its properties, command and callback", "[rangeslider]") {
    JEWEL_SKIP_UNLESS_MD3();
    Dispatcher dispatcher;
    Reconciler reconciler;
    int fired = 0;
    jewel::Property<float> boundLow{20.0f};
    Ref<Widget> root = reconciler.mount(
        Column().children({Element(RangeSlider())
                               .withProperty(RangeSlider::MaximumProperty, 200.0f)
                               .withBinding(RangeSlider::LowProperty, jewel::bindTwoWay(boundLow))
                               .withProperty(RangeSlider::HighProperty, 80.0f)
                               .withProperty(RangeSlider::StepProperty, 5.0f)
                               .withProperty(RangeSlider::LargeStepProperty, 25.0f)
                               .withCommand(jewel::Command([&fired] { ++fired; }))}),
        dispatcher);
    REQUIRE(root);
    jewel::detail::measureWidget(*root, jewel::Size{kWidth, kHeight});
    jewel::detail::arrangeWidget(*root, jewel::Rect{0.0f, 0.0f, kWidth, kHeight});
    REQUIRE(root->children().size() == 1);
    auto* slider = dynamic_cast<RangeSlider*>(root->children()[0].get());
    REQUIRE(slider != nullptr);

    CHECK(slider->maximum() == 200.0f);
    CHECK(slider->low() == 20.0f);
    CHECK(slider->high() == 80.0f);
    CHECK(slider->step() == 5.0f);
    CHECK(slider->largeStep() == 25.0f);

    InputRouter router(*root);
    REQUIRE(router.focus().focus(*slider));
    router.keyDown(KeyCode::Right, Modifier::None, false);
    CHECK(slider->low() == 25.0f);
    CHECK(boundLow.get() == 25.0f);
    CHECK(fired == 1);

    // 程序化写入不跑命令；指针点轨道改值跑一次。
    slider->low(40.0f);
    CHECK(boundLow.get() == 40.0f);
    CHECK(fired == 1);
    // 轨道 20..280（宽 260）：x=46 是比例 0.1 → 值 20；下界 40（中心 72）更近。
    router.pointerDown(Point{46.0f, 22.0f});
    router.pointerUp(Point{46.0f, 22.0f});
    CHECK(slider->low() == Catch::Approx(20.0f));
    CHECK(boundLow.get() == Catch::Approx(20.0f));
    CHECK(fired == 2);

    // 禁用后指针与键盘都不响应。
    slider->enabled(false);
    router.keyDown(KeyCode::Right, Modifier::None, false);
    router.pointerDown(Point{150.0f, 22.0f});
    router.pointerUp(Point{150.0f, 22.0f});
    CHECK(slider->low() == Catch::Approx(20.0f));
    CHECK(slider->high() == 80.0f);
    CHECK(fired == 2);
}
