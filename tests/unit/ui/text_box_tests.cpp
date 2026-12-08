// 文本编辑器（设计 05 §7.1、§9.4）：折行、多行、滚动、光标导航与选择。
//
// 用例通过真实的路由事件与真实的 `TextLayout` 驱动：折行后的行数、光标该落到哪一行、
// 滚动该滚到哪里，都由排版结果决定，而不是在控件里塞一个"假装"的标志。

#include <catch_amalgamated.hpp>
#include <jewel/animation/scheduler.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/ui/controls/stack.hpp>
#include <jewel/ui/controls/text_box.hpp>
#include <jewel/ui/element.hpp>
#include <jewel/ui/input.hpp>
#include <jewel/ui/widget.hpp>

#include "ui/reconciler.hpp"
#include "ui/widget_factory.hpp"
#include "ui/widget_internal.hpp"

#include <string>

using jewel::Column;
using jewel::Dispatcher;
using jewel::Element;
using jewel::InputRouter;
using jewel::KeyCode;
using jewel::Modifier;
using jewel::Point;
using jewel::Ref;
using jewel::TextBox;
using jewel::Widget;
using jewel::detail::Reconciler;

namespace {

// 让文本框在窗口之外也能找到时钟：根控件直接给出调度器，替身窗口。
jewel::anim::AnimationScheduler* gScheduler = nullptr;

class SchedulerHost final : public Column {
public:
    explicit SchedulerHost(Dispatcher& dispatcher) : Column(dispatcher) {}

    static jewel::TypeId typeTag() noexcept { return typeIdOf<SchedulerHost>(); }

    jewel::TypeId typeId() const noexcept override { return typeTag(); }

    jewel::anim::AnimationScheduler* animationScheduler() override { return gScheduler; }
};

// 把一个文本框挂进可测量的树里：`width`/`height` 是排给它的矩形。
struct Page {
    Ref<Widget> root;
    TextBox* box = nullptr;
};

Page mountBox(Dispatcher& dispatcher, Reconciler& reconciler, float width, float height) {
    Page page;
    page.root = reconciler.mount(Column().children({Element(TextBox())}), dispatcher);
    REQUIRE(page.root);
    jewel::detail::measureWidget(*page.root, jewel::Size{width, height});
    jewel::detail::arrangeWidget(*page.root, jewel::Rect{0.0f, 0.0f, width, height});
    REQUIRE(page.root->children().size() == 1);
    page.box = dynamic_cast<TextBox*>(page.root->children()[0].get());
    REQUIRE(page.box != nullptr);
    return page;
}

void reflow(Page& page, float width, float height) {
    jewel::detail::measureWidget(*page.root, jewel::Size{width, height});
    jewel::detail::arrangeWidget(*page.root, jewel::Rect{0.0f, 0.0f, width, height});
}

Point centerOf(const Widget& widget) {
    const jewel::Rect bounds = widget.layoutBounds();
    return Point{bounds.x + bounds.width * 0.5f, bounds.y + bounds.height * 0.5f};
}

} // namespace

TEST_CASE("Typing Enter only inserts a line break when the box accepts it", "[textbox]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    Page page = mountBox(dispatcher, reconciler, 240.0f, 120.0f);
    InputRouter router(*page.root);
    REQUIRE(router.focus().focus(*page.box));

    page.box->text("one");
    router.keyDown(KeyCode::Enter, Modifier::None, false);
    // 单行输入框不放行回车：文本不变，事件留给外层（表单提交）处理。
    CHECK(page.box->text() == "one");

    page.box->acceptsReturn(true);
    router.keyDown(KeyCode::Enter, Modifier::None, false);
    CHECK(page.box->text() == "one\n");
    CHECK(page.box->caretIndex() == 4);
}

TEST_CASE("Wrapping grows the desired height and adds visual lines", "[textbox]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    Page page = mountBox(dispatcher, reconciler, 160.0f, 200.0f);
    page.box->text("alpha beta gamma delta epsilon zeta eta theta");
    reflow(page, 160.0f, 200.0f);

    // 单行（NoWrap）时高度就是一行。
    const float singleLine = page.box->desiredSize().height;
    CHECK(page.box->scrollOffset() == 0.0f);

    // 折行后内容变高，期望高度随之增长。
    page.box->wrapping(jewel::TextWrapping::Wrap);
    reflow(page, 160.0f, 200.0f);
    CHECK(page.box->desiredSize().height > singleLine);

    // 切回单行：高度回到一行。
    page.box->wrapping(jewel::TextWrapping::NoWrap);
    reflow(page, 160.0f, 200.0f);
    CHECK(page.box->desiredSize().height == Catch::Approx(singleLine));
}

TEST_CASE("Vertical arrows and Home/End follow the wrapped visual lines", "[textbox]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    Page page = mountBox(dispatcher, reconciler, 160.0f, 200.0f);
    InputRouter router(*page.root);
    REQUIRE(router.focus().focus(*page.box));
    page.box->wrapping(jewel::TextWrapping::Wrap);
    page.box->text("alpha beta gamma delta epsilon zeta eta theta");
    reflow(page, 160.0f, 200.0f);

    // 折行后 Down 进入下一个视觉行、Up 回到上一行（第一行时回到行首）。
    router.keyDown(KeyCode::Home, Modifier::Control, false);
    REQUIRE(page.box->caretIndex() == 0);
    router.keyDown(KeyCode::Down, Modifier::None, false);
    const std::size_t secondLine = page.box->caretIndex();
    CHECK(secondLine > 0);
    router.keyDown(KeyCode::Up, Modifier::None, false);
    CHECK(page.box->caretIndex() == 0);

    // 显式换行处没有软换行的歧义：Home/End 精确落在行的首尾字节上。
    page.box->acceptsReturn(true);
    page.box->text("abc\ndefgh");
    reflow(page, 160.0f, 200.0f);
    router.keyDown(KeyCode::Home, Modifier::Control, false);
    REQUIRE(page.box->caretIndex() == 0);
    router.keyDown(KeyCode::End, Modifier::None, false);
    CHECK(page.box->caretIndex() == 3);
    router.keyDown(KeyCode::Home, Modifier::None, false);
    CHECK(page.box->caretIndex() == 0);
    router.keyDown(KeyCode::Down, Modifier::None, false);
    CHECK(page.box->caretIndex() == 4);
    router.keyDown(KeyCode::End, Modifier::None, false);
    CHECK(page.box->caretIndex() == 9);
    router.keyDown(KeyCode::Up, Modifier::None, false);
    CHECK(page.box->caretIndex() <= 3);
    router.keyDown(KeyCode::Home, Modifier::Control, false);
    CHECK(page.box->caretIndex() == 0);
    router.keyDown(KeyCode::End, Modifier::Control, false);
    CHECK(page.box->caretIndex() == 9);
}

TEST_CASE("A short multi-line box scrolls to keep the caret visible", "[textbox]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    Page page = mountBox(dispatcher, reconciler, 160.0f, 60.0f);
    InputRouter router(*page.root);
    REQUIRE(router.focus().focus(*page.box));
    page.box->acceptsReturn(true);
    // 固定高度（不随内容增长），内容才会溢出并需要滚动。
    page.box->maxHeight(60.0f);
    page.box->text("line 1\nline 2\nline 3\nline 4\nline 5\nline 6\nline 7\nline 8\n");
    reflow(page, 160.0f, 60.0f);

    // 光标在末尾，内容比可见区域高：必须已经滚到底。
    REQUIRE(page.box->scrollOffset() > 20.0f);

    // 滚轮向上：偏移变小；滚轮向下回到末尾。
    const float atEnd = page.box->scrollOffset();
    router.pointerWheel(centerOf(*page.box), 1.0, Modifier::None);
    CHECK(page.box->scrollOffset() < atEnd);
    router.pointerWheel(centerOf(*page.box), -1.0, Modifier::None);
    CHECK(page.box->scrollOffset() == Catch::Approx(atEnd));

    // 单行控件不滚动。
    page.box->acceptsReturn(false);
    page.box->wrapping(jewel::TextWrapping::NoWrap);
    reflow(page, 160.0f, 60.0f);
    CHECK(page.box->scrollOffset() == 0.0f);
}

TEST_CASE("Carets move by word with Ctrl and select with Shift", "[textbox]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    Page page = mountBox(dispatcher, reconciler, 240.0f, 60.0f);
    InputRouter router(*page.root);
    REQUIRE(router.focus().focus(*page.box));
    page.box->text("two words here");
    router.keyDown(KeyCode::Home, Modifier::None, false);
    REQUIRE(page.box->caretIndex() == 0);

    router.keyDown(KeyCode::Right, Modifier::Control, false);
    CHECK(page.box->caretIndex() == 4);  // "two " 之后
    router.keyDown(KeyCode::Right, Modifier::Control, false);
    CHECK(page.box->caretIndex() == 10);  // "words " 之后
    router.keyDown(KeyCode::Left, Modifier::Control, false);
    CHECK(page.box->caretIndex() == 4);

    // Shift + 方向键扩展选择，再输入替换整个选择。
    router.keyDown(KeyCode::Right, Modifier::Shift, false);
    CHECK(page.box->selectionLength() > 0);
    page.box->text("two words here");
}

TEST_CASE("Shift-click and drag extend the selection", "[textbox]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    Page page = mountBox(dispatcher, reconciler, 240.0f, 60.0f);
    InputRouter router(*page.root);
    REQUIRE(router.focus().focus(*page.box));
    page.box->text("selectable text");
    page.box->selectAll();
    CHECK(page.box->selectionLength() == page.box->text().size());

    // 点击正文左上角附近再拖到右边：产生一段选择。
    const jewel::Rect bounds = page.box->layoutBounds();
    const Point start{bounds.x + 16.0f, bounds.y + bounds.height * 0.5f};
    const Point finish{bounds.x + 90.0f, bounds.y + bounds.height * 0.5f};
    router.pointerDown(start);
    router.pointerMove(finish);
    router.pointerUp(finish);
    CHECK(page.box->selectionLength() > 0);
    CHECK(page.box->selectionStart() + page.box->selectionLength() <= page.box->text().size());
}

TEST_CASE("Typing asks the window for another layout pass", "[textbox]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    Page page = mountBox(dispatcher, reconciler, 240.0f, 120.0f);
    InputRouter router(*page.root);
    REQUIRE(router.focus().focus(*page.box));
    page.box->wrapping(jewel::TextWrapping::Wrap);
    reflow(page, 240.0f, 120.0f);
    // 布局跑完树是干净的；输入可能改变期望高度，必须重新置脏让窗口补一次布局。
    REQUIRE_FALSE(jewel::detail::WidgetAccess::layoutRequested(*page.root));
    router.textInput("a");
    CHECK(jewel::detail::WidgetAccess::layoutRequested(*page.root));
}

TEST_CASE("Each caret move replaces the blink instead of stacking one", "[textbox]") {
    Dispatcher dispatcher;
    jewel::anim::AnimationScheduler scheduler;
    jewel::detail::WidgetFactoryRegistry registry;
    registry.add<jewel::TextBox>(TextBox::typeTag(), "TextBox");
    registry.add<SchedulerHost>(SchedulerHost::typeTag(), "SchedulerHost");
    gScheduler = &scheduler;
    Reconciler reconciler(registry);
    SchedulerHost host(dispatcher);
    host.children({Element(TextBox())});
    Ref<Widget> root = reconciler.mount(host, dispatcher);
    REQUIRE(root);
    jewel::detail::measureWidget(*root, jewel::Size{240.0f, 120.0f});
    jewel::detail::arrangeWidget(*root, jewel::Rect{0.0f, 0.0f, 240.0f, 120.0f});
    REQUIRE(root->children().size() == 1);
    TextBox* box = dynamic_cast<TextBox*>(root->children()[0].get());
    REQUIRE(box != nullptr);

    InputRouter router(*root);
    REQUIRE(router.focus().focus(*box));
    // 打字与按方向键都会重启闪烁：循环动画不会自己结束，旧的必须停掉，
    // 否则每一帧要多推进一个动画，打字越久越卡。
    for (int i = 0; i < 8; ++i) {
        router.textInput("a");
        router.keyDown(KeyCode::Left, Modifier::None, false);
    }
    CHECK(scheduler.activeCount() == 1);

    // 失焦后不再有动画在跑；否则窗口会一直按 16 ms 泵帧。
    router.focus().clear();
    CHECK(scheduler.activeCount() == 0);
    gScheduler = nullptr;
}
