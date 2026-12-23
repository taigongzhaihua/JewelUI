#pragma once

#include <jewel/style/standard_icons.hpp>
#include <jewel/ui/controls/fab.hpp>
#include <jewel/ui/controls/vector_image.hpp>
#include <jewel/ui/properties.hpp>

#include "../control_page.hpp"

namespace gallery {

class FabPage final : public Page {
public:
    static constexpr PageInfo info{
        .name = "Fab",
        .group = "按钮",
        .description = "用浮动操作按钮突出页面最重要的动作，例如新建笔记。通常只突出一个主操作。",
        .sourcePath = "samples/control_gallery/pages/fab_page.hpp",
    };

    explicit FabPage(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, {create(), sizes(), disabled()}));
    }

private:
    Property<bool> extended{true};
    Property<int> notes{0};

    DemoCase create() {
        auto label = bind(extended).map([](bool show) { return std::string(show ? "新建笔记" : ""); });
        auto code = label.map([](const std::string& caption) {
            return "using namespace jewel;\n"
                   "auto plus = style::standardIcon<style::StandardIcon::Plus>();\n"
                   "Element create = Fab(VectorImage(plus))\n"
                   "    | properties::Text << \"" + caption + "\"\n"
                   "    | properties::Name << \"新建笔记\"\n"
                   "    | properties::Variant << \"primary\"\n"
                   "    | properties::OnCommand << [this] { notes.set(notes.get() + 1); };";
        });
        return liveDemo("在图标与扩展按钮之间切换", std::move(code),
            Row().spacing(16.0f).children({
                Fab(VectorImage(style::standardIcon<style::StandardIcon::Plus>()))
                    | properties::Text << label | properties::Name << "新建笔记"
                    | properties::Variant << "primary"
                    | properties::OnCommand << [this] { notes.set(notes.get() + 1); },
                text(bind(notes).map([](int n) { return "已新建 " + std::to_string(n) + " 条笔记"; })),
            }),
            demoSwitch("显示文字标签", extended),
            "点击加号，再隐藏文字并继续点击。标签改变按钮的宽度，名称和命令保持不变。"
            "这里只用 Property<int> notes 计数，不保存笔记。");
    }

    DemoCase sizes() {
        const Element icon = VectorImage(style::standardIcon<style::StandardIcon::Plus>());
        Elements buttons;
        std::string code = "using namespace jewel;\n"
                           "Element icon = VectorImage(style::standardIcon<style::StandardIcon::Plus>());\n"
                           "Elements sizes{\n";
        const auto add = [&](style::FabSize size, std::string name, std::string variant) {
            buttons.push_back(Fab(icon) | properties::Size << size | properties::Variant << variant
                | properties::VerticalAlignment << VerticalAlignment::Center);
            code += "    Fab(icon) | properties::Size << style::FabSize::" + name + "\n"
                    "        | properties::Variant << \"" + variant + "\"\n"
                    "        | properties::VerticalAlignment << VerticalAlignment::Center,\n";
        };
        add(style::FabSize::Small, "Small", "primary");
        add(style::FabSize::Regular, "Regular", everydayDesign() ? "normal" : "secondary");
        add(style::FabSize::Large, "Large", everydayDesign() ? "primary" : "tertiary");
        code += "};";
        return demoCase("比较三种图标尺寸", std::move(code),
            Row().spacing(24.0f).children(std::move(buttons)),
            "从左到右为 Small、Regular、Large。垂直居中可避免较小的按钮被拉伸到整行高度。"
            "这里只比较外观，没有绑定命令。");
    }

    DemoCase disabled() {
        return demoCase("仅显示文字并禁用",
            "jewel::Fab(\"新建笔记\") | jewel::properties::Enabled << false",
            Row().children({Fab("新建笔记") | properties::Enabled << false}),
            "没有创建权限时，保留文字说明，但不接受点击。");
    }
};

} // namespace gallery
