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
        .description = "演示主操作、下拉菜单、外观变体与禁用状态。",
        .sourcePath = "samples/control_gallery/pages/split_button_page.hpp",
    };

    explicit SplitButtonPage(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, examples()));
    }

private:
    Property<std::string> result{std::string("尚未保存")};

    Ref<Menu> makeMenu() {
        Ref<Menu> menu(new Menu(dispatcher()));
        Ref<MenuItem> saveAs(new MenuItem("另存为"));
        saveAs->command(Command([this] { result.set("已另存副本"); }));
        menu->items({saveAs});
        return menu;
    }

    Element saveButton(const char* variant) {
        return SplitButton("保存") | properties::Variant << variant
            | properties::Flyout << Ref<Widget>(makeMenu())
            | properties::OnCommand << [this] { result.set("已保存"); };
    }

    std::vector<DemoCase> examples() {
        std::vector<Element> variants;
        std::string variantsCode;
        const std::string mainVariant = everydayDesign() ? "primary" : "filled";
        if (everydayDesign()) {
            variants = {saveButton(""), saveButton("primary"), saveButton("danger")};
            variantsCode = "Row().spacing(12.0f).children({\n"
                           "    SplitButton(\"保存\").variant(\"\"),\n"
                           "    SplitButton(\"保存\").variant(\"primary\"),\n"
                           "    SplitButton(\"保存\").variant(\"danger\"),\n"
                           "})";
        } else {
            variants = {saveButton("filled"), saveButton("tonal"), saveButton("outlined")};
            variantsCode = "Row().spacing(12.0f).children({\n"
                           "    SplitButton(\"保存\").variant(\"filled\"),\n"
                           "    SplitButton(\"保存\").variant(\"tonal\"),\n"
                           "    SplitButton(\"保存\").variant(\"outlined\"),\n"
                           "})";
        }
        return {
            demoCase(
                "主操作与下拉菜单",
                "Ref<Menu> menu(new Menu(dispatcher()));\n"
                "menu->items({Ref<MenuItem>(new MenuItem(\"另存为\"))});\n"
                "SplitButton(\"保存\") | properties::Variant << \"" +
                    mainVariant + "\"\n"
                    "    | properties::Flyout << Ref<Widget>(menu)\n"
                    "    | properties::OnCommand << [this] { result.set(\"已保存\"); }",
                Column().spacing(12.0f).children({
                    Row().spacing(12.0f).children({saveButton(mainVariant.c_str())}),
                    text(bind(result)),
                }),
                "主段触发保存命令，右侧箭头打开更多操作。"),
            demoCase("外观变体", std::move(variantsCode),
                     Row().spacing(12.0f).children(std::move(variants)),
                     "通过 variant 切换强调级别。"),
            demoCase("禁用状态", "Element(SplitButton(\"不可用\").enabled(false))",
                     Row().spacing(12.0f).children(
                         {Element(SplitButton("不可用").enabled(false))}),
                     "禁用后主段与下拉段都不响应输入。"),
        };
    }
};

} // namespace gallery
