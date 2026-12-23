// 数字输入框（设计 05 §7.1.15）：取值、解析与提交、步进按钮、键盘步进与禁用转发。
//
// 用例通过真实的 `InputRouter` 与设计包的 `NumberBoxVisual` 驱动：步进列的几何与箭头
// 命中都来自视觉契约，控件侧不另算一份；文本编辑交给内部子文本框，断言只看结果。

#include <catch_amalgamated.hpp>
#include <jewel/core/binding.hpp>
#include <jewel/core/property.hpp>
#include <jewel/graphics/box_shape.hpp>
#include <jewel/style/control_visual.hpp>
#include <jewel/ui/command.hpp>
#include <jewel/ui/controls/button.hpp>
#include <jewel/ui/controls/number_box.hpp>
#include <jewel/ui/controls/stack.hpp>
#include <jewel/ui/controls/text_box.hpp>
#include <jewel/ui/element.hpp>
#include <jewel/ui/input.hpp>
#include <jewel/ui/widget.hpp>

#include <algorithm>
#include <limits>
#include <memory>
#include <string>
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
using jewel::NumberBox;
using jewel::Point;
using jewel::Rect;
using jewel::Ref;
using jewel::TextBox;
using jewel::Widget;
using jewel::detail::Reconciler;
using jewel::style::NumberBoxView;

namespace {

constexpr float kWidth = 300.0f;

// 只回答"令牌原样返回"的视觉宿主：直接问当前设计包的 `NumberBoxVisual` 要几何。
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

struct Page {
    Ref<Widget> root;
    NumberBox* box = nullptr;
    TextBox* field = nullptr;
};

Page mountNumber(Dispatcher& dispatcher, Reconciler& reconciler, float height = 80.0f) {
    Page page;
    page.root = reconciler.mount(Column().children({Element(NumberBox())}), dispatcher);
    REQUIRE(page.root);
    jewel::detail::measureWidget(*page.root, jewel::Size{kWidth, height});
    jewel::detail::arrangeWidget(*page.root, Rect{0.0f, 0.0f, kWidth, height});
    REQUIRE(page.root->children().size() == 1);
    page.box = dynamic_cast<NumberBox*>(page.root->children()[0].get());
    REQUIRE(page.box != nullptr);
    REQUIRE(page.box->children().size() == 1);
    page.field = dynamic_cast<TextBox*>(page.box->children()[0].get());
    REQUIRE(page.field != nullptr);
    return page;
}

std::vector<Rect> fills(Widget& root) {
    jewel::detail::SceneBuildOptions options;
    options.viewport = {kWidth, 200.0f};
    jewel::detail::SceneComposer composer;
    std::vector<Rect> rects;
    for (const jewel::render::ShapeItem& item : composer.build(root, options).items) {
        if (item.paint == jewel::render::ShapePaint::Fill) {
            rects.push_back(item.shape.bounds());
        }
    }
    return rects;
}

bool hasFill(const std::vector<Rect>& painted, Rect expected) {
    return std::any_of(painted.begin(), painted.end(),
                       [expected](const Rect& rect) { return rect == expected; });
}

} // namespace

TEST_CASE("A number box keeps a clamped value and formats it back into the field",
          "[numberbox]") {
    JEWEL_SKIP_UNLESS_MD3();
    Dispatcher dispatcher;
    Reconciler reconciler;
    Page page = mountNumber(dispatcher, reconciler);
    NumberBox& box = *page.box;

    CHECK(box.value() == 0.0);
    CHECK(box.minimum() == -1.7976931348623157e308);
    CHECK(box.maximum() == 1.7976931348623157e308);
    CHECK(box.step() == 1.0);
    CHECK(box.largeStep() == 10.0);
    CHECK(box.placeholder().empty());
    CHECK(box.variant().empty());
    CHECK(box.text() == "0");
    CHECK_FALSE(box.isFocusable());
    // 文本框在左边、宽为整宽减去步进列（32 + 2 缝），步进列贴右边；高度随文本框的
    // 字体行高（至少 40 DIP），两者同高。
    const Rect boxBounds = box.layoutBounds();
    CHECK(boxBounds.x == 0.0f);
    CHECK(boxBounds.y == 0.0f);
    CHECK(boxBounds.width == 300.0f);
    CHECK(boxBounds.height >= 40.0f);
    const Rect fieldBounds = page.field->layoutBounds();
    CHECK(fieldBounds.x == 0.0f);
    CHECK(fieldBounds.y == 0.0f);
    CHECK(fieldBounds.width == 266.0f);
    CHECK(fieldBounds.height == boxBounds.height);

    int reported = 0;
    box.onValueChanged([&reported](double) { ++reported; });

    // 程序化写入：夹进范围、同步文本、不回调；最短往返写成十进制。
    box.value(123.0);
    CHECK(box.value() == 123.0);
    CHECK(box.text() == "123");
    box.value(12.5);
    CHECK(box.text() == "12.5");
    box.value(-0.0);
    CHECK(box.value() == 0.0);
    CHECK(box.text() == "0");
    box.value(12.5);
    CHECK(box.text() == "12.5");
    box.value(std::numeric_limits<double>::quiet_NaN());
    CHECK(box.value() == 12.5);
    CHECK(box.text() == "12.5");
    CHECK(reported == 0);

    // 范围变化把值夹回去并重写文本；范围永不倒挂。
    box.maximum(100.0);
    box.value(150.0);
    CHECK(box.value() == 100.0);
    CHECK(box.text() == "100");
    box.minimum(50.0);
    CHECK(box.value() == 100.0);
    box.maximum(40.0);
    CHECK(box.maximum() == 50.0);
    CHECK(box.value() == 50.0);
    CHECK(box.text() == "50");
    box.minimum(150.0);
    CHECK(box.minimum() == 150.0);
    CHECK(box.maximum() == 150.0);
    CHECK(box.value() == 150.0);
    CHECK(box.text() == "150");
    CHECK(reported == 0);

    // 步长写负数、非有限值按 0 处理。
    box.step(-3.0);
    CHECK(box.step() == 0.0);
    box.step(4.0);
    CHECK(box.step() == 4.0);
    box.largeStep(std::numeric_limits<double>::infinity());
    CHECK(box.largeStep() == 0.0);

    // 占位文本与样式名转发给内部文本框。
    box.placeholder("数量");
    CHECK(box.placeholder() == "数量");
    CHECK(page.field->placeholder() == "数量");
    box.variant("outlined");
    CHECK(box.variant() == "outlined");
    CHECK(page.field->variant() == "outlined");
}

TEST_CASE("The number box visual lays out the trailing spin column", "[numberbox]") {
    JEWEL_SKIP_UNLESS_MD3();
    Dispatcher dispatcher;
    Reconciler reconciler;
    Page page = mountNumber(dispatcher, reconciler);
    VisualHostProbe host;
    const std::unique_ptr<jewel::style::NumberBoxVisual> visual =
        jewel::style::createNumberBoxVisual(host);
    REQUIRE(visual);

    const NumberBoxView view{
        .theme = page.box->theme(),
        .bounds = Rect{0.0f, 0.0f, 200.0f, 40.0f},
        .variant = page.box->variant(),
        .enabled = true,
    };
    CHECK(visual->trailingInset(view) == 34.0f);
    CHECK(visual->fieldBounds(view) == Rect{0.0f, 0.0f, 166.0f, 40.0f});
    // 上半是加、下半是减；中线上的点归下半，缝里与文本框上都不是按钮。
    CHECK(visual->spinAt(view, Point{180.0f, 10.0f}) == NumberBoxView::kUpSpin);
    CHECK(visual->spinAt(view, Point{180.0f, 20.0f}) == NumberBoxView::kDownSpin);
    CHECK(visual->spinAt(view, Point{180.0f, 30.0f}) == NumberBoxView::kDownSpin);
    CHECK(visual->spinAt(view, Point{167.0f, 10.0f}) == NumberBoxView::kNoSpin);
    CHECK(visual->spinAt(view, Point{100.0f, 10.0f}) == NumberBoxView::kNoSpin);

    const float unbounded = std::numeric_limits<float>::infinity();
    const jewel::Size natural = visual->measure(view, jewel::Size{unbounded, unbounded},
                                                jewel::Size{120.0f, 40.0f});
    CHECK(natural.width == 154.0f);
    CHECK(natural.height == 40.0f);
    // 可用宽度不够时夹到可用宽度，高度仍至少 40。
    const jewel::Size clamped = visual->measure(view, jewel::Size{100.0f, unbounded},
                                                jewel::Size{120.0f, 40.0f});
    CHECK(clamped.width == 100.0f);
    CHECK(clamped.height == 40.0f);

    // 控件太窄时先缩步进列、再缩文本框；缝只在放得下时留。
    NumberBoxView narrow = view;
    narrow.bounds = Rect{0.0f, 0.0f, 20.0f, 40.0f};
    CHECK(visual->fieldBounds(narrow) == Rect{0.0f, 0.0f, 0.0f, 40.0f});
    CHECK(visual->spinAt(narrow, Point{10.0f, 10.0f}) == NumberBoxView::kUpSpin);
    narrow.bounds = Rect{0.0f, 0.0f, 0.0f, 40.0f};
    CHECK(visual->spinAt(narrow, Point{10.0f, 10.0f}) == NumberBoxView::kNoSpin);
}

TEST_CASE("NumberBox preserves uncommitted input across a rebuild", "[numberbox]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    const Element declaration = NumberBox(42.0);
    CHECK(declaration.children().empty());
    auto root = reconciler.mount(declaration, dispatcher);
    REQUIRE(root);
    REQUIRE(root->children().size() == 1);
    auto* field = dynamic_cast<TextBox*>(root->children().front().get());
    REQUIRE(field);
    field->text("-");
    const auto stats = reconciler.reconcile(declaration, *root);
    CHECK(stats.reused == 0);
    REQUIRE(root->children().size() == 1);
    REQUIRE(root->children().front().get() == field);
    CHECK(field->text() == "-");
}

TEST_CASE("Typing into a number box only changes the value when committed", "[numberbox]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    Ref<Widget> root = reconciler.mount(
        Column().children({
            Element(Button("前")),
            Element(NumberBox()),
            Element(Button("后")),
        }),
        dispatcher);
    REQUIRE(root);
    jewel::detail::measureWidget(*root, jewel::Size{kWidth, 200.0f});
    jewel::detail::arrangeWidget(*root, jewel::Rect{0.0f, 0.0f, kWidth, 200.0f});
    REQUIRE(root->children().size() == 3);
    auto* before = dynamic_cast<Button*>(root->children()[0].get());
    auto* box = dynamic_cast<NumberBox*>(root->children()[1].get());
    auto* after = dynamic_cast<Button*>(root->children()[2].get());
    REQUIRE(before != nullptr);
    REQUIRE(box != nullptr);
    REQUIRE(after != nullptr);
    REQUIRE(box->children().size() == 1);
    auto* field = dynamic_cast<TextBox*>(box->children()[0].get());
    REQUIRE(field != nullptr);

    std::vector<double> reported;
    box->onValueChanged([&reported](double value) { reported.push_back(value); });

    InputRouter router(*root);
    // Tab 从上一个控件落到数字框里的文本框（整只控件唯一停靠点）。
    REQUIRE(router.focus().focus(*before));
    router.keyDown(KeyCode::Tab, Modifier::None, false);
    CHECK(router.focus().focused() == field);

    // 键入期间不改值，按 Enter 才提交。
    field->selectAll();
    router.textInput("42");
    CHECK(box->text() == "42");
    CHECK(box->value() == 0.0);
    CHECK(reported.empty());
    router.keyDown(KeyCode::Enter, Modifier::None, false);
    CHECK(box->value() == 42.0);
    CHECK(box->text() == "42");
    REQUIRE(reported.size() == 1);
    CHECK(reported[0] == 42.0);

    // 合法但写着小数点的文本：不回调，只把文本改回规范格式。
    field->selectAll();
    router.textInput("42.0");
    router.keyDown(KeyCode::Enter, Modifier::None, false);
    CHECK(box->value() == 42.0);
    CHECK(box->text() == "42");
    CHECK(reported.size() == 1);

    // 非法文本：在输入阶段就被拒绝，不进入文本框也不回调。
    field->selectAll();
    router.textInput("abc");
    CHECK(box->text() == "42");
    router.keyDown(KeyCode::Enter, Modifier::None, false);
    CHECK(box->value() == 42.0);
    CHECK(box->text() == "42");
    CHECK(reported.size() == 1);

    // 超出范围的输入夹进范围，再提交。
    box->maximum(100.0);
    field->selectAll();
    router.textInput("150");
    router.keyDown(KeyCode::Enter, Modifier::None, false);
    CHECK(box->value() == 100.0);
    CHECK(box->text() == "100");
    REQUIRE(reported.size() == 2);
    CHECK(reported[1] == 100.0);

    // 允许首尾空白。
    field->selectAll();
    router.textInput(" 25 ");
    router.keyDown(KeyCode::NumpadEnter, Modifier::None, false);
    CHECK(box->value() == 25.0);
    CHECK(box->text() == "25");
    REQUIRE(reported.size() == 3);

    // Esc 丢弃未提交的文本，回到当前取值的写法。
    field->selectAll();
    router.textInput("99");
    router.keyDown(KeyCode::Escape, Modifier::None, false);
    CHECK(box->value() == 25.0);
    CHECK(box->text() == "25");
    CHECK(reported.size() == 3);

    // 失焦也提交：Tab 走到下一个按钮时把草稿提交掉。
    field->selectAll();
    router.textInput("7.5");
    CHECK(box->value() == 25.0);
    router.keyDown(KeyCode::Tab, Modifier::None, false);
    CHECK(router.focus().focused() == after);
    CHECK(box->value() == 7.5);
    CHECK(box->text() == "7.5");
    REQUIRE(reported.size() == 4);
    CHECK(reported[3] == 7.5);

    // 公开的 commit() 与按 Enter 同义。
    REQUIRE(router.focus().focus(*field));
    field->selectAll();
    router.textInput("8");
    box->commit();
    CHECK(box->value() == 8.0);
    CHECK(box->text() == "8");
    REQUIRE(reported.size() == 5);
}

TEST_CASE("A number box filters non-numeric input and optionally groups thousands",
          "[numberbox]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    Page page = mountNumber(dispatcher, reconciler);
    NumberBox& box = *page.box;
    TextBox& field = *page.field;
    box.minimum(-10000000.0).maximum(10000000.0);
    InputRouter router(*page.root);
    REQUIRE(router.focus().focus(field));

    // 字母与其它非数字字符在键入阶段就被拒绝。
    field.selectAll();
    router.textInput("abc");
    CHECK(field.text() == "0");
    router.textInput("12a");
    CHECK(field.text() == "0");
    router.textInput("12");
    CHECK(field.text() == "12");
    router.textInput(".");
    CHECK(field.text() == "12.");
    router.textInput("x");
    CHECK(field.text() == "12.");
    router.textInput("5");
    CHECK(field.text() == "12.5");
    router.textInput(".");
    CHECK(field.text() == "12.5");
    router.keyDown(KeyCode::Enter, Modifier::None, false);
    CHECK(box.value() == 12.5);
    CHECK(box.text() == "12.5");

    // 正负号只能出现在开头；只输入符号或小数点可以继续补全。
    field.selectAll();
    router.textInput("-");
    router.textInput(".");
    router.textInput("5");
    CHECK(field.text() == "-.5");
    router.textInput("x");
    CHECK(field.text() == "-.5");
    router.keyDown(KeyCode::Enter, Modifier::None, false);
    CHECK(box.value() == -0.5);
    CHECK(box.text() == "-0.5");

    // 默认不显示千分位；开启后程序化写入、提交与步进都自动分组。
    CHECK_FALSE(box.thousandsSeparator());
    box.value(1234567.5);
    CHECK(box.text() == "1234567.5");
    box.thousandsSeparator(true);
    CHECK(box.text() == "1,234,567.5");
    box.value(-1234.0);
    CHECK(box.text() == "-1,234");
    box.value(999.0);
    CHECK(box.text() == "999");
    box.value(1000.0);
    CHECK(box.text() == "1,000");
    box.step(1.0);
    router.keyDown(KeyCode::Up, Modifier::None, false);
    CHECK(box.value() == 1001.0);
    CHECK(box.text() == "1,001");

    // 开启千分位后可粘贴/输入带逗号的数字，提交后按分组重新排版。
    box.maximum(9999999.0);
    field.selectAll();
    router.textInput("1,234,567");
    CHECK(field.text() == "1,234,567");
    router.keyDown(KeyCode::Enter, Modifier::None, false);
    CHECK(box.value() == 1234567.0);
    CHECK(box.text() == "1,234,567");
    field.selectAll();
    router.textInput("1234.5");
    router.keyDown(KeyCode::Enter, Modifier::None, false);
    CHECK(box.value() == 1234.5);
    CHECK(box.text() == "1,234.5");
    // 非数字仍被拒绝；关闭千分位后文本立即恢复普通写法。
    field.selectAll();
    router.textInput("1,23a");
    CHECK(field.text() == "1,234.5");
    box.thousandsSeparator(false);
    CHECK(box.text() == "1234.5");
}

TEST_CASE("A number box steps with its keys and spin buttons", "[numberbox]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    Page page = mountNumber(dispatcher, reconciler);
    NumberBox& box = *page.box;
    TextBox& field = *page.field;
    box.minimum(0.0).maximum(12.0).step(2.0).largeStep(5.0).value(10.0);

    std::vector<double> reported;
    box.onValueChanged([&reported](double value) { reported.push_back(value); });

    InputRouter router(*page.root);
    REQUIRE(router.focus().focus(field));

    // 键盘：上/下按 step 步进，PageUp/PageDown 按 largeStep，到头夹住且不回调。
    router.keyDown(KeyCode::Up, Modifier::None, false);
    CHECK(box.value() == 12.0);
    router.keyDown(KeyCode::Up, Modifier::None, false);
    CHECK(box.value() == 12.0);
    CHECK(reported.size() == 1);
    router.keyDown(KeyCode::Down, Modifier::None, false);
    CHECK(box.value() == 10.0);
    router.keyDown(KeyCode::PageDown, Modifier::None, false);
    CHECK(box.value() == 5.0);
    router.keyDown(KeyCode::PageUp, Modifier::None, false);
    CHECK(box.value() == 10.0);
    CHECK(reported.size() == 4);
    // 按键被数字框消费，不会漏给文本框去移动光标。
    CHECK(router.keyDown(KeyCode::Up, Modifier::None, false));

    // 文本里合法但未提交的内容是步进的起点；步进结果替换掉草稿。
    field.selectAll();
    router.textInput("3");
    router.keyDown(KeyCode::Up, Modifier::None, false);
    CHECK(box.value() == 5.0);
    CHECK(box.text() == "5");
    REQUIRE(!reported.empty());
    CHECK(reported.back() == 5.0);

    // 步长为 0 时方向键不再改变取值。
    box.step(0.0);
    const std::size_t countWithZeroStep = reported.size();
    router.keyDown(KeyCode::Up, Modifier::None, false);
    CHECK(box.value() == 5.0);
    CHECK(box.text() == "5");
    CHECK(reported.size() == countWithZeroStep);

    // 步进按钮：整宽 300 → 步进列 x=268..300，上半（y<20）加、下半减。
    box.maximum(100.0);
    box.step(2.0).value(10.0);
    reported.clear();
    const Point upCentre{284.0f, 10.0f};
    const Point downCentre{284.0f, 30.0f};

    // 按下时还没变，同一按钮上松开才算一步。
    router.pointerDown(upCentre);
    CHECK(box.value() == 10.0);
    CHECK(reported.empty());
    router.pointerUp(upCentre);
    CHECK(box.value() == 12.0);
    REQUIRE(reported.size() == 1);
    CHECK(reported[0] == 12.0);
    router.pointerDown(downCentre);
    router.pointerUp(downCentre);
    CHECK(box.value() == 10.0);

    // 跨按钮松开、Cancel、按在缝里都不步进。
    router.pointerDown(upCentre);
    router.pointerMove(downCentre);
    router.pointerUp(downCentre);
    CHECK(box.value() == 10.0);
    router.pointerDown(upCentre);
    router.pointerCancel(upCentre);
    CHECK(box.value() == 10.0);
    router.pointerDown(Point{267.0f, 10.0f});
    router.pointerUp(Point{267.0f, 10.0f});
    CHECK(box.value() == 10.0);
    CHECK(reported.size() == 2);

    // 点步进按钮会让文本框失焦：先提交草稿，再按提交后的值步进。
    REQUIRE(router.focus().focus(field));
    field.selectAll();
    router.textInput("40");
    box.maximum(100.0);
    router.pointerDown(upCentre);
    router.pointerUp(upCentre);
    CHECK(box.value() == 42.0);
    CHECK(box.text() == "42");
    REQUIRE(reported.size() == 4);
    CHECK(reported[2] == 40.0);
    CHECK(reported[3] == 42.0);

    // 禁用后步进按钮不响应，内部文本框也一并禁用。
    box.enabled(false);
    CHECK_FALSE(box.isEnabled());
    CHECK_FALSE(field.isEnabled());
    const std::size_t countDisabled = reported.size();
    router.pointerDown(upCentre);
    router.pointerUp(upCentre);
    CHECK(box.value() == 42.0);
    CHECK(reported.size() == countDisabled);
    router.keyDown(KeyCode::Up, Modifier::None, false);
    CHECK(box.value() == 42.0);
    box.enabled(true);
    CHECK(field.isEnabled());
    router.pointerDown(upCentre);
    router.pointerUp(upCentre);
    CHECK(box.value() == 44.0);
}

TEST_CASE("Spin button state layers follow the pointer and fade on disable", "[numberbox]") {
    JEWEL_SKIP_UNLESS_MD3();
    Dispatcher dispatcher;
    Reconciler reconciler;
    Page page = mountNumber(dispatcher, reconciler);
    NumberBox& box = *page.box;
    box.value(0.0);

    // 填充式步进列：整列容器与中间的分隔线（列高与文本框一致）。
    const float height = page.box->layoutBounds().height;
    const float middle = height * 0.5f;
    const Rect upHalf{268.0f, 0.0f, 32.0f, middle};
    const Rect downHalf{268.0f, middle, 32.0f, height - middle};
    const Point upCentre{284.0f, middle * 0.5f};
    const Point downCentre{284.0f, middle + (height - middle) * 0.5f};

    std::vector<Rect> painted = fills(*page.root);
    CHECK(hasFill(painted, Rect{268.0f, 0.0f, 32.0f, height}));
    CHECK(hasFill(painted, Rect{274.0f, middle - 0.5f, 20.0f, 1.0f}));
    CHECK_FALSE(hasFill(painted, upHalf));

    InputRouter router(*page.root);
    // 悬停上半：状态层只盖上半格。
    router.pointerMove(upCentre);
    painted = fills(*page.root);
    CHECK(hasFill(painted, upHalf));
    CHECK_FALSE(hasFill(painted, downHalf));

    // 悬停下半：换到下半格。
    router.pointerMove(downCentre);
    painted = fills(*page.root);
    CHECK_FALSE(hasFill(painted, upHalf));
    CHECK(hasFill(painted, downHalf));

    // 按下也一样盖住按着的那半格。
    router.pointerDown(downCentre);
    painted = fills(*page.root);
    CHECK(hasFill(painted, downHalf));
    router.pointerUp(downCentre);

    // 移出控件：状态层消失。
    router.pointerLeave();
    painted = fills(*page.root);
    CHECK_FALSE(hasFill(painted, upHalf));
    CHECK_FALSE(hasFill(painted, downHalf));

    // 悬停时被禁用：状态层收起。
    router.pointerMove(upCentre);
    CHECK(hasFill(fills(*page.root), upHalf));
    box.enabled(false);
    painted = fills(*page.root);
    CHECK_FALSE(hasFill(painted, upHalf));
}

TEST_CASE("A number box element carries its properties, binding and command", "[numberbox]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    int fired = 0;
    jewel::Property<double> bound{20.0};
    Ref<Widget> root = reconciler.mount(
        Column().children({
            Element(NumberBox())
                .withProperty(NumberBox::MinimumProperty, 0.0)
                .withProperty(NumberBox::MaximumProperty, 100.0)
                .withBinding(NumberBox::ValueProperty, jewel::bindTwoWay(bound))
                .withProperty(NumberBox::StepProperty, 5.0)
                .withProperty(NumberBox::LargeStepProperty, 25.0)
                .withProperty(NumberBox::PlaceholderProperty, std::string("数量"))
                .withProperty(NumberBox::VariantProperty, std::string("outlined"))
                .withProperty(NumberBox::ThousandsSeparatorProperty, true)
                .withCommand(jewel::Command([&fired] { ++fired; })),
        }),
        dispatcher);
    REQUIRE(root);
    jewel::detail::measureWidget(*root, jewel::Size{kWidth, 120.0f});
    jewel::detail::arrangeWidget(*root, jewel::Rect{0.0f, 0.0f, kWidth, 120.0f});
    REQUIRE(root->children().size() == 1);
    auto* box = dynamic_cast<NumberBox*>(root->children()[0].get());
    REQUIRE(box != nullptr);
    REQUIRE(box->children().size() == 1);
    auto* field = dynamic_cast<TextBox*>(box->children()[0].get());
    REQUIRE(field != nullptr);

    CHECK(box->minimum() == 0.0);
    CHECK(box->maximum() == 100.0);
    CHECK(box->value() == 20.0);
    CHECK(box->text() == "20");
    CHECK(box->step() == 5.0);
    CHECK(box->largeStep() == 25.0);
    CHECK(box->placeholder() == "数量");
    CHECK(field->placeholder() == "数量");
    CHECK(box->variant() == "outlined");
    CHECK(field->variant() == "outlined");
    CHECK(box->thousandsSeparator());

    // 用户步进：值、双向绑定与命令一起走。
    InputRouter router(*root);
    REQUIRE(router.focus().focus(*field));
    router.keyDown(KeyCode::Up, Modifier::None, false);
    CHECK(box->value() == 25.0);
    CHECK(bound.get() == 25.0);
    CHECK(fired == 1);

    // 程序化写入：绑定更新，不触发命令；千分位只改变显示文本。
    box->value(30.0);
    CHECK(bound.get() == 30.0);
    CHECK(fired == 1);
    box->maximum(2000.0);
    box->value(1500.0);
    CHECK(box->text() == "1,500");
    CHECK(bound.get() == 1500.0);
    CHECK(fired == 1);
}
