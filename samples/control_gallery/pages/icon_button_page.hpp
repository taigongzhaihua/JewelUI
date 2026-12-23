#pragma once

#include <jewel/style/standard_icons.hpp>
#include <jewel/ui/controls/icon_button.hpp>
#include <jewel/ui/controls/vector_image.hpp>
#include <jewel/ui/properties.hpp>

#include "../control_page.hpp"

namespace gallery {

class IconButtonPage final : public Page {
public:
    static constexpr PageInfo info{
        .name = "IconButton",
        .group = "按钮",
        .description = "工具栏空间有限时，用熟悉的图标表示动作。给图标提供名称和悬停提示。",
        .sourcePath = "samples/control_gallery/pages/icon_button_page.hpp",
    };

    explicit IconButtonPage(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, {editMode(), actions()}));
    }

private:
    Property<bool> editing{false};
    Property<bool> enabled{true};
    Property<int> count{0};

    DemoCase editMode() {
        auto code = bind(enabled).map([](bool active) {
            return std::string("using namespace jewel;\n"
                               "auto pencil = style::standardIcon<style::StandardIcon::Pencil>();\n"
                               "Element edit = IconButton(VectorImage(pencil))\n"
                               "    | properties::Name << \"编辑模式\"\n"
                               "    | TooltipService::Text << \"切换编辑模式\"\n"
                               "    | properties::Toggleable << true\n"
                               "    | properties::IsChecked << bindTwoWay(editing)\n"
                               "    | properties::Enabled << ") + (active ? "true;" : "false;");
        });
        const auto pencil = style::standardIcon<style::StandardIcon::Pencil>();
        return liveDemo("用铅笔图标切换编辑模式", std::move(code),
            Row().spacing(16.0f).children({
                IconButton(VectorImage(pencil)) | properties::Name << "编辑模式"
                    | TooltipService::Text << "切换编辑模式" | properties::Toggleable << true
                    | properties::IsChecked << bindTwoWay(editing) | properties::Enabled << bind(enabled),
                text(bind(editing).map([](bool value) {
                    return std::string(value ? "正在编辑" : "只读预览");
                })),
            }),
            demoSwitch("允许切换模式", enabled),
            "悬停查看提示，再点击两次。Toggleable 让点击改变选中状态，"
            "页面的 Property<bool> editing 保存结果。禁用不会退出当前模式。");
    }

    DemoCase actions() {
        Elements buttons;
        std::string code = "using namespace jewel;\n"
                           "auto plus = style::standardIcon<style::StandardIcon::Plus>();\n"
                           "Elements buttons{\n";
        const auto add = [&](std::string variant) {
            buttons.push_back(IconButton(VectorImage(style::standardIcon<style::StandardIcon::Plus>()))
                | properties::Variant << variant | properties::Name << "添加"
                | TooltipService::Text << "添加一项"
                | properties::OnCommand << [this] { count.set(count.get() + 1); });
            code += "    IconButton(VectorImage(plus)) | properties::Variant << \"" + variant + "\"\n"
                    "        | properties::Name << \"添加\" | TooltipService::Text << \"添加一项\"\n"
                    "        | properties::OnCommand << [this] { count.set(count.get() + 1); },\n";
        };
        if (everydayDesign()) {
            add("");
            add("normal");
            add("primary");
            add("danger");
        } else {
            add("standard");
            add("filled");
            add("tonal");
            add("outlined");
        }
        code += "};";
        buttons.push_back(text(bind(count).map([](int n) { return "已添加 " + std::to_string(n) + " 项"; })));
        return demoCase("比较同一命令的不同外观", std::move(code),
            Row().spacing(12.0f).children(std::move(buttons)),
            "点击任意加号都会更新同一个 Property<int> count。默认不切换选中状态，适合重复执行的动作。");
    }
};

} // namespace gallery
