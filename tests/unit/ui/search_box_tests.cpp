// 搜索框（设计 05 §7.1.23）：胶囊布局、内部 bare 文本框、用户编辑/提交/清除回调、
// 声明式绑定与载荷，以及禁用透传和 MD3 外观渲染。
//
// 交互用例走真实的 `InputRouter` 与设计包的 `SearchBoxVisual`：几何与清除按钮命中都
// 来自视觉契约，控件侧不另算一份。

#include <catch_amalgamated.hpp>
#include <jewel/core/binding.hpp>
#include <jewel/core/property.hpp>
#include <jewel/graphics/box_shape.hpp>
#include <jewel/style/control_visual.hpp>
#include <jewel/ui/command.hpp>
#include <jewel/ui/controls/search_box.hpp>
#include <jewel/ui/controls/stack.hpp>
#include <jewel/ui/controls/text_box.hpp>
#include <jewel/ui/element.hpp>
#include <jewel/ui/input.hpp>
#include <jewel/ui/widget.hpp>

#include <algorithm>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <render/api/scene.hpp>

#include "ui/reconciler.hpp"
#include "ui/scene_builder.hpp"
#include "ui/widget_factory.hpp"
#include "support/design_guard.hpp"

using jewel::Column;
using jewel::Command;
using jewel::Dispatcher;
using jewel::Element;
using jewel::InputRouter;
using jewel::KeyCode;
using jewel::Modifier;
using jewel::Point;
using jewel::Property;
using jewel::Rect;
using jewel::Ref;
using jewel::SearchBox;
using jewel::Size;
using jewel::TextBox;
using jewel::Widget;
using jewel::detail::Reconciler;
using jewel::style::SearchBoxView;

namespace {

constexpr float kWidth = 300.0f;
constexpr float kHeight = 56.0f;
constexpr float kInset = 52.0f;
constexpr float kFieldWidth = kWidth - 2.0f * kInset;

// 只回答"令牌原样返回"的视觉宿主：直接问当前设计包的 `SearchBoxVisual` 要几何。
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

void relayout(Widget& root, Size size) {
    jewel::detail::measureWidget(root, size);
    jewel::detail::arrangeWidget(root, Rect{0.0f, 0.0f, size.width, size.height});
}

jewel::render::SceneSnapshot buildScene(Widget& root) {
    jewel::detail::SceneBuildOptions options;
    options.viewport = {kWidth, kHeight};
    jewel::detail::SceneComposer composer;
    return composer.build(root, options);
}

bool hasFillWithBounds(const jewel::render::SceneSnapshot& scene, const Rect& expected) {
    for (const jewel::render::ShapeItem& item : scene.items) {
        if (item.paint != jewel::render::ShapePaint::Fill) {
            continue;
        }
        const std::optional<Rect> bounds = item.shape.bounds();
        if (bounds.has_value() && *bounds == expected) {
            return true;
        }
    }
    return false;
}

bool hasThinFill(const jewel::render::SceneSnapshot& scene) {
    for (const jewel::render::ShapeItem& item : scene.items) {
        if (item.paint != jewel::render::ShapePaint::Fill) {
            continue;
        }
        const std::optional<Rect> bounds = item.shape.bounds();
        if (bounds.has_value() && bounds->height <= 1.5f && bounds->width > 1.0f) {
            return true;
        }
    }
    return false;
}

bool hasShapeCenteredIn(const jewel::render::SceneSnapshot& scene, const Rect& region) {
    for (const jewel::render::ShapeItem& item : scene.items) {
        const std::optional<Rect> bounds = item.shape.bounds();
        if (!bounds.has_value()) {
            continue;
        }
        const Point center{bounds->x + bounds->width * 0.5f,
                           bounds->y + bounds->height * 0.5f};
        if (region.contains(center)) {
            return true;
        }
    }
    return false;
}

bool hasBorderWithBounds(const jewel::render::SceneSnapshot& scene, const Rect& expected) {
    for (const jewel::render::ShapeItem& item : scene.items) {
        if (item.paint != jewel::render::ShapePaint::Border) {
            continue;
        }
        const std::optional<Rect> bounds = item.shape.bounds();
        if (bounds.has_value() && *bounds == expected) {
            return true;
        }
    }
    return false;
}

} // namespace

TEST_CASE("A search box lays out a bare field between the leading and trailing insets",
          "[searchbox]") {
    JEWEL_SKIP_UNLESS_MD3();
    Dispatcher dispatcher;
    Reconciler reconciler;
    Ref<Widget> root = reconciler.mount(Element(SearchBox()), dispatcher);
    REQUIRE(root);
    auto* box = dynamic_cast<SearchBox*>(root.get());
    REQUIRE(box != nullptr);
    relayout(*root, Size{kWidth, kHeight});

    REQUIRE(box->children().size() == 1);
    auto* field = dynamic_cast<TextBox*>(box->children()[0].get());
    REQUIRE(field != nullptr);

    CHECK_FALSE(box->isFocusable());
    CHECK(field->isFocusable());
    CHECK(box->layoutBounds() == Rect{0.0f, 0.0f, kWidth, kHeight});
    CHECK(field->layoutBounds() == Rect{kInset, 0.0f, kFieldWidth, kHeight});
    CHECK(field->variant() == "bare");
    CHECK_FALSE(field->acceptsReturn());
    CHECK(field->wrapping() == jewel::TextWrapping::NoWrap);
    CHECK_FALSE(box->hasText());
    CHECK(box->text().empty());
    CHECK(box->placeholder().empty());
    CHECK(box->variant().empty());

    // 属性转发到内部文本框；SearchBox 自身的样式名不覆盖文本框的 `"bare"`。
    box->text("query");
    CHECK(box->text() == "query");
    CHECK(field->text() == "query");
    CHECK(box->hasText());
    box->placeholder("搜索");
    CHECK(box->placeholder() == "搜索");
    CHECK(field->placeholder() == "搜索");
    box->variant("outlined");
    CHECK(box->variant() == "outlined");
    CHECK(field->variant() == "bare");

    // 带初始文本的构造与程序化清空。
    SearchBox seeded("abc");
    CHECK(seeded.text() == "abc");
    CHECK(seeded.hasText());
    seeded.clear();
    CHECK_FALSE(seeded.hasText());
    CHECK(seeded.text().empty());
}

TEST_CASE("The search box visual reserves room for the icon and clear button", "[searchbox]") {
    JEWEL_SKIP_UNLESS_MD3();
    VisualHostProbe host;
    const std::unique_ptr<jewel::style::SearchBoxVisual> visual =
        jewel::style::createSearchBoxVisual(host);
    REQUIRE(visual);

    SearchBox box;
    SearchBoxView view{
        .theme = box.theme(),
        .bounds = Rect{0.0f, 0.0f, kWidth, kHeight},
    };
    CHECK(visual->leadingInset(view) == kInset);
    CHECK(visual->trailingInset(view) == kInset);
    CHECK(visual->fieldBounds(view) == Rect{kInset, 0.0f, kFieldWidth, kHeight});

    // 清除按钮只在有文本时命中：40×40 圆钮贴右 8 DIP、垂直居中。
    CHECK_FALSE(visual->clearButtonAt(view, Point{272.0f, 28.0f}));
    view.hasText = true;
    CHECK(visual->clearButtonAt(view, Point{272.0f, 28.0f}));
    CHECK(visual->clearButtonAt(view, Point{256.0f, 12.0f}));
    CHECK_FALSE(visual->clearButtonAt(view, Point{250.0f, 28.0f}));
    CHECK_FALSE(visual->clearButtonAt(view, Point{296.0f, 28.0f}));

    const float unbounded = std::numeric_limits<float>::infinity();
    const Size natural = visual->measure(view, Size{unbounded, unbounded}, Size{80.0f, 24.0f});
    CHECK(natural.width == 240.0f);
    CHECK(natural.height == kHeight);
    const Size stretched = visual->measure(view, Size{420.0f, unbounded}, Size{80.0f, 24.0f});
    CHECK(stretched.width == 420.0f);
    CHECK(stretched.height == kHeight);
    const Size tall = visual->measure(view, Size{unbounded, unbounded}, Size{80.0f, 60.0f});
    CHECK(tall.height == 60.0f);

    SearchBoxView narrow = view;
    narrow.bounds = Rect{0.0f, 0.0f, 80.0f, kHeight};
    CHECK(visual->fieldBounds(narrow) == Rect{kInset, 0.0f, 0.0f, kHeight});

    const jewel::Shape surface = visual->surface(view);
    const std::optional<Rect> bounds = surface.bounds();
    REQUIRE(bounds.has_value());
    CHECK(bounds->width == kWidth);
    CHECK(bounds->height == kHeight);
}

TEST_CASE("A search box reports user edits, submits, and clears from button or Escape",
          "[searchbox]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    std::vector<std::string> edits;
    std::vector<std::string> submits;
    SearchBox prototype;
    prototype.onTextChanged([&edits](const std::string& text) { edits.push_back(text); })
        .onSubmit([&submits](const std::string& text) { submits.push_back(text); });
    Ref<Widget> root = reconciler.mount(Element(std::move(prototype)), dispatcher);
    REQUIRE(root);
    auto* box = dynamic_cast<SearchBox*>(root.get());
    REQUIRE(box != nullptr);
    relayout(*root, Size{kWidth, kHeight});
    REQUIRE(box->children().size() == 1);
    auto* field = dynamic_cast<TextBox*>(box->children()[0].get());
    REQUIRE(field != nullptr);

    std::vector<std::string> observed;
    const jewel::Subscription subscription = box->observeProperty(
        SearchBox::TextProperty, [&observed](const std::string& text) { observed.push_back(text); });

    InputRouter router(*root);
    // 点在搜索图标（不属于文本框）上：焦点落到内部文本框。
    const Point iconPoint{28.0f, 28.0f};
    router.pointerMove(iconPoint);
    router.pointerDown(iconPoint);
    router.pointerUp(iconPoint);
    CHECK(router.focus().focused() == field);

    // 用户键入：字段、SearchBox 文本、属性观察者与载荷回调一起走。
    router.textInput("sea");
    CHECK(box->text() == "sea");
    CHECK_FALSE(edits.empty());
    CHECK(edits.back() == "sea");
    REQUIRE_FALSE(observed.empty());
    CHECK(observed.back() == "sea");

    // 程序化写入走属性通道、不触发用户回调。
    const std::size_t editCount = edits.size();
    box->text("moon");
    CHECK(box->text() == "moon");
    CHECK(edits.size() == editCount);
    CHECK(observed.back() == "moon");
    box->clear();
    CHECK_FALSE(box->hasText());
    CHECK(edits.size() == editCount);
    CHECK(observed.back().empty());

    // Enter / 小键盘 Enter / 显式 submit() 都提交当前文本。
    box->text("hello");
    REQUIRE(router.focus().focus(*field));
    CHECK(router.keyDown(KeyCode::Enter, Modifier::None, false));
    REQUIRE(submits.size() == 1);
    CHECK(submits.back() == "hello");
    CHECK(router.keyDown(KeyCode::NumpadEnter, Modifier::None, false));
    CHECK(submits.size() == 2);
    box->submit();
    CHECK(submits.size() == 3);

    // 有文本时 Esc 清空并回调；空文本时留给外层。
    edits.clear();
    observed.clear();
    CHECK(router.keyDown(KeyCode::Escape, Modifier::None, false));
    CHECK_FALSE(box->hasText());
    REQUIRE(edits.size() == 1);
    CHECK(edits.back().empty());
    REQUIRE(observed.size() == 1);
    CHECK(observed.back().empty());
    CHECK_FALSE(router.keyDown(KeyCode::Escape, Modifier::None, false));
    CHECK(edits.size() == 1);

    // 清除按钮：按下并松开在同一按钮上才清空，且焦点留在文本框。
    box->text("abc");
    REQUIRE(router.focus().focus(*field));
    router.textInput("d");
    CHECK(box->text() == "abcd");
    edits.clear();
    const Point clearPoint{272.0f, 28.0f};
    router.pointerMove(clearPoint);
    router.pointerDown(clearPoint);
    router.pointerUp(clearPoint);
    CHECK(box->text().empty());
    REQUIRE(edits.size() == 1);
    CHECK(edits.back().empty());
    CHECK(router.focus().focused() == field);

    // 按下后拖出去松开：不清空，也不回调。
    box->text("keep");
    edits.clear();
    router.pointerMove(clearPoint);
    router.pointerDown(clearPoint);
    router.pointerMove(Point{150.0f, 28.0f});
    router.pointerUp(Point{150.0f, 28.0f});
    CHECK(box->text() == "keep");
    CHECK(edits.empty());

    // 无文本时清除按钮不可命中：按下同一位置只把焦点交给文本框。
    box->clear();
    router.pointerMove(iconPoint);
    router.pointerDown(clearPoint);
    router.pointerUp(clearPoint);
    CHECK(router.focus().focused() == field);
    CHECK(box->text().empty());
}

TEST_CASE("SearchBox keeps its editor outside child reconciliation", "[searchbox]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    const Element declaration = SearchBox("query");
    CHECK(declaration.children().empty());
    auto root = reconciler.mount(declaration, dispatcher);
    REQUIRE(root);
    REQUIRE(root->children().size() == 1);
    auto* field = dynamic_cast<TextBox*>(root->children().front().get());
    REQUIRE(field);
    field->text("edited");
    const auto stats = reconciler.reconcile(declaration, *root);
    CHECK(stats.reused == 0);
    REQUIRE(root->children().size() == 1);
    REQUIRE(root->children().front().get() == field);
    CHECK(field->text() == "edited");
    CHECK(Element(*root).children().empty());
}

TEST_CASE("A search box element carries bindings and a command", "[searchbox]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    Property<std::string> query{"init"};
    Property<std::string> variant{std::string("outlined")};
    int fired = 0;
    Ref<Widget> root = reconciler.mount(
        Column().children({
            Element(SearchBox())
                .withBinding(SearchBox::TextProperty, jewel::bindTwoWay(query))
                .withBinding(SearchBox::VariantProperty, jewel::bind(variant))
                .withProperty(SearchBox::PlaceholderProperty, std::string("搜索"))
                .withCommand(Command([&fired] { ++fired; })),
        }),
        dispatcher);
    REQUIRE(root);
    relayout(*root, Size{kWidth, 120.0f});
    REQUIRE(root->children().size() == 1);
    auto* box = dynamic_cast<SearchBox*>(root->children()[0].get());
    REQUIRE(box != nullptr);
    REQUIRE(box->children().size() == 1);
    auto* field = dynamic_cast<TextBox*>(box->children()[0].get());
    REQUIRE(field != nullptr);

    CHECK(box->text() == "init");
    CHECK(field->text() == "init");
    CHECK(box->variant() == "outlined");
    CHECK(box->placeholder() == "搜索");
    CHECK(field->placeholder() == "搜索");

    InputRouter router(*root);
    REQUIRE(router.focus().focus(*field));
    router.textInput("!");
    CHECK(box->text() == "init!");
    CHECK(query.get() == "init!");

    // 外部改绑定写回文本，不触发命令。
    query.set("from property");
    CHECK(box->text() == "from property");
    CHECK(fired == 0);

    CHECK(router.keyDown(KeyCode::Enter, Modifier::None, false));
    CHECK(fired == 1);
}

TEST_CASE("A disabled search box ignores pointer and keys", "[searchbox]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    std::vector<std::string> submits;
    SearchBox prototype;
    prototype.text("abc").onSubmit(
        [&submits](const std::string& text) { submits.push_back(text); });
    Ref<Widget> root = reconciler.mount(Element(std::move(prototype)), dispatcher);
    REQUIRE(root);
    auto* box = dynamic_cast<SearchBox*>(root.get());
    REQUIRE(box != nullptr);
    relayout(*root, Size{kWidth, kHeight});
    REQUIRE(box->children().size() == 1);
    auto* field = dynamic_cast<TextBox*>(box->children()[0].get());
    REQUIRE(field != nullptr);

    InputRouter router(*root);
    REQUIRE(router.focus().focus(*field));
    box->enabled(false);
    CHECK_FALSE(field->isEnabled());
    CHECK_FALSE(router.keyDown(KeyCode::Enter, Modifier::None, false));
    CHECK(submits.empty());

    const Point clearPoint{272.0f, 28.0f};
    router.pointerMove(clearPoint);
    router.pointerDown(clearPoint);
    router.pointerUp(clearPoint);
    CHECK(box->text() == "abc");

    box->enabled(true);
    CHECK(field->isEnabled());
    router.pointerMove(clearPoint);
    router.pointerDown(clearPoint);
    router.pointerUp(clearPoint);
    CHECK_FALSE(box->hasText());
}

TEST_CASE("The search box paints its container, search icon and conditional clear button",
          "[searchbox]") {
    JEWEL_SKIP_UNLESS_MD3();
    Dispatcher dispatcher;
    Reconciler reconciler;
    Ref<Widget> root = reconciler.mount(Element(SearchBox()), dispatcher);
    REQUIRE(root);
    auto* box = dynamic_cast<SearchBox*>(root.get());
    REQUIRE(box != nullptr);
    relayout(*root, Size{kWidth, kHeight});

    const Rect bar{0.0f, 0.0f, kWidth, kHeight};
    const Rect clearButton{252.0f, 8.0f, 40.0f, 40.0f};
    const jewel::render::SceneSnapshot empty = buildScene(*root);
    // 容器填满胶囊；内部文本框是 bare 变体，不画自己的容器与底部指示条。
    CHECK(hasFillWithBounds(empty, bar));
    CHECK_FALSE(hasThinFill(empty));
    // 前置搜索图标画在左侧 24×24 盒里；无文本时清除按钮不画。
    CHECK(hasShapeCenteredIn(empty, Rect{16.0f, 16.0f, 24.0f, 24.0f}));
    CHECK_FALSE(hasShapeCenteredIn(empty, clearButton));

    box->text("query");
    const jewel::render::SceneSnapshot withText = buildScene(*root);
    CHECK(hasShapeCenteredIn(withText, clearButton));

    // 描边变体不画容器填充，改画 1 DIP 轮廓。
    box->variant("outlined");
    const jewel::render::SceneSnapshot outlined = buildScene(*root);
    CHECK_FALSE(hasFillWithBounds(outlined, bar));
    CHECK(hasBorderWithBounds(outlined, bar));
    CHECK(hasShapeCenteredIn(outlined, Rect{16.0f, 16.0f, 24.0f, 24.0f}));
    CHECK(hasShapeCenteredIn(outlined, clearButton));
}
