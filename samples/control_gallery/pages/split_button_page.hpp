#pragma once

#include <jewel/ui/controls/menu.hpp>
#include <jewel/ui/controls/split_button.hpp>
#include <jewel/ui/properties.hpp>

#include "../control_page.hpp"

namespace gallery {

class SplitButtonPage final : public Page {
public:
    static constexpr PageInfo info{
        .name = "SplitButton",
        .group = "按钮",
        .description = "把最常用的命令放在主按钮上，把相关的次要操作放进箭头菜单。",
        .sourcePath = "samples/control_gallery/pages/split_button_page.hpp",
    };

    explicit SplitButtonPage(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, {save(), disabled()}));
    }

private:
    Property<std::string> result{"尚未保存"};
    Property<bool> prominent{true};

    Ref<Menu> makeMenu() {
        Ref<Menu> menu(new Menu(dispatcher()));
        Ref<MenuItem> saveAs(new MenuItem("另存为"));
        saveAs->command(Command([this] { result.set("已另存副本"); }));
        menu->items({saveAs});
        return menu;
    }

    DemoCase save() {
        auto variant = bind(prominent).map([](bool strong) {
            return std::string(everydayDesign() ? (strong ? "primary" : "")
                                               : (strong ? "filled" : "outlined"));
        });
        auto code = variant.map([](const std::string& style) {
            return "using namespace jewel;\n"
                   "Ref<Menu> menu(new Menu(dispatcher()));\n"
                   "Ref<MenuItem> saveAs(new MenuItem(\"另存为\"));\n"
                   "saveAs->command(Command([this] { result.set(\"已另存副本\"); }));\n"
                   "menu->items({saveAs});\n"
                   "Element save = SplitButton(\"保存\")\n"
                   "    | properties::Variant << \"" + style + "\"\n"
                   "    | properties::Flyout << Ref<Widget>(menu)\n"
                   "    | properties::OnCommand << [this] { result.set(\"已保存\"); };";
        });
        return liveDemo("让两个入口执行不同的命令", std::move(code),
            Row().spacing(16.0f).children({
                SplitButton("保存") | properties::Variant << variant
                    | properties::Flyout << Ref<Widget>(makeMenu())
                    | properties::OnCommand << [this] { result.set("已保存"); },
                text(bind(result)),
            }),
            demoSwitch("突出主操作", prominent),
            "先点保存，再从箭头菜单选择另存为。两个命令只更新页面的 Property<std::string> result，"
            "不会写入文件。切换外观后再试，命令保持不变。");
    }

    DemoCase disabled() {
        return demoCase("同时禁用两个入口",
            "jewel::SplitButton(\"保存\") | jewel::properties::Enabled << false",
            Row().children({SplitButton("保存") | properties::Enabled << false}),
            "没有可保存的文档时，禁用整个控件，主按钮和箭头都不再响应。");
    }
};

} // namespace gallery
