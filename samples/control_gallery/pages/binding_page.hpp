#pragma once

#include <jewel/core/computed.hpp>
#include <jewel/core/observable_collection.hpp>
#include <jewel/ui/controls/progress_bar.hpp>
#include <jewel/ui/controls/repeat.hpp>
#include <jewel/ui/controls/slider.hpp>
#include <jewel/ui/controls/text_box.hpp>
#include <jewel/ui/controls/toggle_switch.hpp>

#include <cmath>
#include <string>

#include "../control_page.hpp"

namespace gallery {

class BindingPage final : public jewel::Page {
public:
    static constexpr PageInfo info{
        .name = "Binding",
        .group = "框架",
        .description = "演示 Property、双向绑定、Computed 派生值和 ObservableCollection 的响应式更新。",
        .sourcePath = "samples/control_gallery/pages/binding_page.hpp",
    };

    explicit BindingPage(Dispatcher& dispatcher) : jewel::Page(dispatcher) {
        key(info.name);
        title("数据绑定");
        notes_.add("Property");
        notes_.add("Computed");
        notes_.add("ObservableCollection");
        noteCount_.set(static_cast<int>(notes_.size()));
        content(exampleLayout(info, examples()));
    }

private:
    Property<float> price_{120.0f};
    Property<float> quantity_{2.0f};
    Property<bool> discount_{false};
    Computed<float> total_{computed([this] {
        const float base = price_.get() * quantity_.get();
        return discount_.get() ? base * 0.8f : base;
    })};
    Property<std::string> title_{"JewelUI"};
    ObservableCollection<std::string> notes_;
    Property<int> noteCount_{0};
    int nextNote_ = 4;

    static std::string money(float value) {
        return "¥" + std::to_string(static_cast<int>(std::lround(value)));
    }

    Element totalPreview() {
        return Column() | Spacing << 12.0f | Children << Elements{
            Row() | Spacing << 12.0f | Children << Elements{
                text("单价", Scale::BodySmall) | MinWidth << 72.0f,
                Slider() | MinWidth << 240.0f | MaxWidth << 240.0f | Minimum << 10.0f
                    | Maximum << 300.0f | properties::Step << 10.0f | Value << bindTwoWay(price_),
                text(bind(price_).map([](float value) { return "¥" + std::to_string(static_cast<int>(std::lround(value))); }),
                     Scale::BodySmall) | MinWidth << 56.0f,
            },
            Row() | Spacing << 12.0f | Children << Elements{
                text("数量", Scale::BodySmall) | MinWidth << 72.0f,
                Slider() | MinWidth << 240.0f | MaxWidth << 240.0f | Minimum << 1.0f
                    | Maximum << 10.0f | properties::Step << 1.0f | Value << bindTwoWay(quantity_),
                text(bind(quantity_).map([](float value) { return std::to_string(static_cast<int>(std::lround(value))) + " 件"; }),
                     Scale::BodySmall) | MinWidth << 56.0f,
            },
            Row() | Spacing << 10.0f | Children << Elements{
                ToggleSwitch() | Checked << bindTwoWay(discount_) | Name << "会员折扣",
                text("会员折扣（八折）", Scale::BodyMedium),
            },
            text(bind(total_).map([](float value) {
                     return "Computed 合计：" + BindingPage::money(value);
                 }),
                 Scale::TitleMedium),
        };
    }

    Element mapPreview() {
        return Column() | Spacing << 10.0f | Children << Elements{
            TextBox() | Text << bindTwoWay(title_) | Placeholder << "输入项目名"
                | MinWidth << 360.0f | MaxWidth << 360.0f,
            text(bind(title_).map([](const std::string& value) {
                     return "映射后的显示：" + (value.empty() ? std::string("（空）")
                                                              : value + "  ·  " +
                                                                    std::to_string(value.size()) +
                                                                    " 字符");
                 }),
                 Scale::BodyMedium),
            Button("恢复默认值") | Variant << subtleButtonVariant()
                | OnCommand << [this] { title_.set("JewelUI"); },
        };
    }

    Element collectionPreview() {
        return Column() | Spacing << 10.0f | Children << Elements{
            Row() | Spacing << 12.0f | Children << Elements{
                Button("添加一项") | Variant << actionButtonVariant()
                    | OnCommand << [this] {
                          notes_.add("第 " + std::to_string(nextNote_++) + " 项");
                          noteCount_.set(static_cast<int>(notes_.size()));
                      },
                Button("移除最后一项") | Variant << subtleButtonVariant()
                    | OnCommand << [this] {
                          if (notes_.size() > 0) {
                              notes_.removeAt(notes_.size() - 1);
                              noteCount_.set(static_cast<int>(notes_.size()));
                          }
                      },
                text(bind(noteCount_).map([](int count) {
                         return "集合共 " + std::to_string(count) + " 项";
                     }),
                     Scale::BodySmall),
            },
            Repeat() | properties::Source << itemsSource(notes_, [](const std::string& note, std::size_t index) {
                return Row() | Spacing << 10.0f | Children << Elements{
                    text(std::to_string(index + 1) + ".", Scale::LabelMedium) | MinWidth << 24.0f,
                    text(note, Scale::BodyMedium),
                };
            }) | Spacing << 4.0f,
        };
    }

    std::vector<DemoCase> examples() {
        return {
            demoCase(
                "Property、TwoWay 与 Computed",
                "Property<float> price{120.0f};\n"
                "Property<float> quantity{2.0f};\n"
                "Property<bool> discount{false};\n"
                "Computed<float> total = computed([&] {\n"
                "    const float base = price.get() * quantity.get();\n"
                "    return discount.get() ? base * 0.8f : base;\n"
                "});\n"
                "Slider() | Minimum << 10.0f | Maximum << 300.0f\n"
                "    | Value << bindTwoWay(price),\n"
                "TextBlock() | Text << bind(total).map([](float value) {\n"
                "    return \"合计 \" + std::to_string(static_cast<int>(value));\n"
                "}),",
                totalPreview(),
                "两个滑块通过 bindTwoWay 写回模型；total 自动追踪依赖，任一输入或折扣变化都会重算并刷新文本。"),
            demoCase(
                "bind().map() 文本变换",
                "Property<std::string> title{\"JewelUI\"};\n"
                "TextBox() | Text << bindTwoWay(title) | Placeholder << \"输入项目名\",\n"
                "TextBlock() | Text << bind(title).map([](const std::string& value) {\n"
                "    return \"映射后的显示：\" + value + \" · \" + std::to_string(value.size()) + \" 字符\";\n"
                "}),",
                mapPreview(),
                "单向映射只影响显示，不改变源属性；清空输入后映射函数仍会收到空字符串。"),
            demoCase(
                "ObservableCollection 与 Repeat",
                "ObservableCollection<std::string> notes;\n"
                "notes.add(\"Property\");\n"
                "Button(\"添加一项\") | OnCommand << [&] { notes.add(\"新条目\"); },\n"
                "Repeat() | properties::Source << itemsSource(notes, [](const std::string& note, std::size_t index) {\n"
                "    return Row() | Spacing << 10.0f | Children << Elements{\n"
                "        TextBlock(std::to_string(index + 1) + \".\"),\n"
                "        TextBlock(note),\n"
                "    };\n"
                "}) | Spacing << 4.0f,",
                collectionPreview(),
                "集合的 add/removeAt 发出结构通知，Repeat 只更新受影响的行，无需重建整个页面。"),
        };
    }
};

} // namespace gallery
