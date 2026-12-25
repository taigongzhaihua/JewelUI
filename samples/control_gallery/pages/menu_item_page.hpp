#pragma once

#include <jewel/ui/controls/menu.hpp>
#include <jewel/ui/controls/menu_item.hpp>
#include <jewel/ui/properties.hpp>

#include "../control_page.hpp"

namespace gallery {

class MenuItemPage final : public jewel::Page {
public:
    static constexpr PageInfo info{
        .name = "MenuItem",
        .group = "浮层",
        .description = "查看标题、分隔线、单选、勾选、快捷键和禁用行。",
        .sourcePath = "samples/control_gallery/pages/menu_item_page.hpp",
    };

    explicit MenuItemPage(Dispatcher& dispatcher) : jewel::Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, {demoCase(
            "菜单项", "Button(\"查看菜单项\") | Flyout << Ref<Widget>(menu)", preview())}));
    }

private:
    Element preview() {
        Ref<Menu> menu(new Menu(dispatcher()));
        Ref<MenuItem> heading(new MenuItem("显示"));
        heading->kind(MenuItemKind::Heading);
        Ref<MenuItem> grid(new MenuItem("网格"));
        grid->mark(MenuMark::Radio);
        Ref<MenuItem> ruler(new MenuItem("标尺"));
        ruler->mark(MenuMark::Check);
        ruler->command(Command([item = ruler.get()] {
            item->mark(item->mark() == MenuMark::Check ? MenuMark::None : MenuMark::Check);
        }));
        Ref<MenuItem> separator(new MenuItem());
        separator->kind(MenuItemKind::Separator);
        Ref<MenuItem> properties(new MenuItem("属性"));
        properties->setProperty(MenuItem::ShortcutProperty, std::string("Alt+Enter"));
        properties->setProperty(MenuItem::EnabledProperty, false);
        menu->items({heading, grid, ruler, separator, properties});
        return Button("查看菜单项") | Flyout << Ref<Widget>(menu);
    }
};

} // namespace gallery
