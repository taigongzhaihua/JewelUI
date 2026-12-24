// 逐帧重建场景的预算检查：动画帧的形态是"只有一个控件的显示列表过期，其余全部命中
// 录制缓存"，但整棵树仍要被压平成显示列表、再压平成场景条目。这两步决定了动画期间
// UI 线程的每帧成本。
//
// 时间断言只在 release 构建中生效；debug 构建只打印耗时。

#include <jewel/core/binding.hpp>
#include <jewel/core/property.hpp>
#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/ui/controls/button.hpp>
#include <jewel/ui/controls/check_box.hpp>
#include <jewel/ui/controls/grid.hpp>
#include <jewel/ui/controls/search_box.hpp>
#include <jewel/ui/controls/slider.hpp>
#include <jewel/ui/controls/stack.hpp>
#include <jewel/ui/controls/text_box.hpp>
#include <jewel/ui/controls/text_block.hpp>
#include <jewel/ui/controls/toggle_button.hpp>
#include <jewel/ui/paint_context.hpp>
#include <jewel/ui/properties.hpp>
#include <jewel/ui/tooltip_service.hpp>
#include <jewel/ui/widget.hpp>

#include <algorithm>
#include <array>
#include <catch_amalgamated.hpp>
#include <chrono>
#include <cstdint>
#include <functional>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>

#if defined(_MSC_VER)
#include <malloc.h>
#endif

#include "render/api/scene_builder.hpp"
#include "text/glyph_cache.hpp"
#include "ui/element_internal.hpp"
#include "ui/paint_internal.hpp"
#include "ui/reconciler.hpp"
#include "ui/scene_builder.hpp"
#include "ui/widget_internal.hpp"

namespace {

using jewel::Brush;
using jewel::Color;
using jewel::CornerRadii;
using jewel::Dispatcher;
using jewel::Rect;
using jewel::Ref;
using jewel::Size;
using jewel::SolidBrush;
using jewel::Widget;
using jewel::detail::SceneBuildOptions;
using jewel::detail::SceneComposer;

// 长列表跨越多屏，动画目标要选在首屏内。
constexpr Size kViewport{3840.0f, 2160.0f};
constexpr int kCards = 200;
constexpr int kPasses = 20;

double milliseconds(std::chrono::steady_clock::duration span) {
    return std::chrono::duration<double, std::milli>(span).count();
}

// 一张卡片画两条指令：背景与图标，接近真实控件的指令密度。
class Card : public Widget {
public:
    Card(Dispatcher& dispatcher, Size content) : Widget(dispatcher), content_(content) {}

    static jewel::TypeId typeTag() noexcept { return typeIdOf<Card>(); }

    jewel::TypeId typeId() const noexcept override { return typeTag(); }

protected:
    Size measure(Size availableSize) override {
        (void)availableSize;
        return content_;
    }

    void paint(jewel::PaintContext& context) override {
        const Rect box{0.0f, 0.0f, content_.width, content_.height};
        context.drawShape(rectShape(box, CornerRadii::uniform(12.0f)), background_);
        context.drawShape(rectShape(Rect{16.0f, 16.0f, 32.0f, 32.0f}, CornerRadii::uniform(16.0f)),
                          accent_);
    }

private:
    Size content_;
    Brush background_ = SolidBrush{Color::fromHex(0xFFFEF7FF)};
    Brush accent_ = SolidBrush{Color::fromHex(0xFF6750A4)};
};

// 单列容器：卡片按行排布，正好是一条长列表的形状。
class Column : public Widget {
public:
    explicit Column(Dispatcher& dispatcher) : Widget(dispatcher) {}

    static jewel::TypeId typeTag() noexcept { return typeIdOf<Column>(); }

    jewel::TypeId typeId() const noexcept override { return typeTag(); }

    void add(Ref<Widget> child) {
        std::vector<Ref<Widget>> next(children().begin(), children().end());
        next.push_back(std::move(child));
        setChildren(std::move(next));
    }

protected:
    Size measure(Size availableSize) override {
        float width = 0.0f;
        float height = 0.0f;
        for (const Ref<Widget>& child : children()) {
            const Size childSize = jewel::detail::measureWidget(*child, availableSize);
            width = std::max(width, childSize.width);
            height += childSize.height;
        }
        return Size{width, height};
    }

    void arrange(Rect finalRect) override {
        float y = finalRect.y;
        for (const Ref<Widget>& child : children()) {
            const float height = child->desiredSize().height;
            jewel::detail::arrangeWidget(*child, Rect{finalRect.x, y, finalRect.width, height});
            y += height;
        }
    }
};

struct CardList {
    explicit CardList(Dispatcher& dispatcher) : root(new Column(dispatcher)) {
        for (int index = 0; index < kCards; ++index) {
            Ref<Card> card(new Card(dispatcher, Size{1180.0f, 96.0f}));
            cards.push_back(card);
            root->add(Ref<Widget>(card));
        }
    }

    Ref<Column> root;
    std::vector<Ref<Card>> cards;
};

SceneBuildOptions options() {
    SceneBuildOptions value;
    value.viewport = kViewport;
    value.dpiScale = 1.0f;
    // 与普通窗口一样，按树累计脏区。
    value.incrementalDamage = true;
    return value;
}

} // namespace

namespace {

// 只走遍历、不产出任何东西的接收者：用来把遍历开销与解释开销分开。
class NullVisitor final : public jewel::detail::PaintVisitor {
public:
    void pushTransform(const jewel::Transform2D&) override {}

    void popTransform() override {}

    void pushClip(const jewel::Shape&, bool) override {}

    void popClip() override {}

    void pushLayer(float, float) override {}

    void popLayer() override {}

    void play(const jewel::DisplayList&) override {}
};

#if defined(_MSC_VER)
auto heap(std::size_t blockSize = 0, std::size_t* matchingBlocks = nullptr) {
    _HEAPINFO entry{};
    std::size_t blocks = 0;
    std::size_t bytes = 0;
    std::size_t matches = 0;
    int status;
    while ((status = _heapwalk(&entry)) == _HEAPOK) {
        if (entry._useflag == _USEDENTRY) {
            ++blocks;
            bytes += entry._size;
            matches += entry._size == blockSize;
        }
    }
    REQUIRE(status == _HEAPEND);
    if (matchingBlocks) {
        *matchingBlocks = matches;
    }
    return std::pair{blocks, bytes};
}
#endif

} // namespace

TEST_CASE("Measuring resident control tree storage", "[perf][scene]") {
    WARN("sizeof: Widget " << sizeof(Widget) << ", Control " << sizeof(jewel::Control)
         << ", Button " << sizeof(jewel::Button) << ", TextBlock " << sizeof(jewel::TextBlock)
         << ", TextBox " << sizeof(jewel::TextBox));
#if defined(_MSC_VER)
    // 在两次采样之间只挂载控件；元素快照和首次使用的静态资源不计入增量。
    Dispatcher dispatcher;
    jewel::detail::WidgetFactoryRegistry registry;
    registry.add<Column>(Column::typeTag(), "Column");
    jewel::detail::Reconciler reconciler(registry);
    constexpr std::size_t count = 4096;
    const auto measure = [&](const char* name, std::vector<jewel::Element> rows) {
        const auto warm = reconciler.mount(rows.front(), dispatcher);
        REQUIRE(warm);
        auto tree = jewel::detail::ElementAccess::make(
            Column::typeTag(), {}, 1, std::move(rows), nullptr);
        const auto before = heap();
        const auto root = reconciler.mount(tree, dispatcher);
        const auto after = heap();
        tree = {};
        const auto retained = heap();
        REQUIRE(root);
        REQUIRE(root->children().size() == count);
        REQUIRE(after.second > before.second);
        WARN(name << " 4096: " << after.first - before.first << " live blocks, "
             << after.second - before.second << " bytes");
        return retained;
    };
    measure("Shared Button", std::vector<jewel::Element>(count, jewel::Button("Save")));
    const auto baseline = heap();
    std::vector<jewel::Element> rows;
    rows.reserve(count);
    for (std::size_t i = 0; i < count; ++i) {
        rows.emplace_back(jewel::TextBlock(std::to_string(i)));
    }
    const auto retained = measure("Distinct TextBlock", std::move(rows));
    WARN("Distinct after declaration release: " << retained.first - baseline.first
         << " live blocks, " << retained.second - baseline.second << " bytes");
#endif
}

TEST_CASE("Building mixed control declarations without mounting", "[perf][scene]") {
    constexpr int count = 2000;
    const auto measure = [](const char* name, auto build) {
        std::vector<jewel::Element> elements;
        elements.reserve(count);
        const auto start = std::chrono::steady_clock::now();
        for (int i = 0; i < count; ++i) {
            build(elements);
        }
        const auto end = std::chrono::steady_clock::now();
        WARN(name << ": " << milliseconds(end - start) << " ms");
        REQUIRE(elements.back().isValid());
    };
    measure("TextBlock", [](auto& out) { out.emplace_back(jewel::TextBlock("Title")); });
    measure("CheckBox", [](auto& out) {
        out.emplace_back(jewel::CheckBox("Pin").checkState(jewel::CheckBox::CheckState::Checked));
    });
    measure("SearchBox", [](auto& out) { out.emplace_back(jewel::SearchBox().text("query")); });
}

TEST_CASE("Building button declarations without mounting", "[perf][scene]") {
    constexpr int count = 2000;
    std::vector<jewel::Element> elements;
    elements.reserve(count * 2);
    const auto start = std::chrono::steady_clock::now();
    for (int i = 0; i < count; ++i) {
        elements.emplace_back(jewel::Button("Save").variant("outlined"));
    }
    const auto middle = std::chrono::steady_clock::now();
    for (int i = 0; i < count; ++i) {
        elements.emplace_back(jewel::ToggleButton("Pin").checked(true));
    }
    const auto end = std::chrono::steady_clock::now();
    WARN("2000 declarations each: Button " << milliseconds(middle - start)
         << " ms, ToggleButton " << milliseconds(end - middle) << " ms");
    REQUIRE(elements.front().isValid());
    REQUIRE(elements.back().isValid());
    const auto properties = jewel::detail::ElementAccess::properties(elements.front());
    std::set<std::shared_ptr<const void>, std::owner_less<>> owners;
    for (const auto& entry : properties) {
        if (entry.value) {
            owners.insert(entry.value);
        }
    }
    WARN("Button snapshot: " << properties.size() << " entries, " << owners.size()
         << " distinct value owners");
    CHECK(owners.size() * 2 < properties.size());
}

namespace {

// 空派生类沿用原类型的工厂；只有声明采集走完整路径，挂载后的控件类型相同。
template <class T>
struct FullBuilder final : T {};

// 仅供实验：复用一次性提取的工厂和默认回调，不复制默认属性表。
jewel::Element sparseSeed(const jewel::Element& prototype) {
    using jewel::detail::ElementAccess;
    return ElementAccess::make(prototype.type(), {}, 0, {}, ElementAccess::payload(prototype),
                               {}, ElementAccess::factory(prototype));
}

// 模拟在协调前补齐默认值；只用于下方同一控件类型的非空实验快照。
jewel::Element expandDefaults(const jewel::Element& sparse, const jewel::Element& prototype) {
    using jewel::detail::ElementAccess;
    auto data = std::make_shared<jewel::detail::ElementData>(*ElementAccess::get(sparse));
    const auto defaults = ElementAccess::properties(prototype);
    const auto overrides = ElementAccess::properties(sparse);
    std::vector<jewel::PropertyEntry> changes(overrides.begin(), overrides.end());
    data->properties = ElementAccess::freezeProperties({defaults.begin(), defaults.end()}, changes);
    return ElementAccess::adopt(std::move(data));
}

} // namespace

TEST_CASE("Comparing sparse text and selection pipes with full snapshots", "[perf][scene]") {
    using jewel::detail::ElementAccess;
    const auto compare = []<class T>(const char* name) {
        using Full = FullBuilder<T>;
        const auto build = [](auto&& widget) -> jewel::Element {
            return std::move(widget) | jewel::properties::Text << "Title";
        };
        const auto full = build(Full{});
        const auto sparse = build(T{});
        const auto& table = *ElementAccess::get(sparse)->properties;
        const auto expected = ElementAccess::properties(full);
        REQUIRE(table.defaults);
        REQUIRE(table.size() == expected.size());
        CHECK(table.entries.size() < expected.size() / 2);
        for (std::size_t i = 0; i < expected.size(); ++i) {
            REQUIRE(table[i].key == expected[i].key);
            const auto& entry = expected[i];
            if (entry.key->equals(entry.value.get(), entry.value.get())) {
                CHECK(entry.key->equals(entry.value.get(), table[i].value.get()));
            }
        }
        WARN(name << " entries (full / sparse): " << expected.size() << " / " << table.entries.size());
#if defined(_MSC_VER)
        std::vector<jewel::Element> batch;
        batch.reserve(2000);
        const auto retained = [&]<class C>() {
            for (int i = 0; i < 2000; ++i) {
                batch.push_back(build(C{}));
            }
            const auto live = heap();
            batch.clear();
            return live.second - heap().second;
        };
        const auto fullBytes = retained.template operator()<Full>();
        const auto sparseBytes = retained.template operator()<T>();
        WARN(name << " retained bytes (full / sparse): " << fullBytes << " / " << sparseBytes);
#endif
    };
    compare.operator()<jewel::TextBlock>("TextBlock");
    compare.operator()<jewel::TextBox>("TextBox");
    compare.operator()<jewel::CheckBox>("CheckBox");
    compare.operator()<jewel::ToggleButton>("ToggleButton");
}

TEST_CASE("Comparing button declaration paths", "[perf][scene]") {
    using jewel::Button;
    using jewel::Element;
    using jewel::Grid;
    using jewel::TooltipService;
    Dispatcher dispatcher;
    jewel::detail::Reconciler reconciler;
    constexpr int count = 2000;
    struct Path {
        const char* name;
        std::function<Element()> build;
        std::array<double, 12> samples{};

        double median() {
            std::sort(samples.begin(), samples.end());
            const auto mid = samples.size() / 2;
            return (samples[mid - 1] + samples[mid]) / 2;
        }
    };
    const auto measure = [](auto& paths, auto batch) {
        // 每轮轮换起点，让每条路径在每个位置出现相同次数。
        for (std::size_t pass = 0; pass < paths.front().samples.size(); ++pass) {
            for (std::size_t i = 0; i < paths.size(); ++i) {
                auto& path = paths[(pass + i) % paths.size()];
                path.samples[pass] = batch(path);
            }
        }
    };
    const auto compare = [&](auto paths, auto verify) {
        std::vector<Element> elements;
        elements.reserve(count);
        const auto batch = [&](const Path& path) {
            elements.clear();
            const auto start = std::chrono::steady_clock::now();
            for (int i = 0; i < count; ++i) {
                elements.push_back(path.build());
            }
            return milliseconds(std::chrono::steady_clock::now() - start);
        };
        for (const auto& path : paths) {
            batch(path);
            WARN(path.name << " entries: "
                 << jewel::detail::ElementAccess::properties(elements.back()).size());
            const auto root = reconciler.mount(elements.back(), dispatcher);
            REQUIRE(root);
            verify(*root);
        }
        measure(paths, batch);
        for (auto& path : paths) {
            WARN(path.name << " 2000 declarations (ms): " << path.median());
#if defined(_MSC_VER)
            // 在计时之外测量，保留容器容量，不把活跃堆块误作累计分配次数。
            batch(path);
            const auto full = heap();
            elements.clear();
            const auto empty = heap();
            WARN(path.name << ": " << full.first - empty.first << " live blocks, "
                 << full.second - empty.second << " bytes");
#endif
        }
    };
    const auto setters = []() -> Element {
        return Button().text("Save").variant("outlined").minWidth(120.0f).minHeight(40.0f)
            .maxWidth(240.0f).opacity(0.75f).clipToBounds(true).zIndex(3);
    };
    const auto direct = []() -> Element {
        return Button().setProperty(Button::TextProperty, std::string("Save"))
            .setProperty(Button::VariantProperty, std::string("outlined"))
            .setProperty(Widget::MinWidthProperty, 120.0f)
            .setProperty(Widget::MinHeightProperty, 40.0f)
            .setProperty(Widget::MaxWidthProperty, 240.0f)
            .setProperty(Widget::OpacityProperty, 0.75f)
            .setProperty(Widget::ClipToBoundsProperty, true)
            .setProperty(Widget::ZIndexProperty, 3);
    };
    const auto declaration = [](auto&& start) {
        using namespace jewel::properties;
        return std::move(start) | Text << "Save" | Variant << "outlined"
            | MinWidth << 120.0f | MinHeight << 40.0f | MaxWidth << 240.0f
            | Opacity << 0.75f | ClipToBounds << true | ZIndex << 3;
    };
    const auto pipe = [&]() -> Element { return declaration(Button()); };
    const auto fullPipe = [&]() -> Element { return declaration(FullBuilder<Button>()); };
    const auto saved = [&]() -> Element {
        const auto value = declaration(Button());
        return value;
    };
    using jewel::detail::PropertyDefaults;
    const auto coldStart = std::chrono::steady_clock::now();
    const auto& shared = PropertyDefaults::seed<Button>();
    const auto cold = std::chrono::steady_clock::now() - coldStart;
    WARN("Button default seed first access (us): " << milliseconds(cold) * 1000.0);
    const auto& defaults = PropertyDefaults::forType<Button>();
    const Element& prototype = defaults.prototype;
    const Element seed = sparseSeed(prototype);
    const auto derived = [&]() -> Element {
        return declaration(prototype | jewel::as<Button>);
    };
    const auto sparse = [&]() -> Element {
        return declaration(seed | jewel::as<Button>);
    };
    const auto directSparse = [&]() -> Element {
        return declaration(PropertyDefaults::seed<Button>() | jewel::as<Button>);
    };
    REQUIRE(jewel::detail::ElementAccess::properties(shared).empty());
    REQUIRE(jewel::detail::ElementAccess::properties(directSparse()).size() == 8);
    REQUIRE(jewel::detail::ElementAccess::properties(pipe()).size() == 8);
    REQUIRE(jewel::detail::ElementAccess::properties(fullPipe()).size() ==
            jewel::detail::ElementAccess::properties(prototype).size());
    REQUIRE(jewel::detail::ElementAccess::properties(sparse()).size() == 8);
    const auto verifyButton = [](const Widget& root) {
        CHECK(root.getProperty(Button::TextProperty) == "Save");
        CHECK(root.getProperty(Button::VariantProperty) == "outlined");
        CHECK(root.minWidth() == 120.0f);
        CHECK(root.minHeight() == 40.0f);
        CHECK(root.maxWidth() == 240.0f);
        CHECK(root.opacity() == 0.75f);
        CHECK(root.clipToBounds());
        CHECK(root.zIndex() == 3);
    };
    compare(std::array{Path{"Setters", setters}, Path{"setProperty", direct},
                       Path{"Saved pipe", saved}, Path{"Derived pipe", derived}}, verifyButton);
    compare(std::array{Path{"Temporary pipe", pipe}, Path{"Full pipe", fullPipe},
                       Path{"Cached defaults", derived}, Path{"Direct sparse", directSparse}}, verifyButton);

    // 同一批对照只让 Expanded sparse 付出补齐成本。每条路径从完整声明开始。
    std::array patchPaths{Path{"Pipe", pipe}, Path{"Full pipe", fullPipe}, Path{"Cached defaults", derived},
                          Path{"Expanded sparse", [&] { return expandDefaults(sparse(), prototype); }},
                          Path{"Direct sparse", directSparse}, Path{"Saved pipe", saved}};
    measure(patchPaths, [&](const Path& path) {
        auto root = reconciler.mount(prototype, dispatcher);
        REQUIRE(root);
        const auto start = std::chrono::steady_clock::now();
        for (int j = 0; j < count; ++j) {
            reconciler.reconcile(path.build(), *root);
        }
        const auto elapsed = milliseconds(std::chrono::steady_clock::now() - start);
        verifyButton(*root);
        return elapsed;
    });
    for (auto& path : patchPaths) {
        WARN(path.name << " 2000 build + patch (ms): " << path.median());
    }

    const std::string label = "Save the current document";
    jewel::Property<std::string> source{std::string("Help")};
    const auto tip = jewel::bind(source);
    const auto mixed = [&]() -> Element {
        return Element(Button(label).setProperty(Grid::RowProperty, 1)
                           .setProperty(Grid::ColumnProperty, 2).minWidth(120.0f))
            | jewel::TooltipService::Text << tip;
    };
    const auto mixedDeclaration = [&](auto&& start) -> Element {
        using namespace jewel::properties;
        return std::move(start) | Text << label | Grid::Row << 1 | Grid::Column << 2
            | MinWidth << 120.0f | TooltipService::Text << tip;
    };
    const auto mixedPipe = [&] { return mixedDeclaration(Button()); };
    const auto mixedFull = [&] { return mixedDeclaration(FullBuilder<Button>()); };
    const auto mixedSparse = [&] {
        return mixedDeclaration(PropertyDefaults::seed<Button>() | jewel::as<Button>);
    };
    REQUIRE(jewel::detail::ElementAccess::properties(mixedSparse()).size() == 5);
    compare(std::array{Path{"Mixed derived", mixed}, Path{"Mixed pipe", mixedPipe}, Path{"Mixed full", mixedFull},
                       Path{"Mixed direct sparse", mixedSparse}},
            [&](const Widget& root) {
        CHECK(root.getProperty(Button::TextProperty) == label);
        CHECK(Grid::row(root) == 1);
        CHECK(Grid::column(root) == 2);
        CHECK(root.minWidth() == 120.0f);
        CHECK(root.getProperty(TooltipService::Text) == source.get());
        source.set(source.get() == "Help" ? "More" : "Help");
        CHECK(root.getProperty(TooltipService::Text) == source.get());
    });
}

TEST_CASE("Comparing sparse declaration semantics", "[perf][scene]") {
    using jewel::Button;
    using jewel::Element;
    using jewel::Slider;
    using jewel::detail::ElementAccess;
    namespace p = jewel::properties;
    Dispatcher dispatcher;
    jewel::detail::Reconciler reconciler;
    const Element& full = jewel::detail::PropertyDefaults::forType<Button>().prototype;
    const Element sparse = sparseSeed(full);
    const Element factoryOnly = ElementAccess::make(full.type(), {}, 0, {}, nullptr, {},
                                                     ElementAccess::factory(full));
    const auto reset = [&](const Element& base) {
        int clicks = 0;
        const Element active = base | p::Opacity << 0.25f | p::OnCommand << [&] { ++clicks; };
        auto root = reconciler.mount(active, dispatcher);
        auto* button = dynamic_cast<Button*>(root.get());
        REQUIRE(button);
        REQUIRE(button->opacity() == 0.25f);
        button->performClick();
        REQUIRE(clicks == 1);
        reconciler.reconcile(base, *button);
        button->performClick();
        return std::pair{button->opacity(), clicks};
    };
    const auto baseline = reset(full);
    const auto cached = reset(sparse);
    const auto bare = reset(factoryOnly);
    CHECK(baseline.first == 1.0f);
    CHECK(baseline.second == 1);
    CHECK(cached.second == baseline.second);
    CHECK(reset(expandDefaults(sparse, full)) == baseline);
    const auto& shared = jewel::detail::PropertyDefaults::seed<Button>();
    REQUIRE(ElementAccess::properties(shared).empty());
    CHECK(reset(shared) == baseline);
    const Element first = shared | jewel::as<Button> | jewel::Grid::Row << 3
        | p::Text << "old" | jewel::Grid::Column << 4;
    const Element next = first | jewel::as<Button> | p::Opacity << 0.5f
        | p::Text << "new" | p::Text << "final";
    const auto stored = ElementAccess::properties(next);
    REQUIRE(stored.size() == 4);
    CHECK(stored[0].key == &Button::OpacityProperty);
    CHECK(stored[1].key == &Button::TextProperty);
    CHECK(stored[2].key == &jewel::Grid::RowProperty);
    CHECK(stored[3].key == &jewel::Grid::ColumnProperty);
    auto button = reconciler.mount(first, dispatcher);
    REQUIRE(button);
    CHECK(button->getProperty(Button::TextProperty) == "old");
    reconciler.reconcile(next, *button);
    CHECK(button->getProperty(Button::TextProperty) == "final");
    CHECK(jewel::Grid::row(*button) == 3);
    reconciler.reconcile(shared, *button);
    CHECK(button->opacity() == 1.0f);
    CHECK(button->getProperty(Button::TextProperty).empty());
    CHECK_FALSE(button->hasAttached(jewel::Grid::RowProperty));
    // 输出候选方案与正式语义的差异，不把候选方案的错误结果固化为契约。
    WARN("After omission (opacity, clicks): full " << baseline.first << ", " << baseline.second
         << "; sparse " << cached.first << ", " << cached.second
         << "; factory only " << bare.first << ", " << bare.second);

    const auto range = [](const Element& base) -> Element {
        return base | jewel::as<Slider> | p::Value << 150.0f | p::Maximum << 200.0f;
    };
    const auto value = [&](const Element& declaration) {
        auto root = reconciler.mount(declaration, dispatcher);
        REQUIRE(root);
        REQUIRE(root->getProperty(Slider::MaximumProperty) == 200.0f);
        return root->getProperty(Slider::ValueProperty);
    };
    const auto& metadata = jewel::detail::PropertyDefaults::forType<Slider>();
    const Element& slider = metadata.prototype;
    const auto keys = ElementAccess::properties(slider);
    const auto maximum = metadata.positions.find(keys, &Slider::MaximumProperty);
    REQUIRE(maximum != 0);
    CHECK(maximum < metadata.positions.find(keys, &Slider::ValueProperty));
    const auto expected = value(range(slider));
    const Element outOfOrder = range(sparseSeed(slider));
    const auto actual = value(outOfOrder);
    CHECK(expected == 150.0f);
    CHECK(value(expandDefaults(outOfOrder, slider)) == expected);
    CHECK(value(range(jewel::detail::PropertyDefaults::seed<Slider>())) == expected);
    WARN("Value before Maximum: full " << expected << "; sparse " << actual);
}

namespace {

constexpr std::size_t kSettingsRows = 128;

struct Setting {
    jewel::Property<std::string> label{std::string("Volume")};
    jewel::Property<float> volume{40.0f};
    jewel::Property<bool> pinned{false};
};

using Settings = std::array<Setting, kSettingsRows + 1>;

template <template <class> class Builder>
jewel::Element settingsList(Settings& model, bool reversed) {
    namespace p = jewel::properties;
    jewel::Elements rows;
    rows.reserve(kSettingsRows);
    for (std::size_t i = 0; i < kSettingsRows; ++i) {
        const auto id = reversed ? kSettingsRows - i : i;
        auto& item = model[id];
        rows.push_back(jewel::Row() | p::Key << std::to_string(id) | p::Spacing << 8.0f
            | p::Children << jewel::Elements{
                Builder<jewel::TextBlock>() | p::Text << jewel::bind(item.label) | p::MinWidth << 100.0f,
                Builder<jewel::TextBox>() | p::Text << std::to_string(id) | p::MinWidth << 140.0f,
                Builder<jewel::Slider>() | p::Value << jewel::bindTwoWay(item.volume) | p::MinWidth << 160.0f,
                Builder<jewel::CheckBox>() | p::Text << "Notify" | p::IsThreeState << false,
                Builder<jewel::ToggleButton>() | p::Text << "Pin" | p::IsChecked << jewel::bindTwoWay(item.pinned),
                Builder<jewel::Button>() | p::Text << "Reset" | p::OnCommand << [&item] { item.volume.set(40.0f); },
            });
    }
    return jewel::Column() | p::Spacing << 4.0f | p::Children << std::move(rows);
}

template <class T>
using OrdinaryBuilder = T;

struct SettingsSample {
    double initial;
    double edited;
    double stable;
    double bound;
    double reordered;
    std::size_t mountedBytes;
    std::size_t layoutBytes;
    std::size_t composedBytes;
    std::size_t sceneItems;
    float rowHeight;
};

template <template <class> class Builder>
SettingsSample measureSettings(Dispatcher& dispatcher, bool sampleHeap) {
    using Clock = std::chrono::steady_clock;
    jewel::detail::Reconciler reconciler;
    Settings model;
    SceneComposer composer;
    auto view = options();
    view.viewport = Size{1024.0f, 720.0f};
    const auto layout = [&](Widget& root) {
        jewel::detail::measureWidget(root, view.viewport);
        jewel::detail::arrangeWidget(root, Rect{0, 0, view.viewport.width, view.viewport.height});
    };
    const auto compose = [&](Widget& root) {
        layout(root);
        return composer.build(root, view).items.size();
    };
    SettingsSample sample{};
#if defined(_MSC_VER)
    const auto before = sampleHeap ? heap().second : 0;
#else
    (void)sampleHeap;
#endif
    const auto start = Clock::now();
    auto root = reconciler.mount(settingsList<Builder>(model, false), dispatcher);
#if defined(_MSC_VER)
    if (sampleHeap) {
        const auto after = heap().second;
        REQUIRE(after > before);
        sample.mountedBytes = after - before;
    }
#endif
    if (!root) {
        FAIL("settings list failed to mount");
    }
    layout(*root);
#if defined(_MSC_VER)
    if (sampleHeap) {
        const auto after = heap().second;
        REQUIRE(after > before);
        sample.layoutBytes = after - before;
    }
#endif
    sample.sceneItems = composer.build(*root, view).items.size();
    sample.initial = milliseconds(Clock::now() - start);
#if defined(_MSC_VER)
    if (sampleHeap) {
        const auto after = heap().second;
        REQUIRE(after > before);
        sample.composedBytes = after - before;
    }
#endif
    REQUIRE(root->children().size() == kSettingsRows);
    REQUIRE(reconciler.stats().mounted == 1 + 7 * kSettingsRows);
    REQUIRE(sample.sceneItems > 0);

    const auto retained = root->children()[1];
    sample.rowHeight = retained->layoutBounds().height;
    REQUIRE(sample.rowHeight > 0);
    const float initialY = retained->layoutBounds().y;
    REQUIRE(retained->children().size() == 6);
    auto* edit = dynamic_cast<jewel::TextBox*>(retained->children()[1].get());
    REQUIRE(edit);
    edit->text("local edit");
    const auto update = [&](bool reversed) {
        const auto begin = Clock::now();
        const auto stats = reconciler.reconcile(settingsList<Builder>(model, reversed), *root);
        const auto drawn = compose(*root);
        const auto elapsed = milliseconds(Clock::now() - begin);
        REQUIRE(drawn > 0);
        CHECK(stats.reused == 7 * (kSettingsRows - (reversed ? 1 : 0)));
        CHECK(stats.mounted == (reversed ? 7 : 0));
        CHECK(stats.unmounted == (reversed ? 1 : 0));
        CHECK(stats.moved == (reversed ? kSettingsRows - 2 : 0));
        REQUIRE(root->children()[reversed ? kSettingsRows - 1 : 1] == retained);
        REQUIRE(retained->children()[1].get() == edit);
        CHECK(edit->text() == "local edit");
        return elapsed;
    };
    sample.edited = update(false);
    constexpr int repeats = 4;
    for (int i = 0; i < repeats; ++i) {
        sample.stable += update(false);
    }
    sample.stable /= repeats;
    for (int i = 0; i < repeats; ++i) {
        const auto begin = Clock::now();
        model[1].volume.set(50.0f + i);
        const auto drawn = compose(*root);
        sample.bound += milliseconds(Clock::now() - begin);
        REQUIRE(drawn > 0);
        CHECK(retained->children()[2]->getProperty(jewel::Slider::ValueProperty) == 50.0f + i);
    }
    sample.bound /= repeats;
    sample.reordered = update(true);
    CHECK(retained->layoutBounds().y > initialY);
    const auto children = retained->children();
    auto* pin = dynamic_cast<jewel::ToggleButton*>(children[4].get());
    auto* reset = dynamic_cast<jewel::Button*>(children[5].get());
    REQUIRE(pin);
    REQUIRE(reset);
    model[1].label.set("Output");
    model[1].volume.set(75.0f);
    CHECK(children[0]->getProperty(jewel::TextBlock::TextProperty) == "Output");
    CHECK(children[2]->getProperty(jewel::Slider::ValueProperty) == 75.0f);
    pin->performClick();
    CHECK(model[1].pinned.get());
    CHECK_FALSE(model[kSettingsRows].pinned.get());
    reset->performClick();
    CHECK(model[1].volume.get() == 40.0f);
    CHECK(children[2]->getProperty(jewel::Slider::ValueProperty) == 40.0f);
    return sample;
}

} // namespace

TEST_CASE("Comparing mounted settings lists through layout and scene composition", "[perf][scene]") {
    Dispatcher dispatcher;
    measureSettings<FullBuilder>(dispatcher, false);
    measureSettings<OrdinaryBuilder>(dispatcher, false);
#if defined(_MSC_VER)
    // 堆遍历会影响缓存与计时，内存采样使用单独的预热后运行。
    const auto fullHeap = measureSettings<FullBuilder>(dispatcher, true);
    const auto sparseHeap = measureSettings<OrdinaryBuilder>(dispatcher, true);
    WARN("Mounted settings bytes (full / sparse): " << fullHeap.mountedBytes << " / " << sparseHeap.mountedBytes);
    WARN("Layout settings bytes (full / sparse): " << fullHeap.layoutBytes << " / " << sparseHeap.layoutBytes);
    WARN("Composed settings bytes (full / sparse): " << fullHeap.composedBytes << " / " << sparseHeap.composedBytes);
#endif
    std::array<SettingsSample, 8> full{}, sparse{};
    for (std::size_t pass = 0; pass < full.size(); ++pass) {
        if (pass % 2 == 0) {
            full[pass] = measureSettings<FullBuilder>(dispatcher, false);
            sparse[pass] = measureSettings<OrdinaryBuilder>(dispatcher, false);
        } else {
            sparse[pass] = measureSettings<OrdinaryBuilder>(dispatcher, false);
            full[pass] = measureSettings<FullBuilder>(dispatcher, false);
        }
        CHECK(full[pass].rowHeight == sparse[pass].rowHeight);
        CHECK(full[pass].sceneItems == sparse[pass].sceneItems);
    }
    const auto report = [&](const char* name, double SettingsSample::*field) {
        const auto median = [field](auto& samples) {
            std::ranges::sort(samples, {}, field);
            const auto mid = samples.size() / 2;
            return (samples[mid - 1].*field + samples[mid].*field) / 2;
        };
        WARN(name << " settings ms (full / sparse): " << median(full) << " / " << median(sparse));
    };
    report("Initial", &SettingsSample::initial);
    report("Edited", &SettingsSample::edited);
    report("Stable", &SettingsSample::stable);
    report("Bound", &SettingsSample::bound);
    report("Reordered", &SettingsSample::reordered);
}

TEST_CASE("Measuring offscreen settings rows before and after clipping", "[perf][scene]") {
    using Clock = std::chrono::steady_clock;
    enum class Mode { Original, RootClip, RowClip, SkipOutside };
    struct Sample {
        std::size_t outside = 0;
        std::size_t outsideCommands = 0;
        std::size_t items = 0;
        std::size_t glyphs = 0;
        std::size_t clipped = 0;
        std::int64_t retained = 0;
        double first = 0;
        double stable = 0;
    };
    Dispatcher dispatcher;
    auto view = options();
    view.viewport = Size{1024.0f, 720.0f};
    const Rect viewport{0, 0, view.viewport.width, view.viewport.height};
    const auto probe = [&](Mode mode, bool sampleHeap, jewel::render::SceneSnapshot* capture = nullptr) {
        Settings model;
        jewel::detail::Reconciler reconciler;
        SceneComposer composer;
        auto root = reconciler.mount(settingsList<OrdinaryBuilder>(model, false), dispatcher);
        REQUIRE(root);
        jewel::detail::measureWidget(*root, view.viewport);
        jewel::detail::arrangeWidget(*root, viewport);
        REQUIRE(root->children().size() == kSettingsRows);
        REQUIRE(std::ranges::none_of(root->children(), [](const auto& row) {
            return row->layoutBounds().isEmpty();
        }));
        Sample result;
        if (mode != Mode::Original) {
            root->clipToBounds(true);
        }
        for (const auto& row : root->children()) {
            if (mode == Mode::RowClip || mode == Mode::SkipOutside) {
                row->clipToBounds(true);
            }
            if (row->layoutBounds().intersected(viewport).isEmpty()) {
                ++result.outside;
                // 仅模拟已知行裁剪为空时的跳过；保留挂载、布局和部分可见行。
                if (mode == Mode::SkipOutside) {
                    row->opacity(0.0f);
                }
            }
        }
        REQUIRE(result.outside > 0);
        REQUIRE(result.outside < kSettingsRows);
#if defined(_MSC_VER)
        const auto before = sampleHeap ? static_cast<std::int64_t>(heap().second) : 0;
#else
        (void)sampleHeap;
#endif
        const auto start = Clock::now();
        {
            auto scene = composer.build(*root, view);
            result.items = scene.items.size();
            if (capture) {
                *capture = std::move(scene);
            }
        }
        result.first = milliseconds(Clock::now() - start);
#if defined(_MSC_VER)
        if (sampleHeap) {
            result.retained = static_cast<std::int64_t>(heap().second) - before;
        }
#endif
        result.glyphs = composer.stats().glyphs;
        result.clipped = composer.stats().clippedOut;
        for (const auto& row : root->children()) {
            if (row->layoutBounds().intersected(viewport).isEmpty()) {
                for (const auto& child : row->children()) {
                    result.outsideCommands += child->ownDisplayList().size();
                }
            }
        }
        REQUIRE(result.items > 0);
        REQUIRE(result.glyphs > 0);
        CHECK(composer.build(*root, view).items.size() == result.items);
        const auto steady = Clock::now();
        std::size_t items = 0;
        for (int i = 0; i < 4; ++i) {
            items += composer.build(*root, view).items.size();
        }
        result.stable = milliseconds(Clock::now() - steady) / 4;
        CHECK(items == 4 * result.items);
        if (capture && mode == Mode::Original) {
            const auto current = composer.build(*root, view);
            // 扣除快照和 frozenBlock 返回的临时引用，统计仍有其他持有者的块。
            const auto sharedItems = [](const auto& list) {
                std::size_t count = 0;
                for (std::size_t i = 0; i < list.frozenBlockCount(); ++i) {
                    const auto block = list.frozenBlock(i);
                    if (block.use_count() > 2) {
                        count += block->size();
                    }
                }
                return count;
            };
            std::size_t distinct = 0;
            REQUIRE(capture->items.size() == current.items.size());
            for (std::size_t i = 0; i < current.items.size(); ++i) {
                if (&capture->items[i] != &current.items[i]) {
                    ++distinct;
                }
            }
            WARN("Original distinct shape addresses=" << distinct << " firstShared="
                 << sharedItems(capture->items) << " stableShared=" << sharedItems(current.items));
            jewel::render::SceneFlattenCache cache;
            jewel::render::BuiltScene output;
            cache.build(current, output);
            const auto flattenStart = Clock::now();
            for (int i = 0; i < 8; ++i) {
                cache.build(current, output);
            }
            const auto cachedMs = milliseconds(Clock::now() - flattenStart) / 8;
            const auto directStart = Clock::now();
            for (int i = 0; i < 8; ++i) {
                output = jewel::render::buildScene(current);
            }
            const auto directMs = milliseconds(Clock::now() - directStart) / 8;
            WARN("Settings flatten blocks=" << current.items.frozenBlockCount() << " reused="
                 << cache.reusedBlocks() << " rebuilt=" << cache.rebuiltBlocks()
                 << " cachedMs=" << cachedMs << " directMs=" << directMs);
        }
        return result;
    };
    constexpr std::array modes{Mode::Original, Mode::RootClip, Mode::RowClip, Mode::SkipOutside};
    constexpr std::array names{"original", "root", "rows", "skip"};
    {
        jewel::render::SceneSnapshot original, clipped, skipped;
        probe(Mode::Original, false, &original);
        probe(Mode::RootClip, false);
        probe(Mode::RowClip, false, &clipped);
        probe(Mode::SkipOutside, false, &skipped);
        REQUIRE(clipped.items.size() == skipped.items.size());
        REQUIRE(clipped.glyphs.size() == skipped.glyphs.size());
        CHECK(clipped.glyphPositions == skipped.glyphPositions);
        for (std::size_t i = 0; i < clipped.items.size(); ++i) {
            CHECK(clipped.items[i].transform == skipped.items[i].transform);
            CHECK(clipped.items[i].clip == skipped.items[i].clip);
            CHECK(clipped.items[i].paint == skipped.items[i].paint);
        }
        for (std::size_t i = 0; i < clipped.glyphs.size(); ++i) {
            const auto& a = clipped.glyphs[i];
            const auto& b = skipped.glyphs[i];
            CHECK(a.clip == b.clip);
            REQUIRE(a.glyphs.size() == b.glyphs.size());
            for (std::size_t j = 0; j < a.glyphs.size(); ++j) {
                CHECK(a.glyphs[j].transform == b.glyphs[j].transform);
                CHECK(a.glyphs[j].uv == b.glyphs[j].uv);
            }
        }
    }
    std::array<Sample, modes.size()> samples{};
    std::array<std::array<double, 8>, modes.size()> first{}, stable{};
    for (std::size_t i = 0; i < modes.size(); ++i) {
        samples[i] = probe(modes[i], true);
    }
    for (std::size_t pass = 0; pass < first.front().size(); ++pass) {
        for (std::size_t step = 0; step < modes.size(); ++step) {
            const auto i = (step + pass) % modes.size();
            const auto timed = probe(modes[i], false);
            first[i][pass] = timed.first;
            stable[i][pass] = timed.stable;
        }
    }
    const auto median = [](auto values) {
        std::ranges::sort(values);
        const auto mid = values.size() / 2;
        return (values[mid - 1] + values[mid]) / 2;
    };
    for (std::size_t i = 0; i < modes.size(); ++i) {
        const auto& s = samples[i];
        CHECK(s.outside == samples.front().outside);
        WARN("Viewport " << names[i] << " outside=" << s.outside << " outsideCommands=" << s.outsideCommands
             << " items=" << s.items << " glyphs=" << s.glyphs << " clipped=" << s.clipped
             << " bytes=" << s.retained << " firstMs=" << median(first[i]) << " stableMs=" << median(stable[i]));
    }
    CHECK(samples[2].items == samples[3].items);
    CHECK(samples[2].glyphs == samples[3].glyphs);
    CHECK(samples[2].outsideCommands == 0);
    CHECK(samples[3].outsideCommands == 0);
}

#if defined(_MSC_VER)
TEST_CASE("Attributing retained settings scene memory by lifetime", "[perf][scene]") {
    Dispatcher dispatcher;
    measureSettings<OrdinaryBuilder>(dispatcher, false);
    auto view = options();
    view.viewport = Size{1024.0f, 720.0f};
    const auto bytes = [] { return static_cast<std::int64_t>(heap().second); };
    const auto probe = [&](std::uint32_t side, int frames, bool prefill) {
        // 大向量的实际分配含对齐开销，按相同的像素容器实测，不能直接用边长平方查堆块。
        const auto pageAllocation = [side, &bytes] {
            const auto before = bytes();
            std::vector<std::uint8_t> pixels(static_cast<std::size_t>(side) * side);
            const auto allocated = bytes() - before;
            REQUIRE(allocated >= static_cast<std::int64_t>(pixels.size()));
            return static_cast<std::size_t>(allocated);
        }();
        Settings model;
        jewel::detail::Reconciler reconciler;
        auto root = reconciler.mount(settingsList<OrdinaryBuilder>(model, false), dispatcher);
        REQUIRE(root);
        jewel::detail::measureWidget(*root, view.viewport);
        jewel::detail::arrangeWidget(*root, Rect{0, 0, view.viewport.width, view.viewport.height});

        // 单独录制控件的本地显示列表，不解释绘制指令，也不填充图集。
        const auto layout = bytes();
        NullVisitor visitor;
        jewel::detail::WidgetAccess::visitPaint(*root, visitor);
        const auto recorded = bytes();
        auto glyphs = std::make_unique<jewel::detail::GlyphCache>(side);
        const auto emptyCache = bytes();
        if (prefill) {
            SceneComposer warm(*glyphs);
            const auto initial = warm.build(*root, view);
            REQUIRE_FALSE(initial.atlasPages.empty());
        }
        const auto readyCache = bytes();
        auto composer = std::make_unique<SceneComposer>(*glyphs);
        const auto sample = [&](std::size_t& blocks) {
            return static_cast<std::int64_t>(heap(pageAllocation, &blocks).second);
        };
        std::size_t beforeBlocks = 0;
        const auto emptyComposer = sample(beforeBlocks);
        const auto frame = [&](std::size_t& itemCount) {
            const auto scene = composer->build(*root, view);
            itemCount = scene.items.size();
            REQUIRE(itemCount > 0);
            REQUIRE_FALSE(scene.atlasPages.empty());
            for (const auto& snapshot : scene.atlasPages) {
                const auto* page = glyphs->atlas().page(snapshot.id);
                REQUIRE(page);
                REQUIRE(snapshot.pixels);
                CHECK(snapshot.version == page->version);
                CHECK(snapshot.pixels == page->immutable);
            }
            return bytes();
        };
        std::size_t items = 0;
        const auto live = frame(items);
        const auto first = bytes();
        const auto entries = glyphs->entryCount();
        const auto pages = glyphs->pageCount();
        std::size_t pixels = 0;
        for (const auto& page : glyphs->atlas().pages()) {
            REQUIRE(page.immutable);
            pixels += page.pixels.size() + page.immutable->size();
        }
        for (int i = 1; i < frames; ++i) {
            std::size_t next = 0;
            frame(next);
            CHECK(next == items);
            CHECK(glyphs->entryCount() == entries);
            CHECK(glyphs->pageCount() == pages);
        }
        std::size_t liveBlocks = 0;
        const auto retained = sample(liveBlocks);
        composer.reset();
        std::size_t cacheBlocks = 0;
        const auto cacheOnly = sample(cacheBlocks);
        glyphs.reset();
        const auto treeOnly = bytes();
        // 扣除空对象本身；结果也包含该对象最后释放的共享资源。
        const auto composerBytes = retained - cacheOnly - (emptyComposer - readyCache);
        const auto glyphBytes = cacheOnly - treeOnly - (emptyCache - recorded);
        WARN("Settings attribution side=" << side << " frames=" << frames << " prefill=" << prefill
             << " recorded=" << recorded - layout << " snapshot=" << live - first
             << " retained=" << retained - emptyComposer + (readyCache - emptyCache)
             << " composer=" << composerBytes << " glyphs=" << glyphBytes
             << " residual=" << treeOnly - recorded << " pages=" << pages
             << " entries=" << entries << " currentPixels=" << pixels
             << " allocation=" << pageAllocation
             << " pageBlocks(before/live/cache)=" << beforeBlocks << "/" << liveBlocks << "/" << cacheBlocks);
    };
    for (const auto side : {1024u, 512u}) {
        probe(side, 1, false);
        probe(side, 2, false);
        probe(side, 4, false);
        probe(side, 1, true);
    }
}
#endif

TEST_CASE("Reconciling wide sibling lists", "[perf][scene]") {
    using jewel::detail::ElementAccess;
    Dispatcher dispatcher;
    jewel::detail::WidgetFactoryRegistry registry;
    registry.add<Column>(Column::typeTag(), "Column");
    jewel::detail::Reconciler reconciler(registry);
    constexpr std::size_t count = 1000;
    const auto tree = [](bool keyed, bool reversed) {
        std::vector<jewel::Element> rows;
        rows.reserve(count);
        for (std::size_t i = 0; i < count; ++i) {
            auto key = keyed ? std::to_string(reversed ? count - i - 1 : i) : std::string{};
            rows.push_back(ElementAccess::make(Column::typeTag(), std::move(key), 1, {}, nullptr));
        }
        return ElementAccess::make(Column::typeTag(), {}, 1, std::move(rows), nullptr);
    };
    const auto measure = [&](const char* name, bool keyed, bool reversed) {
        const auto first = tree(keyed, false);
        const auto second = tree(keyed, reversed);
        auto root = reconciler.mount(first, dispatcher);
        REQUIRE(root);
        const auto start = std::chrono::steady_clock::now();
        for (int pass = 0; pass < 100; ++pass) {
            reconciler.reconcile(pass % 2 == 0 ? second : first, *root);
        }
        const auto end = std::chrono::steady_clock::now();
        WARN(name << ": " << milliseconds(end - start) << " ms");
        CHECK(reconciler.stats().reused == count);
        CHECK(reconciler.stats().moved == (reversed ? count - 1 : 0));
    };
    measure("Unkeyed", false, false);
    measure("Keyed", true, false);
    measure("Reversed", true, true);
}

TEST_CASE("Reconciling stable control property tables", "[perf][scene]") {
    Dispatcher dispatcher;
    jewel::detail::Reconciler reconciler;
    const auto measure = [&](const jewel::Element& first, const jewel::Element& second) {
        auto root = reconciler.mount(first, dispatcher);
        REQUIRE(root);
        std::array<double, 7> samples{};
        for (auto& sample : samples) {
            const auto start = std::chrono::steady_clock::now();
            for (int i = 0; i < 10000; ++i) {
                reconciler.reconcile(i % 2 == 0 ? second : first, *root);
            }
            sample = milliseconds(std::chrono::steady_clock::now() - start);
        }
        std::sort(samples.begin(), samples.end());
        return samples[samples.size() / 2];
    };
    const double button = measure(jewel::Button("Save"), jewel::Button("Save"));
    const double text = measure(jewel::TextBlock("One"), jewel::TextBlock("Two"));
    const double input = measure(jewel::TextBox(), jewel::TextBox());
    WARN("10000 patches (ms): Button " << button << ", TextBlock " << text << ", TextBox " << input);
    const jewel::Element shared = jewel::Button("Save");
    WARN("10000 shared Button patches (ms): " << measure(shared, shared));
    jewel::Property<std::string> source{std::string("Save")};
    const jewel::Element bound = shared | jewel::as<jewel::Button> | jewel::properties::Text << jewel::bind(source);
    WARN("10000 bound Button patches (ms): " << measure(bound, bound));
}

TEST_CASE("Walking the tree without interpreting it stays cheap", "[perf][scene]") {
    Dispatcher dispatcher;
    CardList tree(dispatcher);
    jewel::detail::measureWidget(*tree.root, kViewport);
    jewel::detail::arrangeWidget(*tree.root, Rect{0.0f, 0.0f, kViewport.width, kViewport.height});

    double best = 1e9;
    for (int pass = 0; pass < kPasses; ++pass) {
        NullVisitor visitor;
        const auto start = std::chrono::steady_clock::now();
        jewel::detail::WidgetAccess::visitPaint(*tree.root, visitor);
        const auto end = std::chrono::steady_clock::now();
        best = std::min(best, milliseconds(end - start));
    }
    WARN("traversal only: " << best << " ms");
#if defined(NDEBUG)
    // 实测 0.010 ms。遍历本身不是瓶颈，逐条解释与条目复制才是。
    CHECK(best < 0.2);
#endif
}

TEST_CASE("Rebuilding a scene after one control repaints stays cheap", "[perf][scene]") {
    Dispatcher dispatcher;
    CardList tree(dispatcher);
    jewel::detail::measureWidget(*tree.root, kViewport);
    jewel::detail::arrangeWidget(*tree.root, Rect{0.0f, 0.0f, kViewport.width, kViewport.height});

    SceneComposer composer;
    const jewel::render::SceneSnapshot warm = composer.build(*tree.root, options());
    REQUIRE(warm.items.size() >= static_cast<std::size_t>(kCards) * 2u);

    Card& animated = *tree.cards[10];
    const Rect viewport{0.0f, 0.0f, kViewport.width, kViewport.height};
    Rect damage{};
    const auto start = std::chrono::steady_clock::now();
    for (int pass = 0; pass < kPasses; ++pass) {
        animated.invalidatePaint();
        const jewel::render::SceneSnapshot scene = composer.build(*tree.root, options());
        damage = scene.damage.entireTarget ? viewport : scene.damage.bounds.intersected(viewport);
        REQUIRE(scene.items.size() == warm.items.size());
    }
    const auto end = std::chrono::steady_clock::now();

    const double each = milliseconds(end - start) / kPasses;
    WARN("scene rebuild after one repaint: " << each << " ms for " << kCards
         << " cards; visible damage: " << damage.width << " x " << damage.height);
    CHECK(damage == (Rect{0.0f, 960.0f, 1180.0f, 96.0f}));
#if defined(NDEBUG)
    // 实测 0.036–0.052 ms。演进：1.22 ms（整树压平 + 记录器逐条增长）→ 0.45–0.65 ms
    // （一次预留到量）→ 0.21–0.27 ms（按子树缓存片段）→ 现在（片段以不可变块共享，
    // 拼接只剩指针复制）。
    CHECK(each < 0.2);
#endif
}

TEST_CASE("Flattening stays proportional to the item count", "[perf][scene]") {
    // 增量重绘让"只有一小块变了"不再整帧上屏，剩下的每帧固定成本主要压在
    // `buildScene()`：把条目压平成实例与批次。这里量它的斜率——每千条目的耗时
    // 应当基本不变，否则大内容（表格、长列表）会先在这里撞墙。
    const auto measure = [](std::size_t count) {
        jewel::render::SceneSnapshot scene;
        scene.viewport = kViewport;
        scene.dpiScale = 1.0f;
        for (std::size_t index = 0; index < count; ++index) {
            jewel::render::ShapeItem entry;
            // 栅格必须落在视口内：视口外的条目会在压平时被裁掉，量不到恒定成本。
            entry.shape = jewel::rectShape(
                Rect{static_cast<float>(index % 200) * 19.0f,
                     static_cast<float>((index / 200) % 100) * 21.0f, 16.0f, 16.0f},
                CornerRadii::uniform(4.0f));
            entry.brush = SolidBrush{Color::fromHex(0xFF6750A4)};
            scene.items.push_back(entry);
        }
        double best = 1e9;
        for (int pass = 0; pass < kPasses; ++pass) {
            const auto start = std::chrono::steady_clock::now();
            const jewel::render::BuiltScene built = jewel::render::buildScene(scene);
            const auto end = std::chrono::steady_clock::now();
            REQUIRE(built.instances.size() == count);
            best = std::min(best, milliseconds(end - start));
        }
        return best;
    };

    const double small = measure(500);
    const double large = measure(8000);
    WARN("flatten: " << small * 1000.0 / 500.0 << " us per 1000 items (500 items: "
                     << small << " ms), " << large * 1000.0 / 8000.0
                     << " us per 1000 items (8000 items: " << large << " ms)");
#if defined(NDEBUG)
    // 实测约 40–60 µs / 1000 条目：线性、且 8000 条目仍在一帧预算内。
    CHECK(large * 1000.0 / 8000.0 < 200.0);
#endif
}

TEST_CASE("Reusing flattened blocks beats re-flattening them", "[perf][scene]") {
    // 大内容页面的稳态帧只改一个子树：其余条目跨帧共享同一批不可变块。这里量
    // 缓存把这些块整块搬过去（实例一次拷贝 + 批次下标平移）与逐条目重压的差距。
    jewel::render::SceneSnapshot scene;
    scene.viewport = kViewport;
    scene.dpiScale = 1.0f;
    constexpr std::size_t kBlocks = 8;
    constexpr std::size_t kPerBlock = 1000;
    for (std::size_t block = 0; block < kBlocks; ++block) {
        auto items = std::make_shared<std::vector<jewel::render::ShapeItem>>();
        items->reserve(kPerBlock);
        for (std::size_t index = 0; index < kPerBlock; ++index) {
            jewel::render::ShapeItem entry;
            const std::size_t ordinal = block * kPerBlock + index;
            entry.shape = jewel::rectShape(
                Rect{static_cast<float>(ordinal % 200) * 19.0f,
                     static_cast<float>((ordinal / 200) % 100) * 21.0f, 16.0f, 16.0f},
                CornerRadii::uniform(4.0f));
            entry.brush = SolidBrush{Color::fromHex(0xFF6750A4)};
            items->push_back(std::move(entry));
        }
        scene.items.appendBlock(std::move(items));
    }
    REQUIRE(scene.items.size() == kBlocks * kPerBlock);

    // 逐条目全量压平。
    double full = 1e9;
    for (int pass = 0; pass < kPasses; ++pass) {
        const auto start = std::chrono::steady_clock::now();
        const jewel::render::BuiltScene built = jewel::render::buildScene(scene);
        const auto end = std::chrono::steady_clock::now();
        REQUIRE(built.instances.size() == kBlocks * kPerBlock);
        full = std::min(full, milliseconds(end - start));
    }

    // 块级复用：第一遍填缓存，之后每遍只拼接。
    jewel::render::SceneFlattenCache cache;
    jewel::render::BuiltScene cached;
    cache.build(scene, cached);
    double reused = 1e9;
    for (int pass = 0; pass < kPasses; ++pass) {
        const auto start = std::chrono::steady_clock::now();
        cache.build(scene, cached);
        const auto end = std::chrono::steady_clock::now();
        REQUIRE(cached.instances.size() == kBlocks * kPerBlock);
        reused = std::min(reused, milliseconds(end - start));
    }
    REQUIRE(cache.reusedBlocks() == kBlocks);

    WARN("flatten " << kBlocks * kPerBlock << " items: full " << full << " ms, reused "
                    << reused << " ms (" << full / reused << "x)");
#if defined(NDEBUG)
    // 实测 8 万条目：全量约 36 ms，复用约 2 ms（十几倍）；门槛留足余量。
    CHECK(reused < full * 0.5);
#endif
}

TEST_CASE("Flattening a scene into GPU instances stays cheap", "[perf][scene]") {
    Dispatcher dispatcher;
    CardList tree(dispatcher);
    jewel::detail::measureWidget(*tree.root, kViewport);
    jewel::detail::arrangeWidget(*tree.root, Rect{0.0f, 0.0f, kViewport.width, kViewport.height});

    SceneComposer composer;
    const jewel::render::SceneSnapshot scene = composer.build(*tree.root, options());
    REQUIRE_FALSE(scene.items.empty());

    std::size_t drawCalls = 0;
    const auto start = std::chrono::steady_clock::now();
    for (int pass = 0; pass < kPasses; ++pass) {
        const jewel::render::BuiltScene built = jewel::render::buildScene(scene);
        REQUIRE_FALSE(built.instances.empty());
        drawCalls = built.batches.size();
    }
    const auto end = std::chrono::steady_clock::now();

    const double each = milliseconds(end - start) / kPasses;
    WARN("flatten to instances: " << each << " ms for " << scene.items.size() << " items, "
                                  << drawCalls << " draw calls");
#if defined(NDEBUG)
    CHECK(each < 1.0);
#endif
}
