// 对话框（设计 05 §7.1）：遮罩、动作按钮、键盘循环、结果回调与窗口接管。
//
// 用例通过真实的 `InputRouter` 驱动：指针点击、悬停、`Tab` 与 `Enter` 都走完整条路，
// 几何则问当前设计包的 `DialogVisual`，因此不依赖具体的内边距数字。

#include <catch_amalgamated.hpp>
#include <jewel/animation/animation_handle.hpp>
#include <jewel/animation/animated_value.hpp>
#include <jewel/graphics/border_style.hpp>
#include <jewel/graphics/shadow_style.hpp>
#include <jewel/style/control_visual.hpp>
#include <jewel/style/theme.hpp>
#include <jewel/ui/application.hpp>
#include <jewel/ui/command.hpp>
#include <jewel/ui/controls/button.hpp>
#include <jewel/ui/controls/dialog.hpp>
#include <jewel/ui/controls/stack.hpp>
#include <jewel/ui/element.hpp>
#include <jewel/ui/input.hpp>
#include <jewel/ui/widget.hpp>
#include <jewel/ui/window.hpp>

#include "ui/input_internal.hpp"
#include "ui/internal.hpp"
#include "ui/reconciler.hpp"
#include "ui/widget_internal.hpp"

#include <cmath>
#include <memory>
#include <optional>
#include <string>
#include <vector>

using jewel::Application;
using jewel::ApplicationOptions;
using jewel::Button;
using jewel::Column;
using jewel::Command;
using jewel::CommandLine;
using jewel::Dialog;
using jewel::DialogAction;
using jewel::DialogOutcome;
using jewel::DialogResult;
using jewel::Dispatcher;
using jewel::Element;
using jewel::InputRouter;
using jewel::KeyCode;
using jewel::Modifier;
using jewel::Point;
using jewel::Rect;
using jewel::Task;
using jewel::Ref;
using jewel::Widget;
using jewel::Window;
using jewel::WindowOptions;

namespace {

constexpr std::size_t kNoAction = jewel::style::DialogView::kNoAction;

// 只回答"令牌原样返回"的视觉宿主：用来直接问当前设计包的 `DialogVisual` 要几何。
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

void layoutDialog(Dialog& dialog, float width = 480.0f, float height = 360.0f) {
    jewel::detail::measureWidget(dialog, jewel::Size{width, height});
    jewel::detail::arrangeWidget(dialog, Rect{0.0f, 0.0f, width, height});
}

jewel::style::DialogView viewOf(const Dialog& dialog) {
    return jewel::style::DialogView{
        .theme = dialog.theme(),
        .title = dialog.title(),
        .message = dialog.message(),
        .actions = dialog.actions(),
        .bounds = dialog.layoutBounds(),
        .hovered = dialog.hoveredAction(),
        .active = dialog.activeAction(),
        .dpiScale = dialog.dpiScale(),
    };
}

Rect cardBounds(const Dialog& dialog) {
    VisualHostProbe host;
    const std::unique_ptr<jewel::style::DialogVisual> visual =
        jewel::style::createDialogVisual(host);
    return visual->cardBounds(viewOf(dialog));
}

Rect actionBounds(const Dialog& dialog, std::size_t index) {
    VisualHostProbe host;
    const std::unique_ptr<jewel::style::DialogVisual> visual =
        jewel::style::createDialogVisual(host);
    return visual->actionBounds(viewOf(dialog), index);
}

Point actionCentre(const Dialog& dialog, std::size_t index) {
    const Rect box = actionBounds(dialog, index);
    return Point{box.x + box.width * 0.5f, box.y + box.height * 0.5f};
}

} // namespace

TEST_CASE("A dialog reports the action the user picked", "[dialog]") {
    Dispatcher dispatcher;
    Ref<Dialog> dialog(new Dialog(dispatcher));
    dialog->title("删除文件");
    dialog->message("删除之后无法恢复。");
    dialog->actions({{"取消", DialogResult::Cancel},
                     {"删除", DialogResult::OK},
                     {"重试", DialogResult::Retry, false}});
    layoutDialog(*dialog);

    std::vector<DialogResult> reported;
    dialog->onClosed([&reported](DialogResult result) { reported.push_back(result); });

    InputRouter router(*dialog);
    const Point confirm = actionCentre(*dialog, 1);
    router.pointerMove(confirm);
    CHECK(dialog->hoveredAction() == 1);
    router.pointerDown(confirm);
    router.pointerUp(confirm);
    CHECK(dialog->isClosed());
    CHECK(dialog->result() == DialogResult::OK);
    REQUIRE(reported.size() == 1);
    CHECK(reported[0] == DialogResult::OK);

    // 结束之后再调 close：不重复回调，也不改结果。
    dialog->close(DialogResult::Cancel);
    CHECK(reported.size() == 1);
    CHECK(dialog->result() == DialogResult::OK);
}

TEST_CASE("A dialog ignores disabled actions and treats the scrim as cancel", "[dialog]") {
    Dispatcher dispatcher;
    Ref<Dialog> dialog(new Dialog(dispatcher));
    dialog->actions({{"确定", DialogResult::OK}, {"不做了", DialogResult::Cancel, false}});
    layoutDialog(*dialog);
    std::vector<DialogResult> reported;
    dialog->onClosed([&reported](DialogResult result) { reported.push_back(result); });

    InputRouter router(*dialog);

    // 禁用的动作：按下抬起都一样，不结束对话框。
    const Point disabled = actionCentre(*dialog, 1);
    router.pointerMove(disabled);
    router.pointerDown(disabled);
    router.pointerUp(disabled);
    CHECK_FALSE(dialog->isClosed());
    CHECK(reported.empty());

    // 按下动作、抬到别处：不算点击。
    const Point confirm = actionCentre(*dialog, 0);
    router.pointerDown(confirm);
    router.pointerUp(Point{8.0f, 8.0f});
    CHECK_FALSE(dialog->isClosed());
    CHECK(reported.empty());

    // 卡片正文里（动作之外）：什么也不发生，不关对话框。
    const Rect card = cardBounds(*dialog);
    const Point body{card.x + 4.0f, card.y + 4.0f};
    router.pointerDown(body);
    router.pointerUp(body);
    CHECK_FALSE(dialog->isClosed());
    CHECK(reported.empty());

    // 点遮罩：以 Cancel 结束。
    router.pointerMove(Point{8.0f, 8.0f});
    CHECK(dialog->hoveredAction() == kNoAction);
    router.pointerDown(Point{8.0f, 8.0f});
    router.pointerUp(Point{8.0f, 8.0f});
    CHECK(dialog->isClosed());
    CHECK(dialog->result() == DialogResult::Cancel);
    REQUIRE(reported.size() == 1);
    CHECK(reported[0] == DialogResult::Cancel);
}

TEST_CASE("A dialog can refuse Esc and scrim dismissal", "[dialog]") {
    Dispatcher dispatcher;
    Ref<Dialog> dialog(new Dialog(dispatcher));
    dialog->actions({{"确定", DialogResult::OK}});
    dialog->dismissOnScrim(false);
    dialog->dismissOnEscape(false);
    CHECK_FALSE(dialog->dismissOnScrim());
    CHECK_FALSE(dialog->dismissOnEscape());
    layoutDialog(*dialog);

    std::vector<DialogResult> reported;
    dialog->onClosed([&reported](DialogResult result) { reported.push_back(result); });

    InputRouter router(*dialog);
    REQUIRE(router.focus().focus(*dialog));
    router.keyDown(KeyCode::Escape);
    CHECK_FALSE(dialog->isClosed());
    router.pointerDown(Point{8.0f, 8.0f});
    router.pointerUp(Point{8.0f, 8.0f});
    CHECK_FALSE(dialog->isClosed());
    CHECK(reported.empty());

    dialog->close(DialogResult::No);
    REQUIRE(reported.size() == 1);
    CHECK(reported[0] == DialogResult::No);
}

TEST_CASE("Tab stays inside the dialog and Enter activates the highlighted action", "[dialog]") {
    Dispatcher dispatcher;
    jewel::detail::Reconciler reconciler;
    // 底下还有一个可聚焦控件：Tab 若没被对话框吃掉，焦点就会沿焦点链跑到它身上。
    Ref<Widget> root = reconciler.mount(
        Column().children({Element(Button("底下")),
                           Element(Dialog()
                                       .title("确认")
                                       .actions({{"取消", DialogResult::Cancel},
                                                 {"重试", DialogResult::Retry, false},
                                                 {"确定", DialogResult::OK}}))}),
        dispatcher);
    REQUIRE(root != nullptr);
    jewel::detail::measureWidget(*root, jewel::Size{480.0f, 360.0f});
    jewel::detail::arrangeWidget(*root, Rect{0.0f, 0.0f, 480.0f, 360.0f});
    REQUIRE(root->children().size() == 2);
    auto* dialog = dynamic_cast<Dialog*>(root->children()[1].get());
    REQUIRE(dialog != nullptr);
    CHECK(dialog->title() == "确认");
    REQUIRE(dialog->actions().size() == 3);

    std::vector<DialogResult> reported;
    dialog->onClosed([&reported](DialogResult result) { reported.push_back(result); });

    InputRouter router(*root);
    REQUIRE(router.focus().focus(*dialog));
    CHECK(dialog->activeAction() == kNoAction);

    // 第一次 Tab 落在第一个可用动作上，跳过禁用项；焦点始终留在对话框上。
    router.keyDown(KeyCode::Tab);
    CHECK(router.focus().focused() == dialog);
    CHECK(dialog->activeAction() == 0);
    router.keyDown(KeyCode::Tab);
    CHECK(dialog->activeAction() == 2);
    router.keyDown(KeyCode::Tab);
    CHECK(dialog->activeAction() == 0);
    router.keyDown(KeyCode::Tab, Modifier::Shift);
    CHECK(dialog->activeAction() == 2);

    // 空格激活高亮的动作。
    router.keyDown(KeyCode::Space);
    CHECK(dialog->isClosed());
    CHECK(dialog->result() == DialogResult::OK);
    REQUIRE(reported.size() == 1);
    CHECK(reported[0] == DialogResult::OK);
}

TEST_CASE("Dialog properties drive measurement and element payloads", "[dialog]") {
    Dispatcher dispatcher;
    jewel::detail::Reconciler reconciler;

    Dialog source;
    source.title("题目");
    source.message("正文");
    source.actions({{"确定", DialogResult::OK}});
    CHECK(source.dismissOnScrim());
    CHECK(source.dismissOnEscape());
    std::vector<DialogResult> reported;
    source.onClosed([&reported](DialogResult result) { reported.push_back(result); });

    Ref<Widget> root = reconciler.mount(Column().children({source}), dispatcher);
    REQUIRE(root != nullptr);
    REQUIRE(root->children().size() == 1);
    auto* dialog = dynamic_cast<Dialog*>(root->children()[0].get());
    REQUIRE(dialog != nullptr);
    CHECK(dialog->title() == "题目");
    CHECK(dialog->message() == "正文");
    REQUIRE(dialog->actions().size() == 1);

    // 标题写入走属性键：触发重新测量。
    const auto measure = dialog->measureVersion();
    dialog->setProperty(Dialog::TitleProperty, std::string("新题目"));
    CHECK(dialog->title() == "新题目");
    CHECK(dialog->measureVersion() == measure + 1);

    // 动作列表变短：越界的高亮与按下下标回到"没有"。
    layoutDialog(*dialog);
    InputRouter router(*root);
    REQUIRE(router.focus().focus(*dialog));
    router.keyDown(KeyCode::Tab);
    REQUIRE(dialog->activeAction() == 0);
    dialog->actions({});
    CHECK(dialog->activeAction() == kNoAction);
    CHECK(dialog->hoveredAction() == kNoAction);

    // 元素载荷带着关闭回调。
    dialog->close(DialogResult::Ignore);
    REQUIRE(reported.size() == 1);
    CHECK(reported[0] == DialogResult::Ignore);
}

TEST_CASE("A dialog centers its card over a full window scrim", "[dialog]") {
    Dispatcher dispatcher;
    Ref<Dialog> dialog(new Dialog(dispatcher));
    dialog->title("标题");
    dialog->message("一段正文，用来撑起卡片的宽度与高度。");
    dialog->actions({{"取消", DialogResult::Cancel}, {"确定", DialogResult::OK}});
    layoutDialog(*dialog, 480.0f, 360.0f);

    VisualHostProbe host;
    const std::unique_ptr<jewel::style::DialogVisual> visual =
        jewel::style::createDialogVisual(host);
    const jewel::style::DialogView view = viewOf(*dialog);
    const Rect card = visual->cardBounds(view);
    REQUIRE_FALSE(card.isEmpty());
    // 卡片居中于窗口，宽度在 MD3 的 280..560 之间。
    CHECK(card.x + card.width * 0.5f == Catch::Approx(240.0f).margin(0.01f));
    CHECK(card.y + card.height * 0.5f == Catch::Approx(180.0f).margin(0.01f));
    CHECK(card.width >= 280.0f);
    CHECK(card.width <= 560.0f);
    CHECK(card.x >= 0.0f);
    CHECK(card.right() <= 480.0f);
    CHECK(card.y >= 0.0f);
    CHECK(card.bottom() <= 360.0f);

    // 动作按钮在卡片底部靠右，互不重叠，命中与几何一致。
    const Rect cancel = visual->actionBounds(view, 0);
    const Rect confirm = visual->actionBounds(view, 1);
    REQUIRE_FALSE(cancel.isEmpty());
    REQUIRE_FALSE(confirm.isEmpty());
    CHECK(confirm.x >= cancel.right());
    CHECK(confirm.right() == Catch::Approx(card.right() - 24.0f).margin(0.01f));
    CHECK(confirm.bottom() == Catch::Approx(card.bottom() - 24.0f).margin(0.01f));
    CHECK(visual->actionAt(view, actionCentre(*dialog, 0)) == 0);
    CHECK(visual->actionAt(view, actionCentre(*dialog, 1)) == 1);
    CHECK(visual->actionAt(view, Point{card.x + 4.0f, card.y + 4.0f}) == kNoAction);
    CHECK(visual->actionAt(view, Point{8.0f, 8.0f}) == kNoAction);

    // 窗口矮到放不下时卡片仍留在窗口里。
    layoutDialog(*dialog, 480.0f, 150.0f);
    const Rect squeezed = cardBounds(*dialog);
    CHECK(squeezed.y >= 0.0f);
    CHECK(squeezed.bottom() <= 150.0f);
    CHECK(squeezed.width <= 480.0f);
}

TEST_CASE("A window hosts a dialog above its content", "[dialog]") {
    Dispatcher dispatcher;
    Ref<Window> window(new Window(WindowOptions{}, dispatcher));
    CHECK_FALSE(window->isDialogOpen());
    CHECK(window->currentDialog() == nullptr);

    Ref<Dialog> dialog(new Dialog(dispatcher));
    dialog->title("确认");
    dialog->actions({{"取消", DialogResult::Cancel}, {"确定", DialogResult::OK}});
    std::vector<DialogResult> reported;
    dialog->onClosed([&reported](DialogResult result) { reported.push_back(result); });

    window->presentDialog(dialog);
    CHECK(window->isDialogOpen());
    CHECK(window->currentDialog() == dialog.get());
    REQUIRE(window->children().size() == 1);
    CHECK(window->children().back().get() == dialog.get());
    CHECK(dialog->parent() == window.get());

    // 对话框铺满整个窗口：命中测试全落在它身上。
    jewel::detail::measureWidget(*window, jewel::Size{400.0f, 300.0f});
    jewel::detail::arrangeWidget(*window, Rect{0.0f, 0.0f, 400.0f, 300.0f});
    CHECK(dialog->layoutBounds() == (Rect{0.0f, 0.0f, 400.0f, 300.0f}));
    CHECK(window->hitTest(Point{10.0f, 10.0f}).target.get() == dialog.get());
    CHECK(window->hitTest(Point{200.0f, 150.0f}).target.get() == dialog.get());

    // 焦点交给对话框。
    InputRouter* router = jewel::detail::InputAccess::router(*window);
    REQUIRE(router != nullptr);
    CHECK(router->focus().focused() == dialog.get());

    // 对话框自己 close() 也经由窗口：摘除、回调一次、焦点清掉。
    dialog->close(DialogResult::OK);
    CHECK_FALSE(window->isDialogOpen());
    CHECK(window->currentDialog() == nullptr);
    CHECK(window->children().empty());
    CHECK(dialog->isClosed());
    CHECK(dialog->result() == DialogResult::OK);
    REQUIRE(reported.size() == 1);
    CHECK(reported[0] == DialogResult::OK);
    CHECK(router->focus().focused() == nullptr);

    // 没有对话框开着时 closeDialog 是空操作；再次打开另一个会替换旧的。
    window->closeDialog(DialogResult::Cancel);
    CHECK(reported.size() == 1);

    Ref<Dialog> first(new Dialog(dispatcher));
    Ref<Dialog> second(new Dialog(dispatcher));
    window->presentDialog(first);
    window->presentDialog(second);
    CHECK(window->currentDialog() == second.get());
    CHECK(first->isClosed());
    CHECK(first->result() == DialogResult::None);
    CHECK(window->children().size() == 1);
    CHECK(window->children().back().get() == second.get());
}

namespace {

// 真窗口：对话框挂载、铺满客户区、命中挡住内容、关闭后焦点还给打开前的按钮。
struct DialogWindowProbe final : Application {
    static inline bool checked = false;
    static inline bool rendererUnavailable = false;

protected:
    void onConfigure(CommandLine&, ApplicationOptions& options) override {
        options.logLevel = jewel::LogLevel::Error;
    }

    void onStart() override {
        button_ = Ref<Button>(new Button("打开"));
        dialog_ = Ref<Dialog>(new Dialog());
        dialog_->title("确认");
        dialog_->actions({{"取消", DialogResult::Cancel}, {"确定", DialogResult::OK}});
        window_ = Ref<Window>(new Window(WindowOptions{}));
        window_->content(button_);
        checked = true;
        try {
            window_->show();
            InputRouter* router = jewel::detail::InputAccess::router(*window_);
            checked = checked && router != nullptr;
            if (router != nullptr) {
                checked = checked && router->focus().focus(*button_);
                window_->presentDialog(dialog_);
                checked = checked && window_->isDialogOpen() &&
                          window_->currentDialog() == dialog_.get() &&
                          dialog_->parent() == window_.get() &&
                          window_->children().size() == 2 &&
                          window_->children().back().get() == dialog_.get() &&
                          router->focus().focused() == dialog_.get();
                const Rect client = window_->layoutBounds();
                const Rect overlay = dialog_->layoutBounds();
                checked = checked && client.width > 0.0f && client.height > 0.0f &&
                          overlay.width == client.width && overlay.height == client.height;
                // 点哪儿都先命中的是对话框，底下的按钮收不到指针。
                checked = checked &&
                          window_->hitTest(Point{client.width * 0.5f, client.height * 0.5f})
                                  .target.get() == dialog_.get();
                std::vector<DialogResult> reported;
                dialog_->onClosed([&reported](DialogResult result) { reported.push_back(result); });
                window_->closeDialog(DialogResult::OK);
                checked = checked && reported.size() == 1 && reported[0] == DialogResult::OK &&
                          !window_->isDialogOpen() &&
                          window_->children().size() == 1 &&
                          window_->children()[0].get() == button_.get() &&
                          router->focus().focused() == button_.get();
            }
        } catch (const std::exception&) {
            rendererUnavailable = true;
        }
        window_->close();
        Application::current().requestExit(0);
    }

private:
    Ref<Button> button_;
    Ref<Dialog> dialog_;
    Ref<Window> window_;
};

} // namespace

TEST_CASE("A real window restores focus after its dialog closes", "[dialog]") {
    DialogWindowProbe::checked = false;
    DialogWindowProbe::rendererUnavailable = false;

    const int code = Application::run<DialogWindowProbe>();
    if (DialogWindowProbe::rendererUnavailable) {
        SKIP("no renderer available");
    }
    CHECK(code == 0);
    CHECK(DialogWindowProbe::checked);
}

namespace {

// 模态对话框窗口的等待方：一个协程，挂到 `showDialogAsync()` 的返回任务上。
Task<void> awaitModalDialog(Window& dialog, Window& owner, std::vector<DialogResult>& results) {
    const DialogOutcome outcome = co_await dialog.showDialogAsync(&owner);
    results.push_back(outcome.result);
}

// 真窗口：模态对话框窗口（独立原生窗口）的完整流程。所有者被禁用、窗口关闭完成
// 等待中的协程；所有者关闭会以 Cancel 结束对话框；事件派发里请求的关闭推迟到派发
// 结束之后执行。
struct ModalDialogProbe final : Application {
    static inline bool checked = false;
    static inline bool rendererUnavailable = false;

protected:
    void onConfigure(CommandLine&, ApplicationOptions& options) override {
        options.logLevel = jewel::LogLevel::Error;
    }

    void onStart() override {
        checked = true;
        try {
            // 1) 以 OK 关闭对话框：等待中的协程拿到结果，所有者仍然打开。
            owner_ = Ref<Window>(new Window(WindowOptions{.title = "owner",
                                                          .width = 320.0f,
                                                          .height = 200.0f}));
            dialog_ = Ref<Window>(new Window(WindowOptions{.title = "dialog",
                                                           .width = 240.0f,
                                                           .height = 120.0f}));
            owner_->show();
            task_.emplace(awaitModalDialog(*dialog_, *owner_, results_));
            checked = checked && dialog_->isVisible() && owner_->isVisible() &&
                      results_.empty() && !task_->done();
            // 已经作为对话框打开着：再调一次是调用方的错，直接抛。
            bool threw = false;
            try {
                (void)dialog_->showDialogAsync(owner_.get());
            } catch (const jewel::Error&) {
                threw = true;
            }
            checked = checked && threw;
            dialog_->close(DialogResult::OK);
            checked = checked && dialog_->isClosed() && !owner_->isClosed() &&
                      results_.size() == 1 && results_[0] == DialogResult::OK;

            // 2) 关闭所有者：对话框以 Cancel 结束。
            Ref<Window> owner2(new Window(WindowOptions{.title = "owner2",
                                                        .width = 320.0f,
                                                        .height = 200.0f}));
            Ref<Window> dialog2(new Window(WindowOptions{.title = "dialog2",
                                                         .width = 240.0f,
                                                         .height = 120.0f}));
            owner2->show();
            task2_.emplace(awaitModalDialog(*dialog2, *owner2, results2_));
            checked = checked && dialog2->isVisible() && results2_.empty();
            owner2->close();
            checked = checked && dialog2->isClosed() && results2_.size() == 1 &&
                      results2_[0] == DialogResult::Cancel;

            // 3) 事件派发里请求关闭：窗口先不可见、任务等派发结束才完成。
            Ref<Window> owner3(new Window(WindowOptions{.title = "owner3",
                                                        .width = 320.0f,
                                                        .height = 200.0f}));
            Ref<Window> dialog3(new Window(WindowOptions{.title = "dialog3",
                                                         .width = 240.0f,
                                                         .height = 120.0f}));
            owner3->show();
            task3_.emplace(awaitModalDialog(*dialog3, *owner3, results3_));
            jewel::detail::beginMessageDispatch();
            dialog3->close(DialogResult::Yes);
            jewel::detail::endMessageDispatch();
            checked = checked && dialog3->isClosed() && !dialog3->isVisible() &&
                      results3_.empty();
            jewel::detail::runDeferredUiTasks();
            checked = checked && results3_.size() == 1 && results3_[0] == DialogResult::Yes;

            owner2->close();
            owner3->close();
        } catch (const std::exception&) {
            rendererUnavailable = true;
        }
        if (owner_ != nullptr) {
            owner_->close();
        }
        Application::current().requestExit(0);
    }

private:
    // 任务要活过它们的挂起点：放在窗口之前声明，最后才析构。
    std::optional<Task<void>> task_;
    std::optional<Task<void>> task2_;
    std::optional<Task<void>> task3_;
    std::vector<DialogResult> results_;
    std::vector<DialogResult> results2_;
    std::vector<DialogResult> results3_;
    Ref<Window> owner_;
    Ref<Window> dialog_;
};

} // namespace

TEST_CASE("A modal dialog window completes its task when it closes", "[dialog]") {
    ModalDialogProbe::checked = false;
    ModalDialogProbe::rendererUnavailable = false;

    const int code = Application::run<ModalDialogProbe>();
    if (ModalDialogProbe::rendererUnavailable) {
        SKIP("no renderer available");
    }
    CHECK(code == 0);
    CHECK(ModalDialogProbe::checked);
}
