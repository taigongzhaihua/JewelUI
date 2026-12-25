// Card: non-interactive by default, auto-interactive when given a click or command,
// focusability and pointer activation.

#include <jewel/ui/controls/card.hpp>
#include <jewel/ui/controls/stack.hpp>
#include <jewel/ui/controls/text_block.hpp>
#include <jewel/ui/input.hpp>
#include <jewel/ui/properties.hpp>

#include <catch_amalgamated.hpp>

#include "ui/input_internal.hpp"
#include "ui/reconciler.hpp"
#include "ui/widget_internal.hpp"

using jewel::Card;
using jewel::Command;
using jewel::Dispatcher;
using jewel::Element;
using jewel::InputRouter;
using jewel::Point;
using jewel::PointerButton;
using jewel::Rect;
using jewel::Ref;
using jewel::RoutedEventArgs;
using jewel::Size;
using jewel::detail::Reconciler;

namespace {

void layout(jewel::Widget& widget) {
    jewel::detail::measureWidget(widget, Size{240.0f, 120.0f});
    jewel::detail::arrangeWidget(widget, Rect{0.0f, 0.0f, 240.0f, 120.0f});
}

constexpr Point kCenter{40.0f, 40.0f};

void click(InputRouter& router) {
    router.pointerMove(kCenter);
    router.pointerDown(kCenter, PointerButton::Left);
    router.pointerUp(kCenter, PointerButton::Left);
}

struct CommandCard final : Card {
    explicit CommandCard(Dispatcher& dispatcher) : Card(dispatcher) {}
    using Card::applyCommand;
};

} // namespace

TEST_CASE("A card stays non-interactive until an action or command is set", "[card]") {
    Dispatcher dispatcher;
    Ref<Card> card(new Card(dispatcher));
    layout(*card);
    CHECK_FALSE(card->isInteractive());
    CHECK_FALSE(jewel::detail::InputAccess::isFocusable(*card));

    InputRouter router(*card);
    click(router);
    CHECK(card->commonState() == Card::CommonState::Normal);

    int clicks = 0;
    card->onClick([&](const RoutedEventArgs&) { ++clicks; });
    CHECK(card->isInteractive());
    CHECK(jewel::detail::InputAccess::isFocusable(*card));

    click(router);
    CHECK(clicks == 1);
    CHECK(card->commonState() == Card::CommonState::PointerOver);

    card->interactive(false);
    click(router);
    CHECK(clicks == 1);
    CHECK(card->commonState() == Card::CommonState::Normal);
}

TEST_CASE("A card command enables interaction and performs through the click path", "[card]") {
    Dispatcher dispatcher;
    Ref<CommandCard> card(new CommandCard(dispatcher));
    layout(*card);
    int calls = 0;
    card->applyCommand(Command([&] { ++calls; }));
    CHECK(card->isInteractive());
    CHECK(jewel::detail::InputAccess::isFocusable(*card));
    card->performClick();
    CHECK(calls == 1);

    card->interactive(false);
    card->performClick();
    CHECK(calls == 1);

    card->interactive(true);
    card->performClick();
    CHECK(calls == 2);
}

TEST_CASE("Declarative card click and command leave interaction enabled after mounting",
          "[card]") {
    Dispatcher dispatcher;
    int clicks = 0;
    const Element clickCard = Card()
        | jewel::properties::OnClick << [&](const RoutedEventArgs&) { ++clicks; };
    Reconciler clickReconciler;
    const auto clickRoot = clickReconciler.mount(clickCard, dispatcher);
    auto* clicked = dynamic_cast<Card*>(clickRoot.get());
    REQUIRE(clicked != nullptr);
    CHECK(clicked->isInteractive());
    CHECK(jewel::detail::InputAccess::isFocusable(*clicked));
    clicked->performClick();
    CHECK(clicks == 1);

    const Element commandCard = Card()
        | jewel::properties::OnCommand << [&] { clicks += 10; };
    Reconciler commandReconciler;
    const auto commandRoot = commandReconciler.mount(commandCard, dispatcher);
    auto* commanded = dynamic_cast<Card*>(commandRoot.get());
    REQUIRE(commanded != nullptr);
    CHECK(commanded->isInteractive());
    commanded->performClick();
    CHECK(clicks == 11);
}

TEST_CASE("An interactive card hovers and clicks through its content tree", "[card]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    int clicks = 0;
    const Element tree = Card()
        | jewel::properties::Key << "card"
        | jewel::properties::Padding << jewel::Thickness::all(8.0f)
        | jewel::properties::OnClick << [&](const RoutedEventArgs&) { ++clicks; }
        | jewel::properties::Content
            << (jewel::Column() | jewel::properties::Spacing << 4.0f
                | jewel::properties::Children << jewel::Elements{
                       jewel::TextBlock("title") | jewel::properties::Key << "title",
                       jewel::TextBlock("body") | jewel::properties::Key << "body",
                   });
    const auto root = reconciler.mount(tree, dispatcher);
    REQUIRE(root);
    layout(*root);
    auto* card = dynamic_cast<Card*>(root.get());
    REQUIRE(card != nullptr);

    const auto findKey = [](const auto& self, const jewel::Widget& widget,
                            std::string_view key) -> const jewel::Widget* {
        if (std::string_view(widget.key()) == key) {
            return &widget;
        }
        for (const Ref<jewel::Widget>& child : widget.children()) {
            if (child != nullptr) {
                if (const jewel::Widget* found = self(self, *child, key); found != nullptr) {
                    return found;
                }
            }
        }
        return nullptr;
    };
    const auto centerOf = [](const jewel::Widget& widget) {
        const Rect bounds = widget.boundsInRoot();
        return Point{bounds.x + bounds.width * 0.5f, bounds.y + bounds.height * 0.5f};
    };
    const auto* title = findKey(findKey, *root, "title");
    const auto* body = findKey(findKey, *root, "body");
    REQUIRE(title != nullptr);
    REQUIRE(body != nullptr);
    const Point titlePoint = centerOf(*title);
    const Point bodyPoint = centerOf(*body);

    InputRouter router(*root);
    router.pointerMove(Point{4.0f, 60.0f});
    CHECK(card->commonState() == Card::CommonState::PointerOver);
    router.pointerMove(titlePoint);
    CHECK(card->commonState() == Card::CommonState::PointerOver);
    router.pointerMove(bodyPoint);
    CHECK(card->commonState() == Card::CommonState::PointerOver);

    router.pointerDown(bodyPoint, PointerButton::Left);
    CHECK(card->commonState() == Card::CommonState::Pressed);
    router.pointerUp(bodyPoint, PointerButton::Left);
    CHECK(clicks == 1);
    CHECK(card->commonState() == Card::CommonState::PointerOver);

    router.pointerMove(Point{300.0f, 300.0f});
    CHECK(card->commonState() == Card::CommonState::Normal);
}
