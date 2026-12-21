#pragma once

#include <jewel/ui/controls/menu.hpp>
#include <jewel/ui/controls/split_button.hpp>

#include "../control_page.hpp"

namespace gallery {

class SplitButtonPage final : public Page {
public:
    static constexpr PageInfo info{
        .name = "SplitButton",
        .group = "按钮",
        .description = "点击主按钮保存，点击箭头打开菜单。",
        .code = everydayDesign() ? "SplitButton(\"保存\").variant(\"primary\")"
                                 : "SplitButton(\"保存\").variant(\"outlined\")",
    };

    explicit SplitButtonPage(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, preview()));
    }

private:
    Property<std::string> result{std::string("尚未保存")};

    Element preview() {
        Ref<Menu> menu(new Menu(dispatcher()));
        Ref<MenuItem> saveAs(new MenuItem("另存为"));
        saveAs->command(Command([this] { result.set("已另存副本"); }));
        menu->items({saveAs});
        const auto save = [this, menu](const char* variant) {
            return Element(SplitButton("保存").variant(variant))
                .withProperty(Widget::FlyoutKey, Ref<Widget>(menu))
                .withCommand(Command([this] { result.set("已保存"); }));
        };
        if (everydayDesign()) {
            return Column().spacing(12.0f).children({
                Row().spacing(12.0f).children({save(""), save("primary"), save("danger"),
                                               SplitButton("不可用").enabled(false)}),
                text(bind(result)),
            });
        }
        return Column().spacing(12.0f).children({
            Row().spacing(12.0f).children({save("filled"),
                                           save("tonal"),
                                           save("outlined"),
                                           SplitButton("不可用").enabled(false)}),
            text(bind(result)),
        });
    }
};

} // namespace gallery
