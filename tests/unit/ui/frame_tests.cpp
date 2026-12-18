// 导航容器 Frame（设计 05 §7.4.1）：页面导航、历史栈、事件取消与页面保活。

#include <catch_amalgamated.hpp>
#include <jewel/ui/controls/button.hpp>
#include <jewel/ui/controls/frame.hpp>
#include <jewel/ui/controls/navigation_view.hpp>
#include <jewel/ui/controls/page.hpp>
#include <jewel/ui/controls/text_box.hpp>
#include <jewel/ui/element.hpp>
#include <jewel/ui/input.hpp>
#include <jewel/ui/widget.hpp>

#include <string>
#include <utility>
#include <vector>

#include "ui/reconciler.hpp"
#include "ui/widget_internal.hpp"

using jewel::Button;
using jewel::Dispatcher;
using jewel::Element;
using jewel::Frame;
using jewel::InputRouter;
using jewel::KeyCode;
using jewel::Modifier;
using jewel::NavigationDirection;
using jewel::NavigationEventArgs;
using jewel::Page;
using jewel::Rect;
using jewel::Ref;
using jewel::TextBox;
using jewel::Widget;
using jewel::detail::Reconciler;

namespace {

constexpr float kWidth = 300.0f;
constexpr float kHeight = 200.0f;

Element makePage(const char* title, const char* body) {
    Page prototype;
    prototype.title(title);
    prototype.children({Element(Button(body))});
    return Element(prototype);
}

void reflow(Widget& root) {
    jewel::detail::measureWidget(root, jewel::Size{kWidth, kHeight});
    jewel::detail::arrangeWidget(root, Rect{0.0f, 0.0f, kWidth, kHeight});
}

bool effectivelyVisible(const Widget& widget) {
    for (const Widget* node = &widget; node != nullptr; node = node->parent()) {
        if (!node->isVisible()) {
            return false;
        }
    }
    return true;
}

void collectPages(Widget& root, std::vector<Page*>& pages) {
    if (auto* page = dynamic_cast<Page*>(&root); page != nullptr) {
        pages.push_back(page);
    }
    for (const Ref<Widget>& child : root.children()) {
        collectPages(*child, pages);
    }
}

Page* visiblePage(Frame& frame) {
    std::vector<Page*> pages;
    collectPages(frame, pages);
    for (Page* page : pages) {
        if (effectivelyVisible(*page)) {
            return page;
        }
    }
    return nullptr;
}

TextBox* visibleTextBox(Frame& frame) {
    std::vector<Page*> pages;
    collectPages(frame, pages);
    for (Page* page : pages) {
        if (!effectivelyVisible(*page)) {
            continue;
        }
        for (const Ref<Widget>& child : page->children()) {
            if (auto* box = dynamic_cast<TextBox*>(child.get()); box != nullptr) {
                return box;
            }
        }
    }
    return nullptr;
}

} // namespace

TEST_CASE("NavigationView hosts an existing frame and keeps derived pages alive", "[frame][navigationview]") {
    class EditorPage final : public Page {
    public:
        EditorPage(Dispatcher& dispatcher, std::string name) : Page(dispatcher) {
            title(std::move(name));
            content(Element(TextBox()));
        }
        int revision = 0;
    };

    Dispatcher dispatcher;
    Reconciler reconciler;
    Ref<Frame> frame(new Frame(dispatcher));
    Ref<Widget> root = reconciler.mount(jewel::NavigationView().content(frame), dispatcher);
    auto* nav = dynamic_cast<jewel::NavigationView*>(root.get());
    REQUIRE(nav);
    REQUIRE(nav->contentView().get() == frame.get());
    REQUIRE(frame->parent());
    REQUIRE(frame->navigateTo<EditorPage>("draft"));
    reflow(*root);
    auto* editor = dynamic_cast<EditorPage*>(frame->currentPageView());
    REQUIRE(editor);
    CHECK(editor->frame() == frame.get());
    CHECK(editor->title() == "draft");
    REQUIRE(visibleTextBox(*frame));
    editor->revision = 3;
    REQUIRE(frame->navigateTo(makePage("other", "next")));
    CHECK(frame->currentPageView() != editor);
    REQUIRE(frame->goBack());
    REQUIRE(frame->currentPageView() == editor);
    CHECK(editor->revision == 3);
    REQUIRE(frame->goForward());
    CHECK(frame->currentPageView()->title() == "other");
    nav->content(Element(Button("replace")));
    CHECK_FALSE(nav->contentView());
    CHECK_FALSE(frame->parent());
}

TEST_CASE("A frame keeps back and forward stacks", "[frame]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    Ref<Widget> root = reconciler.mount(Element(Frame()), dispatcher);
    REQUIRE(root);
    auto* frame = dynamic_cast<Frame*>(root.get());
    REQUIRE(frame != nullptr);
    reflow(*root);

    CHECK_FALSE(frame->hasPage());
    CHECK_FALSE(frame->canGoBack());
    CHECK_FALSE(frame->canGoForward());
    CHECK_FALSE(frame->goBack());
    CHECK_FALSE(frame->goForward());
    CHECK(frame->backDepth() == 0);
    CHECK(frame->forwardDepth() == 0);

    const Element pageA = makePage("A", "A 内容");
    const Element pageB = makePage("B", "B 内容");
    const Element pageC = makePage("C", "C 内容");

    std::vector<std::pair<NavigationDirection, Element>> navigated;
    frame->onNavigated([&navigated](NavigationEventArgs& args) {
        navigated.emplace_back(args.direction, args.to);
    });

    REQUIRE(frame->navigateTo(pageA));
    reflow(*root);
    CHECK(frame->hasPage());
    CHECK(frame->currentPage() == pageA);
    REQUIRE(visiblePage(*frame) != nullptr);
    CHECK(visiblePage(*frame)->title() == "A");

    REQUIRE(frame->navigateTo(pageB));
    reflow(*root);
    CHECK(frame->currentPage() == pageB);
    CHECK(frame->backDepth() == 1);
    CHECK(frame->forwardDepth() == 0);
    CHECK(visiblePage(*frame)->title() == "B");
    REQUIRE(visiblePage(*frame)->children().size() == 1);
    CHECK(dynamic_cast<Button*>(visiblePage(*frame)->children()[0].get()) != nullptr);

    REQUIRE(frame->navigateTo(pageC));
    reflow(*root);
    CHECK(frame->backDepth() == 2);

    // 后退：B；再后退：A；前进：B。
    REQUIRE(frame->goBack());
    reflow(*root);
    CHECK(frame->currentPage() == pageB);
    CHECK(frame->backDepth() == 1);
    CHECK(frame->forwardDepth() == 1);
    CHECK(visiblePage(*frame)->title() == "B");
    REQUIRE(frame->goBack());
    reflow(*root);
    CHECK(frame->currentPage() == pageA);
    CHECK(frame->backDepth() == 0);
    CHECK(frame->forwardDepth() == 2);
    CHECK(visiblePage(*frame)->title() == "A");
    REQUIRE(frame->goForward());
    reflow(*root);
    CHECK(frame->currentPage() == pageB);
    CHECK(frame->backDepth() == 1);
    CHECK(frame->forwardDepth() == 1);

    // 新导航清空前进栈，并把当前页压入后退栈。
    const Element pageD = makePage("D", "D 内容");
    REQUIRE(frame->navigateTo(pageD));
    reflow(*root);
    CHECK(frame->currentPage() == pageD);
    CHECK(frame->backDepth() == 2);
    CHECK(frame->forwardDepth() == 0);
    CHECK_FALSE(frame->canGoForward());
    CHECK(visiblePage(*frame)->title() == "D");

    // 事件记录方向与目标。
    REQUIRE(navigated.size() == 7);
    CHECK(navigated[0].first == NavigationDirection::New);
    CHECK(navigated[0].second == pageA);
    CHECK(navigated[3].first == NavigationDirection::Back);
    CHECK(navigated[4].first == NavigationDirection::Back);
    CHECK(navigated[5].first == NavigationDirection::Forward);

    // 清空历史释放其余页面，只留当前页。
    frame->clearHistory();
    reflow(*root);
    CHECK(frame->backDepth() == 0);
    CHECK(frame->forwardDepth() == 0);
    std::vector<Page*> pages;
    collectPages(*frame, pages);
    CHECK(pages.size() == 1);
    CHECK(visiblePage(*frame)->title() == "D");
}

TEST_CASE("Navigating can be cancelled from the navigating handler", "[frame]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    Ref<Widget> root = reconciler.mount(Element(Frame()), dispatcher);
    REQUIRE(root);
    auto* frame = dynamic_cast<Frame*>(root.get());
    REQUIRE(frame != nullptr);
    reflow(*root);

    const Element pageA = makePage("A", "A 内容");
    const Element pageB = makePage("B", "B 内容");
    REQUIRE(frame->navigateTo(pageA));
    reflow(*root);

    int navigated = 0;
    std::vector<NavigationDirection> directions;
    frame->onNavigating([&](NavigationEventArgs& args) {
        directions.push_back(args.direction);
        if (args.to == pageB) {
            args.cancel = true;
        }
    });
    frame->onNavigated([&navigated](NavigationEventArgs&) { ++navigated; });

    CHECK_FALSE(frame->navigateTo(pageB));
    CHECK(frame->currentPage() == pageA);
    CHECK(frame->backDepth() == 0);
    CHECK(frame->forwardDepth() == 0);
    CHECK(navigated == 0);
    CHECK(visiblePage(*frame)->title() == "A");

    // 正常导航仍然可以发生；前进被取消时也不改历史。
    CHECK_FALSE(frame->navigateTo(pageB)); // 仍然被取消
    CHECK(frame->currentPage() == pageA);
    REQUIRE(frame->navigateTo(makePage("C", "C 内容")));
    reflow(*root);
    CHECK(frame->backDepth() == 1);
    frame->onNavigating([&](NavigationEventArgs& args) {
        directions.push_back(args.direction);
        args.cancel = true;
    });
    CHECK_FALSE(frame->goBack());
    CHECK(frame->currentPage() != pageA);
    CHECK(frame->backDepth() == 1);
    CHECK(navigated == 1);
}

TEST_CASE("A frame keeps visited pages alive and clears focus when leaving", "[frame]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    Ref<Widget> root = reconciler.mount(Element(Frame()), dispatcher);
    REQUIRE(root);
    auto* frame = dynamic_cast<Frame*>(root.get());
    REQUIRE(frame != nullptr);
    reflow(*root);

    Page prototype;
    prototype.title("表单");
    prototype.children({Element(TextBox())});
    const Element formPage = Element(prototype);
    const Element otherPage = makePage("其它", "其它内容");

    REQUIRE(frame->navigateTo(formPage));
    reflow(*root);
    TextBox* field = visibleTextBox(*frame);
    REQUIRE(field != nullptr);
    InputRouter router(*root);
    REQUIRE(router.focus().focus(*field));
    router.textInput("abc");
    CHECK(field->text() == "abc");
    CHECK(router.focus().focused() == field);

    REQUIRE(frame->navigateTo(otherPage));
    reflow(*root);
    // 旧页被隐藏并清掉焦点，页面控件仍然活着。
    CHECK(router.focus().focused() == nullptr);
    CHECK(visiblePage(*frame)->title() == "其它");
    CHECK_FALSE(effectivelyVisible(*field));

    REQUIRE(frame->goBack());
    reflow(*root);
    CHECK(visiblePage(*frame)->title() == "表单");
    CHECK(effectivelyVisible(*field));
    CHECK(visibleTextBox(*frame) == field);
    CHECK(field->text() == "abc");
}
