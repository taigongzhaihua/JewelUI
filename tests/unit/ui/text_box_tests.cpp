// 文本编辑器（设计 05 §7.1、§9.4）：折行、多行、滚动、光标导航与选择。
//
// 用例通过真实的路由事件与真实的 `TextLayout` 驱动：折行后的行数、光标该落到哪一行、
// 滚动该滚到哪里，都由排版结果决定，而不是在控件里塞一个"假装"的标志。

#include <catch_amalgamated.hpp>
#include <jewel/animation/scheduler.hpp>
#include <jewel/core/binding.hpp>
#include <jewel/core/property.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/graphics/svg_document.hpp>
#include <jewel/ui/controls/stack.hpp>
#include <jewel/ui/controls/text_block.hpp>
#include <jewel/ui/controls/text_box.hpp>
#include <jewel/ui/element.hpp>
#include <jewel/ui/input.hpp>
#include <jewel/ui/widget.hpp>

#include "ui/clipboard.hpp"
#include "ui/reconciler.hpp"
#include "ui/scene_builder.hpp"
#include "ui/widget_factory.hpp"
#include "ui/widget_internal.hpp"

#include <string>
#include <chrono>
#include <vector>
#include "support/design_guard.hpp"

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

// 测试用的假剪贴板：不碰用户真正的剪贴板，也不让用例之间互相影响。
struct ClipboardFake {
    std::string text;
    bool acceptWrites = true;

    explicit ClipboardFake(std::string initial = {}) : text(std::move(initial)) {
        jewel::detail::setClipboardForTesting(
            [this] { return text; },
            [this](std::string_view value) {
                if (!acceptWrites) {
                    return false;
                }
                text = std::string(value);
                return true;
            });
    }

    ClipboardFake(const ClipboardFake&) = delete;
    ClipboardFake& operator=(const ClipboardFake&) = delete;

    ~ClipboardFake() { jewel::detail::setClipboardForTesting({}, {}); }
};

// 记录光标矩形的替身窗口：候选窗锚点沿父链上移到根，这里就是终点。
class ImeHost final : public Column {
public:
    explicit ImeHost(Dispatcher& dispatcher) : Column(dispatcher) {}

    static jewel::TypeId typeTag() noexcept { return typeIdOf<ImeHost>(); }

    jewel::TypeId typeId() const noexcept override { return typeTag(); }

    void reportImeCaret(jewel::Rect rect) override {
        anchored = rect;
        ++reported;
    }

    jewel::Rect anchored{};
    int reported = 0;
};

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

TEST_CASE("A wrapped text box measures height at its max width", "[textbox]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    Ref<Widget> root = reconciler.mount(
        Column().children({Element(TextBox()).withProperty(Widget::MaxWidthProperty, 200.0f)}),
        dispatcher);
    REQUIRE(root);
    REQUIRE(root->children().size() == 1);
    auto* box = dynamic_cast<TextBox*>(root->children()[0].get());
    REQUIRE(box != nullptr);

    box->wrapping(jewel::TextWrapping::Wrap);
    box->text("alpha beta gamma delta epsilon zeta");
    jewel::detail::measureWidget(*root, jewel::Size{600.0f, 400.0f});
    jewel::detail::arrangeWidget(*root, jewel::Rect{0.0f, 0.0f, 600.0f, 400.0f});
    CHECK(box->layoutBounds().width == Catch::Approx(200.0f));
    const float wrappedHeight = box->desiredSize().height;

    box->wrapping(jewel::TextWrapping::NoWrap);
    jewel::detail::measureWidget(*root, jewel::Size{600.0f, 400.0f});
    const float singleLineHeight = box->desiredSize().height;
    // 文本在 600 DIP 内只占一行、在 200 DIP 内必须自动换行；高度必须按最终宽度算。
    CHECK(wrappedHeight > singleLineHeight + 1.0f);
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

TEST_CASE("A long single-line text box scrolls horizontally to keep the caret visible",
          "[textbox]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    Page page = mountBox(dispatcher, reconciler, 160.0f, 60.0f);
    InputRouter router(*page.root);
    REQUIRE(router.focus().focus(*page.box));
    std::string longText;
    for (int index = 0; index < 8; ++index) {
        longText += "0123456789abcdef";
    }
    page.box->text(longText);
    reflow(page, 160.0f, 60.0f);

    // 光标在末尾：单行不折行也必须滚到能看见光标的位置。
    REQUIRE(page.box->wrapping() == jewel::TextWrapping::NoWrap);
    REQUIRE(page.box->horizontalScrollOffset() > 20.0f);
    const float atEnd = page.box->horizontalScrollOffset();

    // 文首时不滚动；文末滚回末尾。
    router.keyDown(KeyCode::Home, Modifier::Control, false);
    REQUIRE(page.box->caretIndex() == 0);
    CHECK(page.box->horizontalScrollOffset() == 0.0f);

    jewel::detail::SceneBuildOptions options;
    options.viewport = {160.0f, 60.0f};
    jewel::detail::SceneComposer composer;
    const jewel::render::SceneSnapshot startScene = composer.build(*page.root, options);
    REQUIRE(startScene.glyphs.size() > 0);
    REQUIRE(startScene.glyphs[0].glyphs.size() > 0);
    const float startGlyphX = startScene.glyphs[0].glyphs[0].transform.dx;

    router.keyDown(KeyCode::End, Modifier::Control, false);
    REQUIRE(page.box->caretIndex() == longText.size());
    CHECK(page.box->horizontalScrollOffset() == Catch::Approx(atEnd));

    // 绘制确实跟着横向偏移走：同一段文本的首个字形整体左移。
    const jewel::render::SceneSnapshot endScene = composer.build(*page.root, options);
    REQUIRE(endScene.glyphs.size() > 0);
    REQUIRE(endScene.glyphs[0].glyphs.size() > 0);
    CHECK(endScene.glyphs[0].glyphs[0].transform.dx < startGlyphX - 20.0f);

    // 滚轮向上朝文首滚，向下回末尾。
    router.pointerWheel(centerOf(*page.box), 1.0, Modifier::None);
    CHECK(page.box->horizontalScrollOffset() < atEnd);
    router.pointerWheel(centerOf(*page.box), -1.0, Modifier::None);
    CHECK(page.box->horizontalScrollOffset() == Catch::Approx(atEnd));

    // 命中测试也使用横向偏移：滚到末尾后点可见区左侧，落到的是正文后段而不是字节 0。
    const jewel::Rect bounds = page.box->layoutBounds();
    const Point click{bounds.x + 16.0f, bounds.y + bounds.height * 0.5f};
    router.pointerMove(click);
    router.pointerDown(click);
    router.pointerUp(click);
    CHECK(page.box->caretIndex() > longText.size() / 2);

    // 文本缩短或切到折行时偏移归零，切回不折行后重新跟住光标。
    page.box->text("short");
    CHECK(page.box->horizontalScrollOffset() == 0.0f);
    page.box->text(longText);
    page.box->wrapping(jewel::TextWrapping::Wrap);
    reflow(page, 160.0f, 60.0f);
    CHECK(page.box->horizontalScrollOffset() == 0.0f);
    page.box->wrapping(jewel::TextWrapping::NoWrap);
    reflow(page, 160.0f, 60.0f);
    CHECK(page.box->horizontalScrollOffset() > 0.0f);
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

TEST_CASE("Backspace removes a whole UTF-8 sequence", "[textbox]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    Page page = mountBox(dispatcher, reconciler, 240.0f, 120.0f);
    InputRouter router(*page.root);
    REQUIRE(router.focus().focus(*page.box));
    page.box->text("汉字a");
    REQUIRE(page.box->caretIndex() == page.box->text().size());

    // 一个汉字是三个字节：退格必须整个删掉，不能只退一个字节留下半个字符。
    router.keyDown(KeyCode::Backspace, Modifier::None, false);
    CHECK(page.box->text() == "汉字");
    router.keyDown(KeyCode::Backspace, Modifier::None, false);
    CHECK(page.box->text() == "汉");
    CHECK(page.box->caretIndex() == page.box->text().size());
}

TEST_CASE("An IME composition shows without entering the text", "[textbox]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    Page page = mountBox(dispatcher, reconciler, 240.0f, 200.0f);
    InputRouter router(*page.root);
    REQUIRE(router.focus().focus(*page.box));
    page.box->wrapping(jewel::TextWrapping::Wrap);
    page.box->text("abc");
    reflow(page, 240.0f, 200.0f);
    const float plainHeight = page.box->desiredSize().height;

    // 组合串只显示不写入：文本不变，排版却把它算进去（折行后盒子变高）。
    router.textComposition("nihao nihao nihao nihao nihao nihao nihao nihao");
    CHECK(page.box->text() == "abc");
    CHECK(page.box->composition() == "nihao nihao nihao nihao nihao nihao nihao nihao");
    reflow(page, 240.0f, 200.0f);
    CHECK(page.box->desiredSize().height > plainHeight);

    // 组合期间的按键属于输入法：退格不能删掉已提交的文本。
    router.keyDown(KeyCode::Backspace, Modifier::None, false);
    CHECK(page.box->text() == "abc");

    // 提交：文本写入、组合串清空。
    router.textInput("你好");
    CHECK(page.box->text() == "abc你好");
    CHECK(page.box->composition().empty());
}

TEST_CASE("Editing text damages the glyph area, not just the caret", "[textbox]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    Page page = mountBox(dispatcher, reconciler, 240.0f, 120.0f);
    InputRouter router(*page.root);
    REQUIRE(router.focus().focus(*page.box));
    page.box->text("hello world");
    reflow(page, 240.0f, 120.0f);

    jewel::detail::SceneBuildOptions options;
    options.viewport = {240.0f, 120.0f};
    options.incrementalDamage = true;
    jewel::detail::SceneComposer composer;
    const jewel::render::SceneSnapshot warm = composer.build(*page.root, options);
    REQUIRE_FALSE(warm.damage.entireTarget);
    const jewel::render::SceneSnapshot idle = composer.build(*page.root, options);
    CHECK(idle.damage.bounds.isEmpty());

    router.textInput("x");
    const jewel::render::SceneSnapshot typed = composer.build(*page.root, options);
    REQUIRE_FALSE(typed.damage.bounds.isEmpty());
    // 字形本身也必须重画：只更新光标矩形会让新字符一直不出现。
    CHECK(typed.damage.bounds.width > 40.0f);
}

TEST_CASE("Control characters from shortcuts never enter the text", "[textbox]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    Page page = mountBox(dispatcher, reconciler, 240.0f, 120.0f);
    InputRouter router(*page.root);
    REQUIRE(router.focus().focus(*page.box));
    page.box->text("abc");

    // Ctrl+A、退格、回车这些按键在 Windows 上也会送一个 WM_CHAR（0x01/0x08/0x0D）。
    // 它们写进文本就会变成看不见的字节：退格像是"删了却看不出删了什么"。
    router.textInput(std::string_view("\x01", 1));
    router.textInput(std::string_view("\x08", 1));
    router.textInput(std::string_view("\r", 1));
    CHECK(page.box->text() == "abc");

    // 换行只在多行时放行。
    page.box->acceptsReturn(true);
    router.textInput(std::string_view("\n", 1));
    CHECK(page.box->text() == "abc\n");

    // 制表符属于焦点导航：焦点已经移走，字符更不能换成空格落进正文。
    router.textInput(std::string_view("\t", 1));
    CHECK(page.box->text() == "abc\n");
}

TEST_CASE("A composition string paints an underline at the caret", "[textbox]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    Page page = mountBox(dispatcher, reconciler, 240.0f, 120.0f);
    InputRouter router(*page.root);
    REQUIRE(router.focus().focus(*page.box));
    page.box->text("abc");
    reflow(page, 240.0f, 120.0f);

    jewel::detail::SceneBuildOptions options;
    options.viewport = {240.0f, 120.0f};
    jewel::detail::SceneComposer composer;
    // 组合串的下划线是一条 1 DIP 高、只有几个字宽的填充。按"细且窄"数，不受光标闪烁相位
    // 影响，也不会把（铺满整个控件的）填充式底部指示条算进来。
    const auto underlines = [](const jewel::render::SceneSnapshot& scene) {
        std::size_t count = 0;
        for (const jewel::render::ShapeItem& item : scene.items) {
            const std::optional<jewel::Rect> bounds = item.shape.bounds();
            if (item.paint == jewel::render::ShapePaint::Fill && bounds.has_value() &&
                bounds->height <= 1.5f && bounds->width > 1.0f && bounds->width < 100.0f) {
                ++count;
            }
        }
        return count;
    };

    const auto plain = composer.build(*page.root, options);
    CHECK(underlines(plain) == 0);

    // 组合串要立刻可见：排版把它算进去，并在光标处画一条下划线。
    const std::uint64_t stampBefore = jewel::detail::WidgetAccess::subtreeStamp(*page.box);
    router.textComposition("ni");
    CHECK(page.box->composition() == "ni");
    CHECK(jewel::detail::WidgetAccess::subtreeStamp(*page.box) != stampBefore);
    const auto composed = composer.build(*page.root, options);
    CHECK(underlines(composed) == 1);
    CHECK(!composed.glyphs.empty());

    // 提交后下划线消失，文本写入正文。
    router.textInput("你");
    CHECK(page.box->text() == "abc你");
    const auto committed = composer.build(*page.root, options);
    CHECK(underlines(committed) == 0);
}

TEST_CASE("A freshly rasterized glyph ships with the frame's atlas page", "[textbox]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    Page page = mountBox(dispatcher, reconciler, 240.0f, 120.0f);
    InputRouter router(*page.root);
    REQUIRE(router.focus().focus(*page.box));
    page.box->text("abc");
    reflow(page, 240.0f, 120.0f);

    jewel::detail::SceneBuildOptions options;
    options.viewport = {240.0f, 120.0f};
    jewel::detail::SceneComposer composer;
    const auto before = composer.build(*page.root, options);
    REQUIRE(before.atlasPages.size() == 1);

    // 冷字形：这一帧既要有新的字形条目，也要带上写进了新像素的图集页。
    router.textInput("漢");
    const auto after = composer.build(*page.root, options);
    REQUIRE(after.atlasPages.size() == 1);
    CHECK(after.atlasPages[0].version != before.atlasPages[0].version);
    REQUIRE(after.atlasPages[0].pixels != nullptr);
    REQUIRE(before.atlasPages[0].pixels != nullptr);
    CHECK(*after.atlasPages[0].pixels != *before.atlasPages[0].pixels);
    CHECK(!after.glyphs.empty());
}

TEST_CASE("Clipboard copy, cut and paste respect the selection", "[textbox]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    Page page = mountBox(dispatcher, reconciler, 320.0f, 160.0f);
    InputRouter router(*page.root);
    REQUIRE(router.focus().focus(*page.box));
    ClipboardFake clipboard;

    page.box->text("hello world");
    // 选中 "world"（从末尾退 5 个字簇），再复制。
    router.keyDown(KeyCode::Home, Modifier::Control, false);
    router.keyDown(KeyCode::Right, Modifier::Control, false);  // 到 "world" 开头
    router.keyDown(KeyCode::End, Modifier::None, false);
    router.keyDown(KeyCode::Right, Modifier::None, false);
    router.keyDown(KeyCode::Left, Modifier::Shift, false);
    router.keyDown(KeyCode::Left, Modifier::Shift, false);
    router.keyDown(KeyCode::Left, Modifier::Shift, false);
    router.keyDown(KeyCode::Left, Modifier::Shift, false);
    router.keyDown(KeyCode::Left, Modifier::Shift, false);
    REQUIRE(page.box->selectionLength() == 5);
    router.keyDown(KeyCode::C, Modifier::Control, false);
    CHECK(clipboard.text == "world");
    // 复制不动文本。
    CHECK(page.box->text() == "hello world");

    // 剪切：内容进剪贴板，正文少掉这一段。
    router.keyDown(KeyCode::X, Modifier::Control, false);
    CHECK(clipboard.text == "world");
    CHECK(page.box->text() == "hello ");
    CHECK(page.box->caretIndex() == 6);

    // 粘贴回到光标处。
    router.keyDown(KeyCode::V, Modifier::Control, false);
    CHECK(page.box->text() == "hello world");
    CHECK(page.box->caretIndex() == 11);
}

TEST_CASE("Paste replaces the selection and sanitizes line breaks", "[textbox]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    Page page = mountBox(dispatcher, reconciler, 320.0f, 160.0f);
    InputRouter router(*page.root);
    REQUIRE(router.focus().focus(*page.box));
    ClipboardFake clipboard("one\r\ntwo\tthree");

    // 单行：CR/LF 丢掉、制表符按一个空格，粘贴到光标处替换选择。
    page.box->text("abc");
    router.keyDown(KeyCode::Home, Modifier::None, false);
    router.keyDown(KeyCode::Right, Modifier::None, false);
    router.keyDown(KeyCode::Right, Modifier::Shift, false);
    REQUIRE(page.box->selectionLength() == 1);
    router.keyDown(KeyCode::V, Modifier::Control, false);
    CHECK(page.box->text() == "aonetwo threec");

    // 多行：换行保留，粘贴因此能一次带进多行文本。
    page.box->acceptsReturn(true);
    page.box->text("");
    router.keyDown(KeyCode::V, Modifier::Control, false);
    CHECK(page.box->text() == "one\ntwo three");
}

TEST_CASE("Cutting keeps the text when the clipboard refuses it", "[textbox]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    Page page = mountBox(dispatcher, reconciler, 320.0f, 160.0f);
    InputRouter router(*page.root);
    REQUIRE(router.focus().focus(*page.box));
    ClipboardFake clipboard("previous");
    clipboard.acceptWrites = false;

    page.box->text("keep me");
    page.box->selectAll();
    router.keyDown(KeyCode::X, Modifier::Control, false);
    // 剪贴板写不进去就等于没剪：正文必须原样留着。
    CHECK(page.box->text() == "keep me");
    CHECK(clipboard.text == "previous");
}

TEST_CASE("The design package supplies the standard icons", "[textbox]") {
    // 默认右键菜单的行首图标：每枚都是 24×24、2 DIP 圆头描边、`currentColor` 的矢量路径。
    using jewel::style::StandardIcon;
    using jewel::style::standardIcon;
    const jewel::SvgPalette palette{.currentColor = jewel::Color::fromArgb(0xFF6750A4)};
    const auto check = [&palette](const jewel::SvgDocument& icon) {
        REQUIRE_FALSE(icon.isEmpty());
        const std::vector<jewel::SvgShape> shapes = icon.toShapes(palette);
        REQUIRE_FALSE(shapes.empty());
        for (const jewel::SvgShape& shape : shapes) {
            CHECK(shape.fill.isNone());
            CHECK_FALSE(shape.stroke.isEmpty());
            CHECK(shape.stroke.width == Catch::Approx(2.0f));
            const jewel::Rect bounds = shape.shape.bounds();
            CHECK(bounds.x >= 0.0f);
            CHECK(bounds.y >= 0.0f);
            CHECK(bounds.right() <= 24.0f);
            CHECK(bounds.bottom() <= 24.0f);
        }
    };
    check(standardIcon<StandardIcon::Undo>());
    check(standardIcon<StandardIcon::Redo>());
    check(standardIcon<StandardIcon::Cut>());
    check(standardIcon<StandardIcon::Copy>());
    check(standardIcon<StandardIcon::Paste>());
    check(standardIcon<StandardIcon::SelectAll>());
}

TEST_CASE("A text box brings a default context menu that follows its state", "[textbox]") {
    // 输入框自带一份文字处理菜单：每项是否可点取决于此刻的选区、剪贴板与撤销栈，动作走的是
    // 与快捷键完全相同的那几条编辑操作。窗口右键时问的就是 `contextMenuForOpening()`。
    ClipboardFake clipboard("外来的文字");
    Dispatcher dispatcher;
    Reconciler reconciler;
    Page page = mountBox(dispatcher, reconciler, 320.0f, 160.0f);
    InputRouter router(*page.root);
    REQUIRE(router.focus().focus(*page.box));

    // 窗口在右键/菜单键那一刻做的事：问这个控件此刻要开什么菜单（菜单按当下状态现建）。
    const auto openMenu = [&page]() -> jewel::Menu* {
        const Ref<jewel::Widget> menu =
            jewel::detail::WidgetAccess::contextMenuForOpening(*page.box);
        return dynamic_cast<jewel::Menu*>(menu.get());
    };
    const auto enabled = [](jewel::Menu* candidate, std::string_view label) {
        for (const Ref<jewel::MenuItem>& item : candidate->items()) {
            if (item != nullptr && item->label() == label) {
                return item->isEnabled();
            }
        }
        return false;
    };
    const auto pick = [](jewel::Menu* candidate, std::string_view label) {
        for (const Ref<jewel::MenuItem>& item : candidate->items()) {
            if (item != nullptr && item->label() == label) {
                item->performClick();
                return true;
            }
        }
        return false;
    };

    jewel::Menu* menu = openMenu();
    REQUIRE(menu != nullptr);
    // 行的顺序：撤销/重做 · 剪切/复制/粘贴 · 全选，中间两道 Gap 把菜单分成三张卡片。
    REQUIRE(menu->items().size() == 8);
    REQUIRE(menu->items()[0] != nullptr);
    REQUIRE(menu->items()[2] != nullptr);
    REQUIRE(menu->items()[3] != nullptr);
    REQUIRE(menu->items()[5] != nullptr);
    REQUIRE(menu->items()[6] != nullptr);
    REQUIRE(menu->items()[7] != nullptr);
    CHECK(menu->items()[0]->label() == "撤销");
    CHECK(menu->items()[2]->kind() == jewel::MenuItemKind::Gap);
    CHECK(menu->items()[3]->label() == "剪切");
    CHECK(menu->items()[5]->label() == "粘贴");
    CHECK(menu->items()[6]->kind() == jewel::MenuItemKind::Gap);
    CHECK(menu->items()[7]->label() == "全选");

    // 每一行文字处理命令都带行首图标（Gap 没有）：图标向设计包要，具体形状归包。
    for (const Ref<jewel::MenuItem>& item : menu->items()) {
        REQUIRE(item != nullptr);
        CHECK(item->icon().isEmpty() == (item->kind() == jewel::MenuItemKind::Gap));
    }

    // 空文本框、没有选区、撤销栈为空：除了粘贴（剪贴板里有外来文字）都不可点。
    CHECK_FALSE(enabled(menu, "撤销"));
    CHECK_FALSE(enabled(menu, "重做"));
    CHECK_FALSE(enabled(menu, "剪切"));
    CHECK_FALSE(enabled(menu, "复制"));
    CHECK(enabled(menu, "粘贴"));
    CHECK_FALSE(enabled(menu, "全选"));

    // 有文字、没有选区：粘贴与全选可点。
    page.box->text("hello world");
    menu = openMenu();
    REQUIRE(menu != nullptr);
    CHECK_FALSE(enabled(menu, "撤销"));
    CHECK_FALSE(enabled(menu, "剪切"));
    CHECK_FALSE(enabled(menu, "复制"));
    CHECK(enabled(menu, "粘贴"));
    CHECK(enabled(menu, "全选"));

    // 全选之后：剪切/复制可点，全选自己不再可点（已经全选了）。
    page.box->selectAll();
    menu = openMenu();
    REQUIRE(menu != nullptr);
    CHECK(enabled(menu, "剪切"));
    CHECK(enabled(menu, "复制"));
    CHECK_FALSE(enabled(menu, "全选"));

    // 走菜单复制、剪切、粘贴、撤销、重做：每一步之后菜单的可用项也跟着变。
    REQUIRE(pick(menu, "复制"));
    CHECK(clipboard.text == "hello world");
    REQUIRE(pick(openMenu(), "剪切"));
    CHECK(clipboard.text == "hello world");
    CHECK(page.box->text().empty());
    menu = openMenu();
    REQUIRE(menu != nullptr);
    CHECK(enabled(menu, "撤销"));
    CHECK_FALSE(enabled(menu, "剪切"));
    CHECK_FALSE(enabled(menu, "全选"));
    CHECK(enabled(menu, "粘贴"));
    REQUIRE(pick(menu, "粘贴"));
    CHECK(page.box->text() == "hello world");
    // 新的编辑清掉重做栈：这一步之后只有撤销可点。
    menu = openMenu();
    REQUIRE(menu != nullptr);
    CHECK(enabled(menu, "撤销"));
    CHECK_FALSE(enabled(menu, "重做"));
    REQUIRE(pick(menu, "撤销"));
    CHECK(page.box->text().empty());
    menu = openMenu();
    REQUIRE(menu != nullptr);
    CHECK(enabled(menu, "重做"));
    REQUIRE(pick(menu, "重做"));
    CHECK(page.box->text() == "hello world");

    // 剪贴板空了：粘贴不可点。
    clipboard.text.clear();
    menu = openMenu();
    REQUIRE(menu != nullptr);
    CHECK_FALSE(enabled(menu, "粘贴"));

    // 禁用的输入框不提供菜单：问它要菜单得到空，窗口于是继续问父控件。
    page.box->enabled(false);
    CHECK(openMenu() == nullptr);
    page.box->enabled(true);

    // 用户用 `contextMenu(...)` 声明了自己的菜单：窗口给的就是那一份，默认菜单不插手；
    // 摘掉它（`contextMenu(nullptr)`）之后又回到默认菜单。
    Ref<jewel::Menu> custom(new jewel::Menu(dispatcher));
    Ref<jewel::MenuItem> customItem(new jewel::MenuItem(dispatcher));
    customItem->label("自定义");
    custom->items({customItem});
    page.box->contextMenu(custom);
    CHECK(openMenu() == custom.get());
    CHECK(custom->items().size() == 1);
    CHECK(menu->items().size() == 8);
    page.box->contextMenu(nullptr);
    jewel::Menu* fallback = openMenu();
    REQUIRE(fallback != nullptr);
    CHECK(fallback == menu);
    CHECK(fallback->items().size() == 8);

    // 输入框销毁之后，留在菜单里的命令什么都不做（浮层可能还拿着那份菜单）。
    jewel::Command orphan;
    {
        Ref<TextBox> temp(new TextBox(dispatcher));
        temp->text("abc");
        temp->selectAll();
        const Ref<jewel::Widget> tempMenuWidget =
            jewel::detail::WidgetAccess::contextMenuForOpening(*temp);
        auto* tempMenu = dynamic_cast<jewel::Menu*>(tempMenuWidget.get());
        REQUIRE(tempMenu != nullptr);
        for (const Ref<jewel::MenuItem>& item : tempMenu->items()) {
            if (item != nullptr && item->label() == "复制") {
                orphan = item->command();
            }
        }
    }
    REQUIRE(orphan);
    orphan();
}

TEST_CASE("The caret rect follows the caret and clears on blur", "[textbox]") {
    Dispatcher dispatcher;
    jewel::detail::WidgetFactoryRegistry registry;
    registry.add<jewel::TextBox>(TextBox::typeTag(), "TextBox");
    registry.add<ImeHost>(ImeHost::typeTag(), "ImeHost");
    Reconciler reconciler(registry);
    Ref<Widget> root =
        reconciler.mount(Element(ImeHost(dispatcher).padding(jewel::Thickness::all(20.0f))
                                     .children({Element(TextBox())})),
                         dispatcher);
    REQUIRE(root);
    jewel::detail::measureWidget(*root, jewel::Size{320.0f, 160.0f});
    jewel::detail::arrangeWidget(*root, jewel::Rect{0.0f, 0.0f, 320.0f, 160.0f});
    auto* host = dynamic_cast<ImeHost*>(root.get());
    REQUIRE(host != nullptr);
    REQUIRE(root->children().size() == 1);
    auto* box = dynamic_cast<TextBox*>(root->children()[0].get());
    REQUIRE(box != nullptr);
    InputRouter router(*root);

    REQUIRE(router.focus().focus(*box));
    box->text("abc");
    jewel::detail::measureWidget(*root, jewel::Size{320.0f, 160.0f});
    jewel::detail::arrangeWidget(*root, jewel::Rect{0.0f, 0.0f, 320.0f, 160.0f});
    const jewel::Rect bounds = box->layoutBounds();
    REQUIRE(host->reported > 0);
    // 锚点在窗口坐标里：内边距已经把盒子推到 20 DIP，光标必须落在盒子内部。
    CHECK(host->anchored.x >= bounds.x);
    CHECK(host->anchored.x <= bounds.x + bounds.width);
    CHECK(host->anchored.y >= bounds.y);
    CHECK(host->anchored.y <= bounds.y + bounds.height);
    CHECK(host->anchored.height > 0.0f);

    // 光标移动：锚点跟着走。文本写入后光标在末尾，按 Home 回到行首。
    const float atEnd = host->anchored.x;
    router.keyDown(KeyCode::Home, Modifier::None, false);
    CHECK(host->anchored.x < atEnd);

    // 失焦：没有光标，锚点清空。
    router.focus().clear();
    CHECK(host->anchored.isEmpty());
}

TEST_CASE("Another box re-arranging does not clear the focused box's anchor", "[textbox]") {
    // 多框布局里重排会走到每个框的 `arrange()`：没焦点的框不能顺手把锚点抹掉，
    // 否则正在输入的那个框刚要弹候选窗，位置就被邻居清空了。
    Dispatcher dispatcher;
    jewel::detail::WidgetFactoryRegistry registry;
    registry.add<jewel::TextBox>(TextBox::typeTag(), "TextBox");
    registry.add<ImeHost>(ImeHost::typeTag(), "ImeHost");
    Reconciler reconciler(registry);
    Ref<Widget> root = reconciler.mount(
        Element(ImeHost(dispatcher).children({Element(TextBox()), Element(TextBox())})),
        dispatcher);
    REQUIRE(root);
    jewel::detail::measureWidget(*root, jewel::Size{320.0f, 200.0f});
    jewel::detail::arrangeWidget(*root, jewel::Rect{0.0f, 0.0f, 320.0f, 200.0f});
    auto* host = dynamic_cast<ImeHost*>(root.get());
    REQUIRE(host != nullptr);
    REQUIRE(root->children().size() == 2);
    auto* first = dynamic_cast<TextBox*>(root->children()[0].get());
    REQUIRE(first != nullptr);
    InputRouter router(*root);

    REQUIRE(router.focus().focus(*first));
    first->text("abc");
    REQUIRE(!host->anchored.isEmpty());

    jewel::detail::measureWidget(*root, jewel::Size{320.0f, 200.0f});
    jewel::detail::arrangeWidget(*root, jewel::Rect{0.0f, 0.0f, 320.0f, 200.0f});
    CHECK(!host->anchored.isEmpty());
}

TEST_CASE("Double-click selects a word and triple-click selects the paragraph", "[textbox]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    Page page = mountBox(dispatcher, reconciler, 320.0f, 160.0f);
    InputRouter router(*page.root);
    REQUIRE(router.focus().focus(*page.box));
    page.box->acceptsReturn(true);
    page.box->text("hello world\nsecond line");
    reflow(page, 320.0f, 160.0f);

    // 选择入口本身：双击/三击只是"用点击位置调用它"，落点解析已由拖拽用例覆盖。
    page.box->selectWordAt(page.box->text().find("world"));
    CHECK(page.box->selectionStart() == 6);
    CHECK(page.box->selectionLength() == 5);

    // 三击选中整段（到换行为止）。
    page.box->selectParagraphAt(page.box->text().find("world"));
    CHECK(page.box->selectionStart() == 0);
    CHECK(page.box->selectionLength() == 11);

    // 第二段的任意位置三击只选中第二段。
    page.box->selectParagraphAt(page.box->text().find("line"));
    CHECK(page.box->selectionStart() == 12);
    CHECK(page.box->selectionLength() == 11);

    // CJK 连续字节算一个词。
    page.box->text("中文测试 abc");
    page.box->selectWordAt(3);
    CHECK(page.box->selectionStart() == 0);
    CHECK(page.box->selectionLength() == 12);

    // 点在空白上：至少选中那一簇，不会得到空选择。
    page.box->text("a b");
    page.box->selectWordAt(1);
    CHECK(page.box->selectionLength() >= 1);
}

TEST_CASE("The outlined variant paints an outline instead of the active indicator", "[textbox]") {
    JEWEL_SKIP_UNLESS_MD3();
    Dispatcher dispatcher;
    Reconciler reconciler;
    Page page = mountBox(dispatcher, reconciler, 240.0f, 120.0f);
    page.box->text("abc");
    reflow(page, 240.0f, 120.0f);

    jewel::detail::SceneBuildOptions options;
    options.viewport = {240.0f, 120.0f};
    jewel::detail::SceneComposer composer;
    // 1 DIP 高、铺满宽度的填充就是填充式的底部激活指示条；描边式不该有这条。
    const auto bottomRule = [](const jewel::render::SceneSnapshot& scene) {
        std::size_t count = 0;
        for (const jewel::render::ShapeItem& item : scene.items) {
            const std::optional<jewel::Rect> bounds = item.shape.bounds();
            if (item.paint == jewel::render::ShapePaint::Fill && bounds.has_value() &&
                bounds->height <= 1.5f && bounds->width > 100.0f) {
                ++count;
            }
        }
        return count;
    };
    const auto borders = [](const jewel::render::SceneSnapshot& scene) {
        std::size_t count = 0;
        for (const jewel::render::ShapeItem& item : scene.items) {
            // `drawBorder` 走 `Border`（四边独立宽度），不是 `Stroke`。
            if (item.paint == jewel::render::ShapePaint::Border ||
                item.paint == jewel::render::ShapePaint::Stroke) {
                ++count;
            }
        }
        return count;
    };

    const auto filled = composer.build(*page.root, options);
    CHECK(bottomRule(filled) == 1);
    CHECK(borders(filled) == 0);

    // 描边式：没有底部指示条，改画四周轮廓。
    page.box->variant("outlined");
    const auto outlined = composer.build(*page.root, options);
    CHECK(bottomRule(outlined) == 0);
    CHECK(borders(outlined) > 0);
}

TEST_CASE("Hovering and focusing move the text box's state groups", "[textbox]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    Page page = mountBox(dispatcher, reconciler, 240.0f, 120.0f);
    InputRouter router(*page.root);
    REQUIRE(page.box->commonState() == jewel::TextBox::CommonState::Normal);
    REQUIRE(page.box->focusState() == jewel::TextBox::FocusState::Unfocused);

    // 悬停是主状态组，焦点是另一组：两者可以同时成立。
    router.pointerMove(jewel::Point{30.0f, 20.0f});
    CHECK(page.box->commonState() == jewel::TextBox::CommonState::PointerOver);
    REQUIRE(router.focus().focus(*page.box));
    CHECK(page.box->focusState() == jewel::TextBox::FocusState::Focused);
    CHECK(page.box->commonState() == jewel::TextBox::CommonState::PointerOver);

    router.pointerLeave();
    CHECK(page.box->commonState() == jewel::TextBox::CommonState::Normal);
    CHECK(page.box->focusState() == jewel::TextBox::FocusState::Focused);

    router.focus().clear();
    CHECK(page.box->focusState() == jewel::TextBox::FocusState::Unfocused);
}

TEST_CASE("A disabled text box draws no cursor and takes no input", "[textbox]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    Page page = mountBox(dispatcher, reconciler, 240.0f, 120.0f);
    InputRouter router(*page.root);
    REQUIRE(router.focus().focus(*page.box));

    jewel::detail::SceneBuildOptions options;
    options.viewport = {240.0f, 120.0f};
    jewel::detail::SceneComposer composer;
    // 光标是 2 DIP 宽、比行高更高的细条。
    const auto carets = [](const jewel::render::SceneSnapshot& scene) {
        std::size_t count = 0;
        for (const jewel::render::ShapeItem& item : scene.items) {
            const std::optional<jewel::Rect> bounds = item.shape.bounds();
            if (item.paint == jewel::render::ShapePaint::Fill && bounds.has_value() &&
                bounds->width <= 2.5f && bounds->height > 5.0f) {
                ++count;
            }
        }
        return count;
    };

    page.box->text("abc");
    reflow(page, 240.0f, 120.0f);
    page.box->enabled(false);
    const auto disabled = composer.build(*page.root, options);
    CHECK(carets(disabled) == 0);
    // 禁用态不接受输入。
    router.textInput("x");
    CHECK(page.box->text() == "abc");
}

TEST_CASE("Typing is one undo step until the caret moves", "[textbox]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    Page page = mountBox(dispatcher, reconciler, 320.0f, 160.0f);
    InputRouter router(*page.root);
    REQUIRE(router.focus().focus(*page.box));

    // 连续键入合并成一步：撤销一次删掉这一整段。
    router.textInput("a");
    router.textInput("b");
    router.textInput("c");
    REQUIRE(page.box->text() == "abc");
    router.keyDown(KeyCode::Z, Modifier::Control, false);
    CHECK(page.box->text().empty());
    CHECK(page.box->caretIndex() == 0);

    // 再撤销没有更多历史，文本保持原样。
    router.keyDown(KeyCode::Z, Modifier::Control, false);
    CHECK(page.box->text().empty());

    // 重做把整段还回来，光标回到编辑后的位置。
    router.keyDown(KeyCode::Y, Modifier::Control, false);
    CHECK(page.box->text() == "abc");
    CHECK(page.box->caretIndex() == 3);

    // 光标移动打断合并：此后键入另起一步。
    router.keyDown(KeyCode::Home, Modifier::None, false);
    router.textInput("x");
    REQUIRE(page.box->text() == "xabc");
    router.keyDown(KeyCode::Z, Modifier::Control, false);
    CHECK(page.box->text() == "abc");
    router.keyDown(KeyCode::Z, Modifier::Control, false);
    CHECK(page.box->text().empty());
}

TEST_CASE("Delete, cut and paste are separate undo steps", "[textbox]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    Page page = mountBox(dispatcher, reconciler, 320.0f, 160.0f);
    InputRouter router(*page.root);
    REQUIRE(router.focus().focus(*page.box));
    ClipboardFake clipboard("XY");

    page.box->text("abc");
    router.keyDown(KeyCode::Backspace, Modifier::None, false);
    REQUIRE(page.box->text() == "ab");
    router.keyDown(KeyCode::Z, Modifier::Control, false);
    CHECK(page.box->text() == "abc");
    CHECK(page.box->caretIndex() == 3);

    // 剪切：撤销把被剪掉的那一段放回去，剪贴板内容不受撤销影响。
    page.box->selectAll();
    router.keyDown(KeyCode::X, Modifier::Control, false);
    REQUIRE(page.box->text().empty());
    CHECK(clipboard.text == "abc");
    router.keyDown(KeyCode::Z, Modifier::Control, false);
    CHECK(page.box->text() == "abc");
    CHECK(clipboard.text == "abc");

    // 粘贴一次占一步：撤销只拿掉粘贴进来的内容。剪切已经把剪贴板换成 "abc"，
    // 这里重新放回要粘贴的内容。
    clipboard.text = "XY";
    page.box->selectAll();
    router.keyDown(KeyCode::V, Modifier::Control, false);
    REQUIRE(page.box->text() == "XY");
    router.keyDown(KeyCode::Z, Modifier::Control, false);
    CHECK(page.box->text() == "abc");

    // 撤销后再做新的编辑，重做历史就没了。
    router.keyDown(KeyCode::Y, Modifier::Control, false);
    REQUIRE(page.box->text() == "XY");
    router.keyDown(KeyCode::Z, Modifier::Control, false);
    router.textInput("q");
    CHECK(page.box->text() == "q");
    router.keyDown(KeyCode::Y, Modifier::Control, false);
    CHECK(page.box->text() == "q");
}

TEST_CASE("Setting the text programmatically starts a fresh history", "[textbox]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    Page page = mountBox(dispatcher, reconciler, 320.0f, 160.0f);
    InputRouter router(*page.root);
    REQUIRE(router.focus().focus(*page.box));

    router.textInput("typed");
    REQUIRE(page.box->text() == "typed");
    // 程序化换内容等于打开新文档：不该还能撤销回上一份内容。
    page.box->text("loaded");
    router.keyDown(KeyCode::Z, Modifier::Control, false);
    CHECK(page.box->text() == "loaded");
}

TEST_CASE("Undo writes the restored text back through a two-way binding", "[textbox]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    jewel::Property<std::string> shared{std::string("abc")};
    auto build = [&shared] {
        return Element(Column().children(
            {Element(TextBox()).withBinding(TextBox::TextProperty, jewel::bindTwoWay(shared))}));
    };
    Ref<Widget> root = reconciler.mount(build(), dispatcher);
    REQUIRE(root);
    jewel::detail::measureWidget(*root, jewel::Size{320.0f, 120.0f});
    jewel::detail::arrangeWidget(*root, jewel::Rect{0.0f, 0.0f, 320.0f, 120.0f});
    REQUIRE(root->children().size() == 1);
    auto* box = dynamic_cast<TextBox*>(root->children()[0].get());
    REQUIRE(box != nullptr);
    InputRouter router(*root);
    REQUIRE(router.focus().focus(*box));

    router.textInput("d");
    REQUIRE(shared.get() == "abcd");
    router.keyDown(KeyCode::Z, Modifier::Control, false);
    CHECK(box->text() == "abc");
    // 绑定源必须跟着回退，否则界面显示旧值、状态却还是新的。
    CHECK(shared.get() == "abc");
    // 绑定把值写回控件时不能把历史清掉：重做仍然能拿回刚才那次键入。
    router.keyDown(KeyCode::Y, Modifier::Control, false);
    CHECK(box->text() == "abcd");
    CHECK(shared.get() == "abcd");
}

TEST_CASE("Rebuilding the tree keeps what the user typed", "[textbox]") {
    // 点按钮 = 宿主 setState → 重新 build 出同一棵树再协调。控件没被重建，用户输入
    // 就该留在控件里；声明里没写 Text 的盒子更不该被写成空串。反过来，声明本身变了
    // 的文案（计数器标签）必须照旧推下去，否则重建就什么也刷新不了。
    Dispatcher dispatcher;
    Reconciler reconciler;
    jewel::Property<std::string> shared{std::string("初始")};
    int clicks = 0;
    auto build = [&shared, &clicks] {
        return Element(Column().spacing(8.0f).children({
            Element(TextBox()).withBinding(TextBox::TextProperty, jewel::bindTwoWay(shared)),
            Element(TextBox()).withProperty(TextBox::AcceptsReturnProperty, true),
            jewel::Element(jewel::TextBlock("已点击 " + std::to_string(clicks) + " 次")),
        }));
    };

    Ref<Widget> root = reconciler.mount(build(), dispatcher);
    REQUIRE(root);
    jewel::detail::measureWidget(*root, jewel::Size{240.0f, 160.0f});
    jewel::detail::arrangeWidget(*root, jewel::Rect{0.0f, 0.0f, 240.0f, 160.0f});
    REQUIRE(root->children().size() == 3);
    auto* bound = dynamic_cast<TextBox*>(root->children()[0].get());
    auto* plain = dynamic_cast<TextBox*>(root->children()[1].get());
    auto* label = dynamic_cast<jewel::TextBlock*>(root->children()[2].get());
    REQUIRE(bound != nullptr);
    REQUIRE(plain != nullptr);
    REQUIRE(label != nullptr);
    InputRouter router(*root);

    REQUIRE(router.focus().focus(*bound));
    router.textInput("abc");
    REQUIRE(shared.get() == "初始abc");
    REQUIRE(router.focus().focus(*plain));
    router.textInput("xyz");
    REQUIRE(plain->text() == "xyz");

    ++clicks;
    reconciler.reconcile(build(), *root);

    CHECK(bound->text() == "初始abc");
    CHECK(plain->text() == "xyz");
    CHECK(label->text() == "已点击 1 次");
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
    // 走到所有过渡结束：悬停/焦点的状态过渡是有限动画，播完就被摘掉，剩下的只该是
    // 那一个永不结束的光标闪烁。
    scheduler.advance(std::chrono::seconds(5));
    CHECK(scheduler.activeCount() == 1);

    // 失焦后不再有动画在跑；否则窗口会一直按 16 ms 泵帧。
    router.focus().clear();
    scheduler.advance(std::chrono::seconds(5));
    CHECK(scheduler.activeCount() == 0);
    gScheduler = nullptr;
}
