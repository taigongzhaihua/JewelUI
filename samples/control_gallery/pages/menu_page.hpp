#pragma once

#include <jewel/ui/controls/menu.hpp>

#include "../control_page.hpp"

namespace gallery {

class MenuPage final : public Page {
public:
    static constexpr PageInfo info{
        .name = "Menu",
        .group = "浮层",
        .description = "演示带子菜单的菜单、右键上下文菜单与禁用菜单项。",
        .sourcePath = "samples/control_gallery/pages/menu_page.hpp",
    };

    explicit MenuPage(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, examples()));
    }

private:
    Property<std::string> layout{std::string("列表")};

    Ref<Menu> makeSubmenuMenu() {
        Ref<Menu> submenu(new Menu(dispatcher()));
        Ref<MenuItem> list(new MenuItem("列表"));
        Ref<MenuItem> grid(new MenuItem("网格"));
        list->command(Command([this] { layout.set("列表"); }));
        grid->command(Command([this] { layout.set("网格"); }));
        submenu->items({list, grid});
        Ref<Menu> menu(new Menu(dispatcher()));
        Ref<MenuItem> item(new MenuItem("布局"));
        item->submenu(submenu);
        menu->items({item});
        return menu;
    }

    Ref<Menu> makeContextMenu() {
        Ref<Menu> menu(new Menu(dispatcher()));
        Ref<MenuItem> copy(new MenuItem("复制"));
        copy->shortcut("Ctrl+C");
        copy->command(Command([this] { layout.set("已复制"); }));
        Ref<MenuItem> paste(new MenuItem("粘贴"));
        paste->shortcut("Ctrl+V");
        paste->command(Command([this] { layout.set("已粘贴"); }));
        Ref<MenuItem> rename(new MenuItem("重命名"));
        rename->enabled(false);
        menu->items({copy, paste, rename});
        return menu;
    }

    std::vector<DemoCase> examples() {
        Ref<Menu> submenu = makeSubmenuMenu();
        Ref<Menu> context = makeContextMenu();
        return {
            demoCase(
                "带子菜单的菜单",
                "Ref<Menu> menu(new Menu(dispatcher()));\n"
                "Ref<MenuItem> item(new MenuItem(\"布局\"));\n"
                "item->submenu(submenu);\n"
                "menu->items({item});\n"
                "Element(Button(\"视图\")).withProperty(Widget::FlyoutProperty, Ref<Widget>(menu))",
                Row().spacing(16.0f).children({
                    Element(Button("视图"))
                        .withProperty(Widget::FlyoutProperty, Ref<Widget>(submenu))
                        .withProperty(Widget::ContextMenuProperty, Ref<Widget>(submenu)),
                    text(bind(layout)),
                }),
                "点击按钮打开菜单，悬停或点击“布局”展开子菜单。"),
            demoCase(
                "右键上下文菜单",
                "Element(Button(\"右键点击这里\"))\n"
                "    .withProperty(Widget::ContextMenuProperty, Ref<Widget>(contextMenu))",
                Row().spacing(16.0f).children({
                    Element(Button("右键点击这里"))
                        .withProperty(Widget::ContextMenuProperty, Ref<Widget>(context)),
                    text(bind(layout)),
                }),
                "右键打开上下文菜单；菜单项可带快捷键且支持禁用。"),
        };
    }
};

} // namespace gallery
