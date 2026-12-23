// List/Repeat template-driven rows (design 05 §7.1.8–§7.1.10): arbitrary row elements,
// ListItem custom bodies, unequal heights and variable-height virtualization.

#include <jewel/core/observable_collection.hpp>
#include <jewel/style/theme.hpp>
#include <jewel/ui/content_control.hpp>
#include <jewel/ui/control.hpp>
#include <jewel/ui/controls/border.hpp>
#include <jewel/ui/controls/button.hpp>
#include <jewel/ui/controls/list.hpp>
#include <jewel/ui/controls/list_item.hpp>
#include <jewel/ui/controls/repeat.hpp>
#include <jewel/ui/controls/scroll_viewer.hpp>
#include <jewel/ui/controls/stack.hpp>
#include <jewel/ui/controls/text_block.hpp>
#include <jewel/ui/element.hpp>
#include <jewel/ui/input.hpp>
#include <jewel/ui/properties.hpp>
#include <jewel/ui/widget.hpp>

#include <catch_amalgamated.hpp>

#include <string>
#include <type_traits>
#include <vector>

#include "ui/reconciler.hpp"
#include "ui/scene_builder.hpp"
#include "support/design_guard.hpp"

using jewel::Border;
using jewel::Dispatcher;
using jewel::Element;
using jewel::ObservableCollection;
using jewel::Ref;
using jewel::TextBlock;
using jewel::Widget;
using jewel::detail::Reconciler;

namespace {

struct Mounted {
    Ref<Widget> root;
    Ref<Widget> control;
};

Mounted mountSized(Element control,
                   Dispatcher& dispatcher,
                   Reconciler& reconciler,
                   jewel::Size size = jewel::Size{320.0f, 400.0f}) {
    Mounted mounted;
    mounted.root = reconciler.mount(jewel::Column().children({std::move(control)}), dispatcher);
    REQUIRE(mounted.root);
    jewel::detail::measureWidget(*mounted.root, size);
    jewel::detail::arrangeWidget(*mounted.root, jewel::Rect{0.0f, 0.0f, size.width, size.height});
    REQUIRE(mounted.root->children().size() == 1);
    mounted.control = mounted.root->children().front();
    return mounted;
}

template <class T>
T* findWidget(Widget& widget) {
    if (auto* found = dynamic_cast<T*>(&widget); found != nullptr) {
        return found;
    }
    for (const Ref<Widget>& child : widget.children()) {
        if (T* found = findWidget<T>(*child); found != nullptr) {
            return found;
        }
    }
    return nullptr;
}

template <class T>
void collectWidgets(Widget& widget, std::vector<T*>& found) {
    if (auto* match = dynamic_cast<T*>(&widget); match != nullptr) {
        found.push_back(match);
    }
    for (const Ref<Widget>& child : widget.children()) {
        collectWidgets<T>(*child, found);
    }
}

void relayout(Widget& root, Reconciler& reconciler, jewel::Size size) {
    jewel::detail::measureWidget(root, size);
    jewel::detail::arrangeWidget(root, jewel::Rect{0.0f, 0.0f, size.width, size.height});
    reconciler.pumpRebuilds(root);
    jewel::detail::measureWidget(root, size);
    jewel::detail::arrangeWidget(root, jewel::Rect{0.0f, 0.0f, size.width, size.height});
}

Element keyedRow(Element row, std::size_t index) {
    return row.withKey(std::to_string(index));
}

} // namespace

TEST_CASE("ListItem is a content control with its own click and focus behavior",
          "[listtemplate]") {
    static_assert(std::is_base_of_v<jewel::ContentControl, jewel::ListItem>);
    static_assert(!std::is_base_of_v<jewel::Button, jewel::ListItem>);

    Dispatcher dispatcher;
    Reconciler reconciler;
    int clicks = 0;
    Element element = Element(jewel::ListItem("标题").onClick(
        [&clicks](const jewel::RoutedEventArgs&) { ++clicks; }));
    Mounted mounted = mountSized(element, dispatcher, reconciler);
    auto* item = dynamic_cast<jewel::ListItem*>(mounted.control.get());
    REQUIRE(item != nullptr);
    CHECK(item->text() == "标题");
    CHECK(item->selectionState() == jewel::ListItem::SelectionState::Unselected);
    item->selected(true);
    CHECK(item->isSelected());
    CHECK(item->selectionState() == jewel::ListItem::SelectionState::Selected);
    item->selected(false);
    CHECK(item->selectionState() == jewel::ListItem::SelectionState::Unselected);

    jewel::InputRouter router(*mounted.root);
    const jewel::Rect box = item->layoutBounds();
    const jewel::Point centre{box.x + box.width * 0.5f, box.y + box.height * 0.5f};
    router.pointerMove(centre);
    CHECK(item->commonState() == jewel::ListItem::CommonState::PointerOver);
    router.pointerDown(centre);
    CHECK(item->commonState() == jewel::ListItem::CommonState::Pressed);
    router.pointerUp(centre);
    CHECK(item->commonState() == jewel::ListItem::CommonState::PointerOver);
    CHECK(clicks == 1);
    CHECK_FALSE(item->isFocused());

    REQUIRE(router.focus().focus(*item));
    CHECK(item->focusState() == jewel::ListItem::FocusState::Focused);
    router.keyDown(jewel::KeyCode::Space, jewel::Modifier::None, false);
    router.keyDown(jewel::KeyCode::Enter, jewel::Modifier::None, false);
    CHECK(clicks == 3);

    // The title is an own property key now, not Button::TextProperty.
    Mounted declared = mountSized(
        Element(jewel::ListItem()).withProperty(jewel::ListItem::TextProperty, std::string("声明")),
        dispatcher, reconciler);
    auto* declaredItem = dynamic_cast<jewel::ListItem*>(declared.control.get());
    REQUIRE(declaredItem != nullptr);
    CHECK(declaredItem->text() == "声明");

    // A disabled item ignores pointer and keyboard activation.
    int disabledClicks = 0;
    jewel::ListItem disabled("禁用");
    disabled.onClick([&disabledClicks](const jewel::RoutedEventArgs&) { ++disabledClicks; });
    disabled.enabled(false);
    Mounted disabledMounted = mountSized(Element(disabled), dispatcher, reconciler);
    auto* disabledItem = dynamic_cast<jewel::ListItem*>(disabledMounted.control.get());
    REQUIRE(disabledItem != nullptr);
    jewel::InputRouter disabledRouter(*disabledMounted.root);
    const jewel::Rect disabledBox = disabledItem->layoutBounds();
    const jewel::Point disabledCentre{disabledBox.x + disabledBox.width * 0.5f,
                                      disabledBox.y + disabledBox.height * 0.5f};
    disabledRouter.pointerMove(disabledCentre);
    disabledRouter.pointerDown(disabledCentre);
    disabledRouter.pointerUp(disabledCentre);
    disabledRouter.keyDown(jewel::KeyCode::Space, jewel::Modifier::None, false);
    CHECK(disabledClicks == 0);
}

TEST_CASE("List source factory wraps returned elements as ListItem bodies", "[listtemplate]") {
    JEWEL_SKIP_UNLESS_MD3();
    struct Entry {
        std::string title;
        float height = 0.0f;
    };
    ObservableCollection<Entry> entries;
    entries.add(Entry{"low", 72.0f});
    entries.add(Entry{"tall", 120.0f});

    Dispatcher dispatcher;
    Reconciler reconciler;
    int activated = -1;
    jewel::List list;
    list.source(entries,
                [](const Entry& entry, std::size_t) {
                    return Element(Border().minHeight(entry.height));
                })
        .onActivated([&activated](std::size_t index) {
            activated = static_cast<int>(index);
        });

    Ref<Widget> root = reconciler.mount(jewel::Column().children({Element(list)}), dispatcher);
    REQUIRE(root);
    const jewel::Size size{320.0f, 400.0f};
    relayout(*root, reconciler, size);

    auto* mountedList = findWidget<jewel::List>(*root);
    REQUIRE(mountedList != nullptr);
    std::vector<jewel::ListItem*> rows;
    collectWidgets<jewel::ListItem>(*mountedList, rows);
    REQUIRE(rows.size() == 2u);
    for (jewel::ListItem* row : rows) {
        CHECK(row->hasCustomBody());
        REQUIRE(row->children().size() == 1u);
        CHECK(row->children().front()->typeId() == Border::typeTag());
    }
    CHECK(rows[0]->layoutBounds().height == Catch::Approx(72.0f));
    CHECK(rows[1]->layoutBounds().height == Catch::Approx(120.0f));
    CHECK(rows[1]->layoutBounds().y == Catch::Approx(72.0f));

    mountedList->activate(1u);
    CHECK(mountedList->selectedIndex() == 1);
    CHECK(activated == 1);
    relayout(*root, reconciler, size);
    rows.clear();
    collectWidgets<jewel::ListItem>(*mountedList, rows);
    REQUIRE(rows.size() == 2u);
    CHECK(rows[1]->isSelected());
    CHECK_FALSE(rows[0]->isSelected());
    CHECK(rows[1]->selectionState() == jewel::ListItem::SelectionState::Selected);
    CHECK(rows[0]->selectionState() == jewel::ListItem::SelectionState::Unselected);

    // The selection also changes the rendered appearance: the selected wrapped row gets the
    // MD3 SecondaryContainer fill.
    const jewel::Theme theme = jewel::Theme::light();
    jewel::detail::SceneBuildOptions options;
    options.viewport = {size.width, size.height};
    jewel::detail::SceneComposer composer;
    const jewel::render::SceneSnapshot scene = composer.build(*root, options);
    bool selectedFill = false;
    for (const jewel::render::ShapeItem& shape : scene.items) {
        if (shape.paint != jewel::render::ShapePaint::Fill ||
            shape.brush.asRadialGradient() != nullptr) {
            continue;
        }
        const jewel::Rect bounds = shape.shape.transformed(shape.transform).bounds();
        if (shape.brush.flatColor() == theme.color(jewel::style::ColorRole::SecondaryContainer) &&
            bounds.x == Catch::Approx(0.0f) && bounds.y == Catch::Approx(72.0f) &&
            bounds.width == Catch::Approx(320.0f) &&
            bounds.height == Catch::Approx(120.0f)) {
            selectedFill = true;
        }
    }
    CHECK(selectedFill);
}

TEST_CASE("A list item can host an arbitrary full-row body", "[listtemplate]") {
    JEWEL_SKIP_UNLESS_MD3();
    Dispatcher dispatcher;
    Reconciler reconciler;
    jewel::ListItem item;
    item.body(Element(Border().minHeight(88.0f)));

    Mounted mounted = mountSized(Element(item), dispatcher, reconciler);
    auto* rendered = dynamic_cast<jewel::ListItem*>(mounted.control.get());
    REQUIRE(rendered != nullptr);
    CHECK(rendered->hasCustomBody());
    CHECK(rendered->desiredSize().height == Catch::Approx(88.0f));
    REQUIRE(rendered->children().size() == 1);
    CHECK(rendered->children().front()->hitTestVisible() == false);
    if (auto* childControl = dynamic_cast<jewel::Control*>(rendered->children().front().get());
        childControl != nullptr) {
        CHECK_FALSE(childControl->isFocusable());
    }

    // A body shorter than one line still keeps the MD3 minimum row height.
    Mounted shortBody =
        mountSized(Element(jewel::ListItem().body(Element(Border()))), dispatcher, reconciler);
    auto* shortItem = dynamic_cast<jewel::ListItem*>(shortBody.control.get());
    REQUIRE(shortItem != nullptr);
    CHECK(shortItem->desiredSize().height == Catch::Approx(56.0f));
}

TEST_CASE("A custom-body list item paints container state without default texts",
          "[listtemplate]") {
    JEWEL_SKIP_UNLESS_MD3();
    using jewel::render::ShapePaint;
    using jewel::style::ColorRole;

    const jewel::Theme theme = jewel::Theme::light();
    jewel::ListItem item("ignored title");
    item.supportingText("ignored supporting")
        .trailingText("99")
        .body(Element(Border().minHeight(90.0f)))
        .selected(true);

    Dispatcher dispatcher;
    Reconciler reconciler;
    Ref<Widget> root =
        reconciler.mount(jewel::Column().children({Element(item)}), dispatcher);
    REQUIRE(root);
    jewel::detail::measureWidget(*root, jewel::Size{320.0f, 400.0f});
    jewel::detail::arrangeWidget(*root, jewel::Rect{0.0f, 0.0f, 320.0f, 400.0f});

    jewel::detail::SceneBuildOptions options;
    options.viewport = {320.0f, 400.0f};
    jewel::detail::SceneComposer composer;
    const jewel::render::SceneSnapshot scene = composer.build(*root, options);
    // The custom Border has no text, so no glyphs at all: title, supporting and trailing
    // texts are suppressed in custom-body mode.
    CHECK(scene.glyphs.empty());
    bool selectedContainer = false;
    for (const jewel::render::ShapeItem& shape : scene.items) {
        if (shape.paint != ShapePaint::Fill ||
            shape.brush.asRadialGradient() != nullptr) {
            continue;
        }
        const jewel::Rect bounds = shape.shape.transformed(shape.transform).bounds();
        if (shape.brush.flatColor() == theme.color(ColorRole::SecondaryContainer) &&
            bounds.width == Catch::Approx(320.0f) &&
            bounds.height == Catch::Approx(90.0f)) {
            selectedContainer = true;
        }
    }
    CHECK(selectedContainer);
}

TEST_CASE("Removing list activation restores a keyed row's own command", "[listtemplate]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    int rowCalls = 0;
    int listCalls = 0;
    const Element row = jewel::ListItem("native") | jewel::properties::Key << "row"
        | jewel::properties::OnCommand << [&] { ++rowCalls; };
    jewel::List list;
    list.source(jewel::rowsSource({row}));
    list.selectionMode(jewel::SelectionMode::None);
    auto mounted = mountSized(Element(list), dispatcher, reconciler);
    auto& host = dynamic_cast<jewel::List&>(*mounted.control);
    auto* item = findWidget<jewel::ListItem>(host);
    REQUIRE(item);
    item->performClick();
    CHECK(rowCalls == 1);
    host.onActivated([&](std::size_t) { ++listCalls; });
    reconciler.pumpRebuilds(*mounted.root);
    REQUIRE(findWidget<jewel::ListItem>(host) == item);
    item->performClick();
    CHECK(listCalls == 1);
    CHECK(rowCalls == 1);
    host.onActivated({});
    reconciler.pumpRebuilds(*mounted.root);
    REQUIRE(findWidget<jewel::ListItem>(host) == item);
    item->performClick();
    CHECK(listCalls == 1);
    CHECK(rowCalls == 2);
}

TEST_CASE("A list wraps arbitrary rows in list items and keeps selection working",
          "[listtemplate]") {
    JEWEL_SKIP_UNLESS_MD3();
    Dispatcher dispatcher;
    Reconciler reconciler;
    jewel::List list;
    list.source(jewel::rowsSource({
        keyedRow(Element(Border().minHeight(90.0f)), 0),
        keyedRow(Element(TextBlock("raw row")), 1),
        keyedRow(Element(jewel::ListItem("native row")), 2),
    }));
    int activated = -1;
    list.onActivated([&activated](std::size_t index) {
        activated = static_cast<int>(index);
    });

    Ref<Widget> root = reconciler.mount(jewel::Column().children({Element(list)}), dispatcher);
    REQUIRE(root);
    const jewel::Size size{320.0f, 400.0f};
    relayout(*root, reconciler, size);

    auto* mountedList = findWidget<jewel::List>(*root);
    REQUIRE(mountedList != nullptr);
    std::vector<jewel::ListItem*> rows;
    collectWidgets<jewel::ListItem>(*mountedList, rows);
    REQUIRE(rows.size() == 3u);
    CHECK(rows[0]->hasCustomBody());
    CHECK(rows[1]->hasCustomBody());
    CHECK_FALSE(rows[2]->hasCustomBody());
    CHECK(rows[0]->key() == "0");
    CHECK(rows[1]->key() == "1");
    CHECK(rows[2]->key() == "2");
    CHECK(rows[0]->layoutBounds().height == Catch::Approx(90.0f));
    CHECK(rows[1]->layoutBounds().height == Catch::Approx(56.0f));
    CHECK(rows[1]->layoutBounds().y == Catch::Approx(90.0f));
    CHECK(rows[2]->layoutBounds().y == Catch::Approx(146.0f));
    CHECK(rows[0]->showsDivider());
    CHECK(rows[1]->showsDivider());
    CHECK_FALSE(rows[2]->showsDivider());

    mountedList->activate(1u);
    relayout(*root, reconciler, size);
    CHECK(mountedList->selectedIndex() == 1);
    CHECK(activated == 1);
    rows.clear();
    collectWidgets<jewel::ListItem>(*mountedList, rows);
    REQUIRE(rows.size() == 3u);
    CHECK(rows[1]->isSelected());
    CHECK_FALSE(rows[0]->isSelected());
}

TEST_CASE("Repeat source templates produce heterogeneous rows with unequal heights",
          "[listtemplate]") {
    JEWEL_SKIP_UNLESS_MD3();
    struct Entry {
        bool compact = true;
        float height = 120.0f;
    };
    ObservableCollection<Entry> entries;
    entries.add(Entry{true, 0.0f});
    entries.add(Entry{false, 120.0f});
    entries.add(Entry{true, 0.0f});

    jewel::Repeat repeat;
    repeat.source(entries, [](const Entry& entry, std::size_t) -> Element {
        if (entry.compact) {
            return Element(jewel::ListItem("compact"));
        }
        return Element(Border().minHeight(entry.height));
    });

    Dispatcher dispatcher;
    Reconciler reconciler;
    Mounted mounted = mountSized(Element(repeat), dispatcher, reconciler);
    auto* repeatControl = dynamic_cast<jewel::Repeat*>(mounted.control.get());
    REQUIRE(repeatControl != nullptr);
    CHECK(repeatControl->resolvedLayout() == jewel::ItemsLayout::Stack);
    REQUIRE(repeatControl->children().size() == 1u);
    const Ref<Widget>& strip = repeatControl->children().front();
    REQUIRE(strip->children().size() == 3u);
    CHECK(strip->children()[0]->typeId() == jewel::ListItem::typeTag());
    CHECK(strip->children()[1]->typeId() == Border::typeTag());
    CHECK(strip->children()[0]->layoutBounds().height == Catch::Approx(56.0f));
    CHECK(strip->children()[1]->layoutBounds().y == Catch::Approx(56.0f));
    CHECK(strip->children()[1]->layoutBounds().height == Catch::Approx(120.0f));
    CHECK(strip->children()[2]->layoutBounds().y == Catch::Approx(176.0f));
}

TEST_CASE("A variable-height virtual list measures rows on demand and keeps selection",
          "[listtemplate]") {
    JEWEL_SKIP_UNLESS_MD3();
    constexpr int kCount = 100;
    ObservableCollection<int> items;
    for (int index = 0; index < kCount; ++index) {
        items.add(index);
    }

    Dispatcher dispatcher;
    Reconciler reconciler;
    int activated = -1;
    Ref<Widget> root = reconciler.mount(
        Element(jewel::ScrollViewer().content(Element(
            jewel::List()
                .source(items,
                        [](int value, std::size_t) -> Element {
                            if (value % 2 == 0) {
                                return keyedRow(Element(jewel::ListItem("row")),
                                                static_cast<std::size_t>(value));
                            }
                            return keyedRow(Element(Border().minHeight(90.0f)),
                                            static_cast<std::size_t>(value));
                        })
                .estimatedItemExtent(120.0f)
                .overscan(1)
                .onActivated([&activated](std::size_t index) {
                    activated = static_cast<int>(index);
                })))),
        dispatcher);
    REQUIRE(root);
    auto* viewer = dynamic_cast<jewel::ScrollViewer*>(root.get());
    REQUIRE(viewer != nullptr);
    auto* mountedList = findWidget<jewel::List>(*root);
    REQUIRE(mountedList != nullptr);

    const jewel::Size size{320.0f, 200.0f};
    relayout(*root, reconciler, size);
    CHECK(mountedList->resolvedLayout() == jewel::ItemsLayout::Virtual);
    CHECK(mountedList->realizedFirst() == 0u);
    REQUIRE(mountedList->realizedCount() > 0u);
    CHECK(mountedList->realizedCount() < static_cast<std::size_t>(kCount));

    const auto heightOf = [](std::size_t index) { return index % 2 == 0 ? 56.0f : 90.0f; };
    const auto assertWindow = [&](std::vector<jewel::ListItem*>& rows) {
        REQUIRE(rows.size() == mountedList->realizedCount());
        float previousBottom = 0.0f;
        for (std::size_t offset = 0; offset < rows.size(); ++offset) {
            const std::size_t index = mountedList->realizedFirst() + offset;
            CHECK(rows[offset]->key() == std::to_string(index));
            CHECK(rows[offset]->layoutBounds().height ==
                  Catch::Approx(heightOf(index)));
            if (offset == 0u) {
                CHECK(rows[offset]->layoutBounds().y == Catch::Approx(0.0f));
            } else {
                CHECK(rows[offset]->layoutBounds().y ==
                      Catch::Approx(previousBottom));
            }
            previousBottom = rows[offset]->layoutBounds().y + rows[offset]->layoutBounds().height;
        }
        return previousBottom;
    };

    std::vector<jewel::ListItem*> rows;
    collectWidgets<jewel::ListItem>(*mountedList, rows);
    const float measuredHeight = assertWindow(rows);
    // The viewport is covered even though rows measured shorter than the estimate.
    CHECK(measuredHeight >= size.height);
    // Scroll extent uses measured heights where available and the estimate elsewhere; it
    // never exceeds the all-estimated height and never shrinks below the realized rows.
    CHECK(viewer->scrollExtent().height >= measuredHeight);
    CHECK(viewer->scrollExtent().height <=
          Catch::Approx(static_cast<float>(kCount) * 120.0f));

    // Scroll into a region that has never been measured: rows are produced on demand with
    // their real heights, never overlapping.
    viewer->scrollTo(jewel::Point{0.0f, 600.0f});
    relayout(*root, reconciler, size);
    CHECK(mountedList->realizedFirst() > 0u);
    CHECK(mountedList->realizedCount() < static_cast<std::size_t>(kCount));
    rows.clear();
    collectWidgets<jewel::ListItem>(*mountedList, rows);
    REQUIRE(rows.size() == mountedList->realizedCount());
    for (std::size_t offset = 0; offset < rows.size(); ++offset) {
        const std::size_t index = mountedList->realizedFirst() + offset;
        CHECK(rows[offset]->key() == std::to_string(index));
        CHECK(rows[offset]->layoutBounds().height ==
              Catch::Approx(heightOf(index)));
        if (offset > 0u) {
            const auto& previous = rows[offset - 1u]->layoutBounds();
            const auto& current = rows[offset]->layoutBounds();
            CHECK(current.y >= previous.y + previous.height - 0.01f);
        }
        if (index % 2 == 1) {
            CHECK(rows[offset]->hasCustomBody());
        } else {
            CHECK_FALSE(rows[offset]->hasCustomBody());
        }
    }

    // Selecting a wrapped custom row survives the rebuild and keeps its custom body.
    const std::size_t target =
        mountedList->realizedFirst() + mountedList->realizedCount() / 2u;
    mountedList->activate(target);
    relayout(*root, reconciler, size);
    CHECK(mountedList->selectedIndex() == static_cast<int>(target));
    CHECK(activated == static_cast<int>(target));
    rows.clear();
    collectWidgets<jewel::ListItem>(*mountedList, rows);
    jewel::ListItem* selectedRow = nullptr;
    for (jewel::ListItem* row : rows) {
        if (row->key() == std::to_string(target)) {
            selectedRow = row;
        }
    }
    REQUIRE(selectedRow != nullptr);
    CHECK(selectedRow->isSelected());
    CHECK(selectedRow->hasCustomBody() == (target % 2 == 1));
}

TEST_CASE("An explicit virtual layout works without any row extent",
          "[listtemplate]") {
    ObservableCollection<int> items;
    for (int index = 0; index < 200; ++index) {
        items.add(index);
    }

    Dispatcher dispatcher;
    Reconciler reconciler;
    Ref<Widget> root = reconciler.mount(
        Element(jewel::ScrollViewer().content(Element(
            jewel::Repeat()
                .source(items,
                        [](int value, std::size_t) -> Element {
                            return Element(jewel::ListItem("row " + std::to_string(value)));
                        })
                .itemsLayout(jewel::ItemsLayout::Virtual)
                .overscan(1)))),
        dispatcher);
    REQUIRE(root);
    auto* viewer = dynamic_cast<jewel::ScrollViewer*>(root.get());
    REQUIRE(viewer != nullptr);
    auto* repeat = findWidget<jewel::Repeat>(*root);
    REQUIRE(repeat != nullptr);

    const jewel::Size size{320.0f, 200.0f};
    relayout(*root, reconciler, size);
    CHECK(repeat->resolvedLayout() == jewel::ItemsLayout::Virtual);
    CHECK(repeat->realizedFirst() == 0u);
    REQUIRE(repeat->realizedCount() > 0u);
    CHECK(repeat->realizedCount() < 200u);
    CHECK(viewer->scrollExtent().height > size.height);
}
