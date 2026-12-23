// Snackbar（设计 05 §7.1）：底部容器、动作/关闭按钮、键盘目标、自动收起与窗口接管。
//
// 用例通过真实的 `InputRouter` 驱动：指针点击、悬停、左右方向键、`Enter`/`Esc` 都走
// 完整条路，几何则问当前设计包的 `SnackbarVisual`，因此不依赖具体的内边距数字。

#include <catch_amalgamated.hpp>
#include <jewel/animation/animation_handle.hpp>
#include <jewel/animation/animated_value.hpp>
#include <jewel/graphics/border_style.hpp>
#include <jewel/graphics/shadow_style.hpp>
#include <jewel/style/control_visual.hpp>
#include <jewel/style/theme.hpp>
#include <jewel/ui/command.hpp>
#include <jewel/ui/controls/button.hpp>
#include <jewel/ui/controls/snackbar.hpp>
#include <jewel/ui/controls/stack.hpp>
#include <jewel/ui/element.hpp>
#include <jewel/ui/input.hpp>
#include <jewel/ui/paint_context.hpp>
#include <jewel/ui/widget.hpp>
#include <jewel/ui/window.hpp>
#include <jewel/ui/properties.hpp>

#include "ui/input_internal.hpp"
#include "ui/internal.hpp"
#include "ui/reconciler.hpp"
#include "ui/widget_internal.hpp"

#include <chrono>
#include <memory>
#include <string>
#include <vector>
#include "support/design_guard.hpp"

using jewel::Button;
using jewel::Column;
using jewel::Command;
using jewel::Dispatcher;
using jewel::Element;
using jewel::InputRouter;
using jewel::KeyCode;
using jewel::Modifier;
using jewel::Point;
using jewel::Rect;
using jewel::Ref;
using jewel::Snackbar;
using jewel::SnackbarResult;
using jewel::Widget;
using jewel::Window;
using jewel::WindowOptions;

namespace {

// 只回答"令牌原样返回"的视觉宿主：用来直接问当前设计包的 `SnackbarVisual` 要几何。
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

void layoutSnackbar(Snackbar& snackbar, float width = 480.0f, float height = 360.0f) {
    jewel::detail::measureWidget(snackbar, jewel::Size{width, height});
    jewel::detail::arrangeWidget(snackbar, Rect{0.0f, 0.0f, width, height});
}

jewel::style::SnackbarView viewOf(const Snackbar& snackbar) {
    return jewel::style::SnackbarView{
        .theme = snackbar.theme(),
        .text = snackbar.text(),
        .action = snackbar.action(),
        .closeIcon = snackbar.closeIcon(),
        .bounds = snackbar.layoutBounds(),
        .hovered = snackbar.hoveredTarget(),
        .active = snackbar.activeTarget(),
        .focused = snackbar.isFocused(),
        .dpiScale = snackbar.dpiScale(),
    };
}

Rect cardBounds(const Snackbar& snackbar) {
    VisualHostProbe host;
    const std::unique_ptr<jewel::style::SnackbarVisual> visual =
        jewel::style::createSnackbarVisual(host);
    return visual->cardBounds(viewOf(snackbar));
}

Rect targetBounds(const Snackbar& snackbar, std::size_t target) {
    VisualHostProbe host;
    const std::unique_ptr<jewel::style::SnackbarVisual> visual =
        jewel::style::createSnackbarVisual(host);
    return visual->targetBounds(viewOf(snackbar), target);
}

Point targetCentre(const Snackbar& snackbar, std::size_t target) {
    const Rect box = targetBounds(snackbar, target);
    return Point{box.x + box.width * 0.5f, box.y + box.height * 0.5f};
}

} // namespace

TEST_CASE("A snackbar reports whether its action or close affordance was used",
          "[snackbar]") {
    Dispatcher dispatcher;
    Ref<Snackbar> snackbar(new Snackbar(dispatcher));
    snackbar->text("已删除 3 项");
    snackbar->action("撤销");
    snackbar->closeIcon(true);
    layoutSnackbar(*snackbar);

    std::vector<SnackbarResult> reported;
    snackbar->onClosed([&reported](SnackbarResult result) { reported.push_back(result); });

    InputRouter router(*snackbar);
    const Point action = targetCentre(*snackbar, jewel::style::SnackbarView::kAction);
    router.pointerMove(action);
    CHECK(snackbar->hoveredTarget() == jewel::style::SnackbarView::kAction);
    router.pointerDown(action);
    router.pointerUp(action);
    CHECK(snackbar->isClosed());
    CHECK(snackbar->result() == SnackbarResult::Action);
    REQUIRE(reported.size() == 1);
    CHECK(reported[0] == SnackbarResult::Action);

    // 结束之后再调 close：不重复回调，也不改结果。
    snackbar->close(SnackbarResult::Dismissed);
    CHECK(reported.size() == 1);
    CHECK(snackbar->result() == SnackbarResult::Action);

    // 关闭按钮以 Dismissed 结束。
    Ref<Snackbar> second(new Snackbar(dispatcher));
    second->text("保存成功");
    second->closeIcon(true);
    layoutSnackbar(*second);
    std::vector<SnackbarResult> secondReported;
    second->onClosed(
        [&secondReported](SnackbarResult result) { secondReported.push_back(result); });
    InputRouter secondRouter(*second);
    const Point close = targetCentre(*second, jewel::style::SnackbarView::kClose);
    secondRouter.pointerMove(close);
    CHECK(second->hoveredTarget() == jewel::style::SnackbarView::kClose);
    secondRouter.pointerDown(close);
    secondRouter.pointerUp(close);
    CHECK(second->isClosed());
    CHECK(second->result() == SnackbarResult::Dismissed);
    REQUIRE(secondReported.size() == 1);
    CHECK(secondReported[0] == SnackbarResult::Dismissed);
}

TEST_CASE("A snackbar ignores clicks outside its targets and releases presses cleanly",
          "[snackbar]") {
    Dispatcher dispatcher;
    Ref<Snackbar> snackbar(new Snackbar(dispatcher));
    snackbar->text("已保存");
    snackbar->action("撤销");
    layoutSnackbar(*snackbar);
    std::vector<SnackbarResult> reported;
    snackbar->onClosed([&reported](SnackbarResult result) { reported.push_back(result); });

    InputRouter router(*snackbar);
    const Point action = targetCentre(*snackbar, jewel::style::SnackbarView::kAction);
    // 按在动作上、抬到容器正文里：不算点击。
    router.pointerMove(action);
    router.pointerDown(action);
    router.pointerUp(Point{cardBounds(*snackbar).x + 8.0f, cardBounds(*snackbar).y + 8.0f});
    CHECK_FALSE(snackbar->isClosed());
    CHECK(reported.empty());

    // 点在容器正文：悬停不落到任何目标上，按下抬起也不触发。
    const Point body{cardBounds(*snackbar).x + 8.0f, cardBounds(*snackbar).y + 8.0f};
    router.pointerMove(body);
    CHECK(snackbar->hoveredTarget() == Snackbar::kNoAction);
    router.pointerDown(body);
    router.pointerUp(body);
    CHECK_FALSE(snackbar->isClosed());
    CHECK(reported.empty());

    // 按下被取消：按下态收回，抬起也不会结算成点击。
    router.pointerMove(action);
    router.pointerDown(action);
    router.pointerCancel(action);
    router.pointerUp(action);
    CHECK_FALSE(snackbar->isClosed());
    CHECK(reported.empty());
}

TEST_CASE("Keyboard focus moves between snackbar targets and Escape dismisses it",
          "[snackbar]") {
    Dispatcher dispatcher;
    Ref<Snackbar> snackbar(new Snackbar(dispatcher));
    snackbar->text("后台任务已完成");
    snackbar->action("查看");
    snackbar->closeIcon(true);
    layoutSnackbar(*snackbar);
    std::vector<SnackbarResult> reported;
    snackbar->onClosed([&reported](SnackbarResult result) { reported.push_back(result); });

    InputRouter router(*snackbar);
    REQUIRE(router.focus().focus(*snackbar));
    // 焦点落到消息条上：高亮默认落在动作按钮。
    CHECK(snackbar->activeTarget() == jewel::style::SnackbarView::kAction);
    router.keyDown(KeyCode::Right);
    CHECK(snackbar->activeTarget() == jewel::style::SnackbarView::kClose);
    router.keyDown(KeyCode::Left);
    CHECK(snackbar->activeTarget() == jewel::style::SnackbarView::kAction);
    router.keyDown(KeyCode::Enter);
    CHECK(snackbar->isClosed());
    CHECK(snackbar->result() == SnackbarResult::Action);
    REQUIRE(reported.size() == 1);

    // 不可用 Esc 时焦点留在控件上、按键不结束消息条；关掉后 Esc 以 Dismissed 结束。
    Ref<Snackbar> second(new Snackbar(dispatcher));
    second->text("不可取消");
    second->closeIcon(true);
    second->dismissOnEscape(false);
    layoutSnackbar(*second);
    std::vector<SnackbarResult> secondReported;
    second->onClosed(
        [&secondReported](SnackbarResult result) { secondReported.push_back(result); });
    InputRouter secondRouter(*second);
    REQUIRE(secondRouter.focus().focus(*second));
    CHECK(second->activeTarget() == jewel::style::SnackbarView::kClose);
    secondRouter.keyDown(KeyCode::Escape);
    CHECK_FALSE(second->isClosed());
    second->dismissOnEscape(true);
    secondRouter.keyDown(KeyCode::Escape);
    CHECK(second->isClosed());
    CHECK(second->result() == SnackbarResult::Dismissed);
    REQUIRE(secondReported.size() == 1);
    CHECK(secondReported[0] == SnackbarResult::Dismissed);
}

TEST_CASE("A snackbar sits at the bottom of its host and follows MD3 measurements",
          "[snackbar]") {
    JEWEL_SKIP_UNLESS_MD3();
    Dispatcher dispatcher;
    Ref<Snackbar> snackbar(new Snackbar(dispatcher));
    snackbar->text("Single-line snackbar with action");
    snackbar->action("Action");
    layoutSnackbar(*snackbar, 640.0f, 400.0f);

    VisualHostProbe host;
    const std::unique_ptr<jewel::style::SnackbarVisual> visual =
        jewel::style::createSnackbarVisual(host);
    const jewel::style::SnackbarView view = viewOf(*snackbar);
    const Rect card = visual->cardBounds(view);
    REQUIRE_FALSE(card.isEmpty());
    // 底部居中，底边距窗口 16 DIP；单行高 48 DIP，宽在 344..672 之间。
    CHECK(card.bottom() == Catch::Approx(384.0f).margin(0.01f));
    CHECK(card.x + card.width * 0.5f == Catch::Approx(320.0f).margin(0.01f));
    CHECK(card.height == Catch::Approx(48.0f));
    CHECK(card.width >= 344.0f);
    CHECK(card.width <= 672.0f);

    // 动作按钮在右端，距容器右边 8 DIP；消息文字从左侧 16 DIP 开始。
    const Rect action = visual->targetBounds(view, jewel::style::SnackbarView::kAction);
    REQUIRE_FALSE(action.isEmpty());
    CHECK(action.right() == Catch::Approx(card.right() - 8.0f).margin(0.01f));
    CHECK(action.height == Catch::Approx(40.0f));
    CHECK(visual->targetAt(view, targetCentre(*snackbar, jewel::style::SnackbarView::kAction)) ==
          jewel::style::SnackbarView::kAction);
    CHECK(visual->targetAt(view, Point{card.x + 4.0f, card.y + 4.0f}) ==
          jewel::style::SnackbarView::kNoAction);
    CHECK(visual->targetAt(view, Point{8.0f, 8.0f}) ==
          jewel::style::SnackbarView::kNoAction);

    // 关闭按钮占 48 DIP 的右端槽，交互区域是居中的 40 DIP。
    Ref<Snackbar> withClose(new Snackbar(dispatcher));
    withClose->text("Singe-line snackbar with close");
    withClose->closeIcon(true);
    layoutSnackbar(*withClose, 640.0f, 400.0f);
    const jewel::style::SnackbarView closeView = viewOf(*withClose);
    const Rect closeCard = visual->cardBounds(closeView);
    const Rect close = visual->targetBounds(closeView, jewel::style::SnackbarView::kClose);
    REQUIRE_FALSE(close.isEmpty());
    CHECK(close.width == Catch::Approx(40.0f));
    CHECK(close.height == Catch::Approx(40.0f));
    CHECK(close.right() == Catch::Approx(closeCard.right() - 4.0f).margin(0.01f));
    CHECK(visual->targetAt(closeView, targetCentre(*withClose, jewel::style::SnackbarView::kClose)) ==
          jewel::style::SnackbarView::kClose);

    // 窄宿主（< 600 DIP）：容器铺满可用宽度（两边各留 16 DIP），长文本折成两行、
    // 容器高 68 DIP；文字仍被夹在容器之内。
    Ref<Snackbar> narrow(new Snackbar(dispatcher));
    narrow->text("这是一段足够长的消息文字，用来在窄窗口里折成两行");
    narrow->action("知道了");
    layoutSnackbar(*narrow, 360.0f, 300.0f);
    const jewel::style::SnackbarView narrowView = viewOf(*narrow);
    const Rect narrowCard = visual->cardBounds(narrowView);
    CHECK(narrowCard.width == Catch::Approx(328.0f).margin(0.01f));
    CHECK(narrowCard.x == Catch::Approx(16.0f).margin(0.01f));
    CHECK(narrowCard.height >= 48.0f);
    CHECK(narrowCard.height <= 68.0f);
    CHECK(narrowCard.bottom() <= 284.0f + 0.01f);
}

TEST_CASE("Snackbar properties drive measurement, payloads and commands", "[snackbar]") {
    Dispatcher dispatcher;
    jewel::detail::Reconciler reconciler;

    Snackbar source;
    source.text("消息");
    source.action("动作");
    source.closeIcon(true);
    source.duration(std::chrono::milliseconds(1500));
    CHECK(source.duration() == std::chrono::milliseconds(1500));
    std::vector<SnackbarResult> reported;
    source.onClosed([&reported](SnackbarResult result) { reported.push_back(result); });

    Ref<Widget> root = reconciler.mount(Column().children({source}), dispatcher);
    REQUIRE(root != nullptr);
    REQUIRE(root->children().size() == 1);
    auto* snackbar = dynamic_cast<Snackbar*>(root->children()[0].get());
    REQUIRE(snackbar != nullptr);
    CHECK(snackbar->text() == "消息");
    CHECK(snackbar->action() == "动作");
    CHECK(snackbar->closeIcon());
    CHECK(snackbar->duration() == std::chrono::milliseconds(1500));

    const auto measure = snackbar->measureVersion();
    snackbar->setProperty(Snackbar::TextProperty, std::string("更长的消息文字"));
    CHECK(snackbar->text() == "更长的消息文字");
    CHECK(snackbar->measureVersion() == measure + 1);

    // 动作清空：悬停/高亮若停在动作上，下标回到"没有"。
    layoutSnackbar(*snackbar);
    InputRouter router(*root);
    REQUIRE(router.focus().focus(*snackbar));
    REQUIRE(snackbar->activeTarget() == jewel::style::SnackbarView::kAction);
    snackbar->action({});
    CHECK(snackbar->action().empty());
    CHECK(snackbar->activeTarget() == Snackbar::kNoAction);

    // 负时长按 0 处理（不自动收起）。
    snackbar->duration(std::chrono::milliseconds(-5));
    CHECK(snackbar->duration() == std::chrono::milliseconds::zero());

    // 关闭回调随元素载荷往返。
    snackbar->close(SnackbarResult::Action);
    REQUIRE(reported.size() == 1);
    CHECK(reported[0] == SnackbarResult::Action);

    int runs = 0;
    Ref<Widget> commandedRoot = reconciler.mount(
        Column().children({Snackbar() | jewel::properties::OnCommand << [&runs] { ++runs; }}),
        dispatcher);
    REQUIRE(commandedRoot != nullptr);
    auto* commanded = dynamic_cast<Snackbar*>(commandedRoot->children()[0].get());
    REQUIRE(commanded != nullptr);
    commanded->close(SnackbarResult::Dismissed);
    CHECK(runs == 1);
}

TEST_CASE("A window hosts a snackbar as a bottom overlay without eating clicks outside it",
          "[snackbar]") {
    Dispatcher dispatcher;
    Ref<Window> window(new Window(WindowOptions{}, dispatcher));
    CHECK_FALSE(window->isSnackbarOpen());
    CHECK(window->currentSnackbar() == nullptr);

    Ref<Snackbar> snackbar(new Snackbar(dispatcher));
    snackbar->text("已保存");
    snackbar->action("撤销");
    snackbar->closeIcon(true);
    snackbar->duration(std::chrono::milliseconds::zero());
    std::vector<SnackbarResult> reported;
    snackbar->onClosed([&reported](SnackbarResult result) { reported.push_back(result); });

    window->showSnackbar(snackbar);
    CHECK(window->isSnackbarOpen());
    CHECK(window->currentSnackbar() == snackbar.get());
    REQUIRE(window->children().size() == 1);
    CHECK(window->children().back().get() == snackbar.get());
    CHECK(snackbar->parent() == window.get());

    jewel::detail::measureWidget(*window, jewel::Size{400.0f, 300.0f});
    jewel::detail::arrangeWidget(*window, Rect{0.0f, 0.0f, 400.0f, 300.0f});
    CHECK(snackbar->layoutBounds() == (Rect{0.0f, 0.0f, 400.0f, 300.0f}));

    // 只有容器本体命中：容器中央落在消息条上，窗口左上角的空白落不到它身上。
    const Rect card = cardBounds(*snackbar);
    const Point inside{card.x + card.width * 0.5f, card.y + card.height * 0.5f};
    CHECK(window->hitTest(inside).target.get() == snackbar.get());
    CHECK(window->hitTest(Point{8.0f, 8.0f}).target.get() != snackbar.get());

    // 不在窗口显示期间（没有原生窗口）时，收起立即完成：摘除、回调一次、焦点清掉。
    window->dismissSnackbar();
    CHECK_FALSE(window->isSnackbarOpen());
    CHECK(window->currentSnackbar() == nullptr);
    CHECK(window->children().empty());
    CHECK(snackbar->isClosed());
    CHECK(snackbar->result() == SnackbarResult::Dismissed);
    REQUIRE(reported.size() == 1);
    CHECK(reported[0] == SnackbarResult::Dismissed);

    // 没有消息条时 dismiss 是空操作；再次显示会替换上一条并结束它。
    window->dismissSnackbar();
    CHECK(reported.size() == 1);

    Ref<Snackbar> first(new Snackbar(dispatcher));
    Ref<Snackbar> second(new Snackbar(dispatcher));
    first->text("第一条");
    second->text("第二条");
    window->showSnackbar(first);
    window->showSnackbar(second);
    CHECK(window->currentSnackbar() == second.get());
    CHECK(first->isClosed());
    CHECK(first->result() == SnackbarResult::Replaced);
    CHECK(window->children().size() == 1);
    CHECK(window->children().back().get() == second.get());

    // 消息条自己 close() 也经由窗口：摘除、回调一次。
    second->close(SnackbarResult::Action);
    CHECK_FALSE(window->isSnackbarOpen());
    CHECK(window->currentSnackbar() == nullptr);
    CHECK(window->children().empty());
    CHECK(second->result() == SnackbarResult::Action);
}

TEST_CASE("A snackbar's reveal progress fades the whole card and skips painting at zero",
          "[snackbar]") {
    Dispatcher dispatcher;
    Ref<Snackbar> snackbar(new Snackbar(dispatcher));
    snackbar->text("淡入");
    snackbar->action("好");
    layoutSnackbar(*snackbar, 480.0f, 320.0f);

    VisualHostProbe host;
    const std::unique_ptr<jewel::style::SnackbarVisual> visual =
        jewel::style::createSnackbarVisual(host);
    jewel::style::SnackbarView view = viewOf(*snackbar);

    view.reveal = 0.0f;
    jewel::PaintContext hidden{
        jewel::Size{snackbar->layoutBounds().width, snackbar->layoutBounds().height}};
    visual->paint(hidden, view);
    CHECK(hidden.finish().size() == 0);

    view.reveal = 0.5f;
    jewel::PaintContext half{
        jewel::Size{snackbar->layoutBounds().width, snackbar->layoutBounds().height}};
    visual->paint(half, view);
    const jewel::DisplayList halfList = half.finish();
    bool hasLayer = false;
    for (std::size_t index = 0; index < halfList.size(); ++index) {
        if (halfList[index].kind == jewel::PaintCommandKind::PushLayer) {
            hasLayer = true;
            CHECK(halfList[index].opacity == Catch::Approx(0.5f));
        }
    }
    CHECK(hasLayer);

    view.reveal = 1.0f;
    jewel::PaintContext full{
        jewel::Size{snackbar->layoutBounds().width, snackbar->layoutBounds().height}};
    visual->paint(full, view);
    const jewel::DisplayList fullList = full.finish();
    bool fullHasLayer = false;
    std::size_t shapes = 0;
    for (std::size_t index = 0; index < fullList.size(); ++index) {
        if (fullList[index].kind == jewel::PaintCommandKind::PushLayer) {
            fullHasLayer = true;
        }
        if (fullList[index].kind == jewel::PaintCommandKind::Shape) {
            ++shapes;
        }
    }
    CHECK_FALSE(fullHasLayer);
    CHECK(shapes > 0);
}
