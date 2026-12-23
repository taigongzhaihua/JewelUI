// 与图库共用页面目录，逐页验证挂载与布局，并对按钮页做离屏渲染检查。

#include <jewel/graphics/image_brush.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/graphics/svg_document.hpp>
#include <jewel/style/color_role.hpp>
#include <jewel/style/theme.hpp>
#include <jewel/ui/controls/border.hpp>
#include <jewel/ui/controls/expander.hpp>
#include <jewel/ui/controls/icon_button.hpp>
#include <jewel/ui/controls/image.hpp>
#include <jewel/ui/controls/scroll_viewer.hpp>
#include <jewel/ui/controls/stack.hpp>
#include <jewel/ui/controls/text_block.hpp>
#include <jewel/ui/controls/text_box.hpp>
#include <jewel/ui/controls/vector_image.hpp>
#include <jewel/ui/element.hpp>
#include <jewel/ui/widget.hpp>

#include <catch_amalgamated.hpp>

#include "catalog.hpp"
#include "pages/home_page.hpp"
#include "support/golden_fixture.hpp"
#include "ui/reconciler.hpp"
#include "ui/scene_builder.hpp"

#include <cmath>
#include <cstdint>
#include <span>
#include <vector>

using jewel::Border;
using jewel::Brush;
using jewel::Color;
using jewel::Dispatcher;
using jewel::Element;
using jewel::ImageBrush;
using jewel::Ref;
using jewel::Stretch;
using jewel::TileMode;
using jewel::Widget;
using jewel::detail::Reconciler;
using jewel::detail::SceneBuildOptions;
using jewel::detail::SceneComposer;

namespace {

// 表面上的页面：窗口会绘制背景底色，离屏目标不会。
constexpr std::uint32_t kSize = 700;

bool hasPreview(const Widget& root) {
    if (!root.isVisible()) {
        return false;
    }
    if (dynamic_cast<const jewel::Card*>(&root) && !root.children().empty()) {
        const auto bounds = root.children().front()->layoutBounds();
        return bounds.width > 0 && bounds.height > 0;
    }
    for (const auto& child : root.children()) {
        if (hasPreview(*child)) {
            return true;
        }
    }
    return false;
}

template <class T>
T* findDescendant(Widget& root) {
    for (const auto& child : root.children()) {
        if (auto* match = dynamic_cast<T*>(child.get()); match != nullptr) {
            return match;
        }
        if (T* nested = findDescendant<T>(*child); nested != nullptr) {
            return nested;
        }
    }
    return nullptr;
}

template <class T>
void collectDescendants(Widget& root, std::vector<T*>& out) {
    for (const auto& child : root.children()) {
        if (auto* match = dynamic_cast<T*>(child.get()); match != nullptr) {
            out.push_back(match);
        }
        collectDescendants(*child, out);
    }
}

} // namespace

TEST_CASE("Gallery labels center vertically in a taller row", "[golden][ui]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    jewel::Property<std::string> value{std::string("42")};
    auto row = reconciler.mount(jewel::Row().children({
        gallery::text("音量", gallery::Scale::BodyMedium),
        gallery::text(jewel::bind(value)),
    }), dispatcher);
    REQUIRE(row);
    jewel::detail::measureWidget(*row, jewel::Size{240.0f, 64.0f});
    jewel::detail::arrangeWidget(*row, jewel::Rect{0, 0, 240.0f, 64.0f});
    REQUIRE(row->children().size() == 2);
    for (const auto& label : row->children()) {
        const auto bounds = label->layoutBounds();
        CHECK(bounds.y > 0.0f);
        CHECK(std::abs(bounds.y + bounds.height * 0.5f - 32.0f) < 0.01f);
    }
}

TEST_CASE("Gallery search combines terms and opens the matching example", "[golden][ui]") {
    CHECK(gallery::searchCatalog(" \t ").size() == std::size(gallery::catalog));
    CHECK(gallery::searchCatalog("not-a-control").empty());
    const auto volume = gallery::searchCatalog("滑块 调节音量");
    REQUIRE(volume.size() == 1);
    CHECK(volume.front()->name == "Slider");
    const auto results = gallery::searchCatalog("  输入   tExTbOx ");
    REQUIRE(results.size() == 1);
    CHECK(results.front()->name == "TextBox");
    Dispatcher dispatcher;
    jewel::Frame frame(dispatcher);
    REQUIRE(frame.navigateTo<gallery::HomePage>());
    const auto layout = [&] {
        jewel::detail::measureWidget(frame, jewel::Size{900, 680});
        jewel::detail::arrangeWidget(frame, jewel::Rect{0, 0, 900, 680});
    };
    layout();
    std::vector<jewel::ListItem*> links;
    collectDescendants(*frame.currentPageView(), links);
    REQUIRE(links.size() == std::size(gallery::catalog));
    CHECK(links.front()->layoutBounds().width > 0);
    REQUIRE(frame.navigateTo<gallery::HomePage>(std::string("输入 textbox")));
    layout();
    links.clear();
    collectDescendants(*frame.currentPageView(), links);
    REQUIRE(links.size() == 1);
    links.front()->performClick();
    CHECK(frame.currentPageView()->key() == "TextBox");
    REQUIRE(frame.goBack());
    CHECK(frame.currentPageView()->key() == "Search:输入 textbox");
}

TEST_CASE("Gallery lesson parameters update the preview and the displayed C++", "[golden][ui]") {
    Dispatcher dispatcher;
    jewel::Frame frame(dispatcher);
    const auto exercise = [&]<class Page>(std::string_view before, std::string_view after, auto verify) {
        REQUIRE(frame.navigateTo<Page>());
        const auto layout = [&] {
            jewel::detail::measureWidget(frame, jewel::Size{900, 680});
            jewel::detail::arrangeWidget(frame, jewel::Rect{0, 0, 900, 680});
        };
        layout();
        auto& page = *frame.currentPageView();
        auto* option = findDescendant<jewel::ToggleSwitch>(page);
        auto* panel = findDescendant<jewel::Expander>(page);
        REQUIRE(option);
        REQUIRE(panel);
        CHECK_FALSE(panel->isExpanded());
        panel->toggle();
        layout();
        auto* snippet = findDescendant<jewel::TextBlock>(*panel);
        REQUIRE(snippet);
        CHECK(snippet->text().find(before) != std::string::npos);
        auto* copy = findDescendant<jewel::Button>(*panel);
        REQUIRE(copy);
        CHECK(copy->text() == "复制代码");
        option->toggle();
        layout();
        CHECK(snippet->text().find(after) != std::string::npos);
        auto* preview = findDescendant<jewel::Card>(page);
        REQUIRE(preview);
        verify(*preview);
    };
    SECTION("Button") {
        exercise.operator()<gallery::ButtonPage>("Enabled << true", "Enabled << false", [](Widget& page) {
            auto* button = findDescendant<jewel::Button>(page);
            REQUIRE(button);
            CHECK(button->text() == "计数 +1");
            CHECK_FALSE(button->isEnabled());
        });
    }
    SECTION("SplitButton") {
        const std::string normal = gallery::everydayDesign() ? "" : "outlined";
        exercise.operator()<gallery::SplitButtonPage>(
            gallery::everydayDesign() ? "Variant << \"primary\"" : "Variant << \"filled\"",
            "Variant << \"" + normal + "\"", [&](Widget& page) {
                auto* save = findDescendant<jewel::SplitButton>(page);
                auto* result = findDescendant<jewel::TextBlock>(page);
                REQUIRE(save);
                REQUIRE(result);
                CHECK(save->variant() == normal);
                save->performClick();
                CHECK(result->text() == "已保存");
                auto* menu = dynamic_cast<jewel::Menu*>(save->flyout().get());
                REQUIRE(menu);
                REQUIRE(menu->items().size() == 1);
                menu->items().front()->performClick();
                CHECK(result->text() == "已另存副本");
            });
    }
    SECTION("ToggleButton") {
        exercise.operator()<gallery::ToggleButtonPage>("Enabled << true", "Enabled << false",
            [](Widget& page) {
                auto* button = findDescendant<jewel::ToggleButton>(page);
                auto* option = findDescendant<jewel::ToggleSwitch>(page);
                REQUIRE(button);
                REQUIRE(option);
                CHECK_FALSE(button->isEnabled());
                option->toggle();
                button->performClick();
                REQUIRE(button->checked());
                option->toggle();
                std::vector<jewel::Button*> buttons;
                collectDescendants(page, buttons);
                for (auto* item : buttons) {
                    if (item->text() == "从模型清除") {
                        item->performClick();
                    }
                }
                CHECK_FALSE(button->checked());
            });
    }
    SECTION("IconButton") {
        exercise.operator()<gallery::IconButtonPage>("Enabled << true", "Enabled << false",
            [](Widget& page) {
                auto* edit = findDescendant<jewel::IconButton>(page);
                auto* option = findDescendant<jewel::ToggleSwitch>(page);
                auto* status = findDescendant<jewel::TextBlock>(page);
                REQUIRE(edit);
                REQUIRE(option);
                REQUIRE(status);
                CHECK_FALSE(edit->isEnabled());
                option->toggle();
                edit->performClick();
                CHECK(status->text() == "正在编辑");
            });
    }
    SECTION("SegmentedButton") {
        exercise.operator()<gallery::SegmentedButtonPage>("\"按周\"", "\"周\"", [](Widget& page) {
            auto* period = findDescendant<jewel::SegmentedButton>(page);
            REQUIRE(period);
            CHECK(period->items() == std::vector<std::string>{"日", "周", "月"});
            CHECK(period->selectedIndex() == 1);
            auto* option = findDescendant<jewel::ToggleSwitch>(page);
            REQUIRE(option);
            period->selectedIndex(2);
            option->toggle();
            CHECK(period->items().back() == "按月");
            CHECK(period->selectedIndex() == 2);
        });
    }
    SECTION("Chip") {
        exercise.operator()<gallery::ChipPage>("Enabled << true", "Enabled << false", [&](Widget& page) {
            std::vector<jewel::Chip*> chips;
            collectDescendants(page, chips);
            REQUIRE(chips.size() == 2);
            auto* option = findDescendant<jewel::ToggleSwitch>(page);
            auto* results = findDescendant<jewel::TextBlock>(page);
            REQUIRE(option);
            REQUIRE(results);
            CHECK_FALSE(chips[0]->isEnabled());
            CHECK_FALSE(chips[1]->isEnabled());
            option->toggle();
            chips[0]->performClick();
            chips[1]->performClick();
            CHECK(results->text() == "显示邮件：未读且已加星");
            auto* view = frame.currentPageView();
            REQUIRE(view);
            std::vector<jewel::Chip*> all;
            collectDescendants(*view, all);
            REQUIRE(all.size() == 3);
            all.back()->performClick();
            CHECK_FALSE(chips[0]->checked());
            CHECK_FALSE(chips[1]->checked());
            CHECK(results->text() == "显示邮件：全部");
        });
    }
    SECTION("Fab") {
        exercise.operator()<gallery::FabPage>("Text << \"新建笔记\"", "Text << \"\"", [](Widget& page) {
            auto* create = findDescendant<jewel::Fab>(page);
            auto* count = findDescendant<jewel::TextBlock>(page);
            REQUIRE(create);
            REQUIRE(count);
            CHECK(create->label().empty());
            create->performClick();
            CHECK(count->text() == "已新建 1 条笔记");
        });
        std::vector<jewel::Fab*> buttons;
        collectDescendants(*frame.currentPageView(), buttons);
        REQUIRE(buttons.size() == 5);
        for (auto* button : buttons) {
            if (button->label().empty()) {
                const auto bounds = button->layoutBounds();
                CHECK(bounds.width == Catch::Approx(bounds.height));
            }
        }
    }
    SECTION("TextBox") {
        exercise.operator()<gallery::TextBoxPage>("Variant << \"\"",
            "Variant << \"" + gallery::alternateFieldVariant() + "\"",
            [](Widget& page) {
                auto* field = findDescendant<jewel::TextBox>(page);
                REQUIRE(field);
                CHECK(field->variant() == gallery::alternateFieldVariant());
            });
    }
    SECTION("Slider") {
        exercise.operator()<gallery::SliderPage>("Step << 1.0f", "Step << 10.0f", [](Widget& page) {
            auto* slider = findDescendant<jewel::Slider>(page);
            REQUIRE(slider);
            CHECK(slider->step() == 10.0f);
        });
    }
}

TEST_CASE("Gallery entries navigate to distinct pages with visible previews", "[golden][ui]") {
    Dispatcher dispatcher;
    jewel::Frame frame(dispatcher);
    for (const auto& entry : gallery::catalog) {
        CAPTURE(entry.name);
        REQUIRE(entry.navigate(frame));
        REQUIRE(frame.currentPageView());
        CHECK(frame.currentPageView()->key() == entry.name);
        jewel::detail::measureWidget(frame, jewel::Size{900.0f, 680.0f});
        jewel::detail::arrangeWidget(frame, jewel::Rect{0, 0, 900.0f, 680.0f});
        CHECK(hasPreview(*frame.currentPageView()));
    }
    const auto* last = frame.currentPageView();
    REQUIRE(frame.goBack());
    REQUIRE(frame.goForward());
    CHECK(frame.currentPageView() == last);
}

TEST_CASE("The image gallery previews every bitmap mode at a fixed size", "[golden][ui]") {
    Dispatcher dispatcher;
    jewel::Frame frame(dispatcher);
    REQUIRE(frame.navigateTo<gallery::ImagePage>());
    jewel::detail::measureWidget(frame, jewel::Size{900.0f, 680.0f});
    jewel::detail::arrangeWidget(frame, jewel::Rect{0.0f, 0.0f, 900.0f, 680.0f});

    std::vector<jewel::Image*> images;
    collectDescendants(frame, images);
    REQUIRE(images.size() == 7);
    int autoCount = 0;
    bool tiled = false;
    bool stretched = false;
    bool uniform = false;
    bool original = false;
    bool cover = false;
    for (const jewel::Image* image : images) {
        CHECK(image->layoutBounds().width == Catch::Approx(168.0f));
        CHECK(image->layoutBounds().height == Catch::Approx(96.0f));
        const ImageBrush& source = image->source();
        switch (source.stretch) {
        case Stretch::Auto:
            ++autoCount;
            break;
        case Stretch::Fill:
            stretched = true;
            break;
        case Stretch::Uniform:
            uniform = true;
            break;
        case Stretch::UniformToFill:
            cover = true;
            break;
        case Stretch::None:
            if (source.tile == TileMode::Tile) {
                tiled = true;
            } else {
                original = true;
            }
            break;
        }
    }
    CHECK(autoCount == 2);
    CHECK(tiled);
    CHECK(stretched);
    CHECK(uniform);
    CHECK(original);
    CHECK(cover);
}

TEST_CASE("The text box gallery page keeps its fields at a usable width", "[golden][ui]") {
    Dispatcher dispatcher;
    jewel::Frame frame(dispatcher);
    REQUIRE(frame.navigateTo<gallery::TextBoxPage>());
    jewel::detail::measureWidget(frame, jewel::Size{900.0f, 680.0f});
    jewel::detail::arrangeWidget(frame, jewel::Rect{0.0f, 0.0f, 900.0f, 680.0f});
    std::vector<jewel::TextBox*> fields;
    collectDescendants(frame, fields);
    REQUIRE(fields.size() >= 3);
    for (const jewel::TextBox* field : fields) {
        CHECK(field->layoutBounds().width == Catch::Approx(360.0f));
    }
}

TEST_CASE("The expander gallery preview keeps its width when collapsed", "[golden][ui]") {
    Dispatcher dispatcher;
    jewel::Frame frame(dispatcher);
    REQUIRE(frame.navigateTo<gallery::ExpanderPage>());
    jewel::detail::measureWidget(frame, jewel::Size{900.0f, 680.0f});
    jewel::detail::arrangeWidget(frame, jewel::Rect{0.0f, 0.0f, 900.0f, 680.0f});
    auto* expander = findDescendant<jewel::Expander>(frame);
    REQUIRE(expander != nullptr);
    CHECK(expander->layoutBounds().width == Catch::Approx(480.0f));
    expander->isExpanded(false);
    jewel::detail::measureWidget(frame, jewel::Size{900.0f, 680.0f});
    jewel::detail::arrangeWidget(frame, jewel::Rect{0.0f, 0.0f, 900.0f, 680.0f});
    CHECK(expander->layoutBounds().width == Catch::Approx(480.0f));
}

TEST_CASE("The control gallery renders with theme colors", "[golden][ui]") {
    jewel::golden::Fixture& fixture = jewel::golden::fixture();
    if (!fixture.ready()) {
        return;
    }

    const jewel::Theme theme = jewel::Theme::light();
    const Brush surface = theme.brush(jewel::style::ColorRole::Surface);

    Dispatcher dispatcher;
    Reconciler reconciler;
    Ref<Widget> root = reconciler.mount(
        Border().background(surface).children({jewel::Frame()}), dispatcher);
    REQUIRE(root);
    REQUIRE_FALSE(root->children().empty());
    auto* frame = dynamic_cast<jewel::Frame*>(root->children().front().get());
    REQUIRE(frame);
    std::string label;
    SECTION("Home") {
        REQUIRE(frame->navigateTo<gallery::HomePage>());
        label = "ui_gallery_home";
    }
    SECTION("Button") {
        REQUIRE(frame->navigateTo<gallery::ButtonPage>());
        label = "ui_controls";
    }
    for (const auto& entry : gallery::catalog) {
        if (std::string_view(entry.group) == "按钮" && entry.name != "Button") {
            DYNAMIC_SECTION("Button lesson: " << entry.name) {
                REQUIRE(entry.navigate(*frame));
                label = "ui_gallery_" + std::string(entry.name);
            }
        }
    }
    SECTION("Expanded example") {
        REQUIRE(frame->navigateTo<gallery::ButtonPage>());
        auto* code = findDescendant<jewel::Expander>(*frame);
        REQUIRE(code);
        code->theme(theme.withMotionScale(0.0f));
        code->isExpanded(true);
        label = "ui_gallery_code";
    }
    // 窗口管线先按视口测量再排列；若只做排列，看到的是空的期望尺寸，每个子控件
    // 都会得到零高度的位置。
    jewel::detail::measureWidget(*root,
                                 jewel::Size{static_cast<float>(kSize),
                                             static_cast<float>(kSize)});
    jewel::detail::arrangeWidget(*root,
                                 jewel::Rect{0.0f,
                                             0.0f,
                                             static_cast<float>(kSize),
                                             static_cast<float>(kSize)});

    SceneBuildOptions options;
    options.viewport = {static_cast<float>(kSize), static_cast<float>(kSize)};
    SceneComposer composer;
    const jewel::golden::Image image =
        fixture.render(composer.build(*root, options), kSize, 1.0f);
#if defined(JEWEL_DESIGN_IS_EVERYDAY)
    jewel::golden::dump(image, label + "_everyday");
#else
    jewel::golden::dump(image, label + "_md3");
#endif

    // 背景底色是主题的 surface，而不是渲染目标的清屏颜色。
    const Color surfaceColor = theme.color(jewel::style::ColorRole::Surface);
    const auto byte = [](float linear) {
        return static_cast<int>(jewel::srgbFromLinear(linear) * 255.0f + 0.5f);
    };
    CHECK(std::abs(image.channel(2, 2, 0) - byte(surfaceColor.r)) <= 8);
    CHECK(std::abs(image.channel(2, 2, 1) - byte(surfaceColor.g)) <= 8);
    CHECK(std::abs(image.channel(2, 2, 2) - byte(surfaceColor.b)) <= 8);

    // 控件确实绘制了：大量像素与背景底色不同。
    std::uint64_t differing = 0;
    for (std::uint32_t y = 0; y < image.height; y += 3) {
        for (std::uint32_t x = 0; x < image.width; x += 3) {
            const auto px = static_cast<int>(x);
            const auto py = static_cast<int>(y);
            if (std::abs(image.channel(px, py, 0) - byte(surfaceColor.r)) > 4 ||
                std::abs(image.channel(px, py, 1) - byte(surfaceColor.g)) > 4 ||
                std::abs(image.channel(px, py, 2) - byte(surfaceColor.b)) > 4) {
                ++differing;
            }
        }
    }
    CHECK(differing > 2000);
}

TEST_CASE("An SDF icon right after a glyph run samples its own texture", "[golden][ui]") {
    // 字形批次会插在形状批次之间，渲染器从字形切回形状时要按当前批次重推纹理槽；
    // 否则紧跟在文字后面的第一批 SDF 路径纹理会沿用上一张纹理。这里第一只图标按钮
    // 画实心方块（纹理槽 0），中间夹一段文字，第二只画加号（纹理槽 1）：加号的
    // 左上缺角必须是背景色，而不是第一张方块纹理的图标色。
    jewel::golden::Fixture& fixture = jewel::golden::fixture();
    if (!fixture.ready()) {
        return;
    }

    const auto parse = [](const char* svg) {
        const jewel::Result<jewel::SvgDocument> parsed = jewel::SvgDocument::parse(svg);
        REQUIRE(parsed.hasValue());
        return parsed.value();
    };
    const jewel::SvgDocument solid = parse(
        R"svg(<svg viewBox="0 0 24 24"><path d="M3 3h18v18H3z" fill="currentColor"/></svg>)svg");
    const jewel::SvgDocument plus = parse(
        R"svg(<svg viewBox="0 0 24 24"><path d="M11 5h2v6h6v2h-6v6h-2v-6H5v-2h6z" fill="currentColor"/></svg>)svg");

    jewel::IconButton block;
    block.content(jewel::Element(jewel::VectorImage(solid)));
    jewel::IconButton cross;
    cross.content(jewel::Element(jewel::VectorImage(plus)));

    const jewel::Theme theme = jewel::Theme::light();
    const Brush surface = theme.brush(jewel::style::ColorRole::Surface);
    Dispatcher dispatcher;
    Reconciler reconciler;
    Ref<Widget> root = reconciler.mount(
        Border().background(surface).padding(jewel::Thickness::all(16.0f)).children({
            jewel::Row().spacing(8.0f).children({
                Element(std::move(block)),
                Element(jewel::TextBlock("标签")),
                Element(std::move(cross)),
            }),
        }),
        dispatcher);
    REQUIRE(root);
    jewel::detail::measureWidget(*root, jewel::Size{240.0f, 240.0f});
    jewel::detail::arrangeWidget(*root, jewel::Rect{0.0f, 0.0f, 240.0f, 240.0f});
    REQUIRE(root->children().size() == 1);
    const std::span<const Ref<Widget>> row = root->children()[0]->children();
    REQUIRE(row.size() == 3);
    auto* second = dynamic_cast<jewel::IconButton*>(row[2].get());
    REQUIRE(second != nullptr);

    SceneBuildOptions options;
    options.viewport = {240.0f, 240.0f};
    SceneComposer composer;
    const jewel::golden::Image image =
        fixture.render(composer.build(*root, options), 240, 1.0f);
    jewel::golden::dump(image, "ui_icon_after_text");

    const jewel::Rect box = second->boundsInRoot();
    const int centreX = static_cast<int>(std::lround(box.x + box.width * 0.5f));
    const int centreY = static_cast<int>(std::lround(box.y + box.height * 0.5f));
    // 加号的四个臂间空角（相对图标中心 -6 DIP）：方块纹理会把它涂满，加号留空。
    const int cornerX = centreX - 6;
    const int cornerY = centreY - 6;
    // 背景色取页面右下角：根 Border 铺满整个目标。
    const int backgroundX = 232;
    const int backgroundY = 232;
    for (int channel = 0; channel < 3; ++channel) {
        const int corner = image.channel(cornerX, cornerY, channel);
        const int background = image.channel(backgroundX, backgroundY, channel);
        CHECK(std::abs(corner - background) <= 4);
        const int centre = image.channel(centreX, centreY, channel);
        CHECK(std::abs(centre - background) > 20);
    }
}
