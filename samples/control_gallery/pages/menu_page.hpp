#pragma once

#include <jewel/ui/controls/menu.hpp>

#include "../control_page.hpp"

namespace gallery {

class MenuPage final : public Page {
public:
    static constexpr PageInfo info{
        .name = "Menu",
        .group = "浮层",
        .description = "点击或右键打开菜单，展开布局子菜单。",
        .code = "Menu().items({Ref<MenuItem>(new MenuItem(\"布局\"))})",
    };

    explicit MenuPage(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, preview()));
    }

private:
    Property<std::string> layout{std::string("列表")};

    Element preview() {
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
        return Row().spacing(16.0f).children({
            Element(Button("视图"))
                .withProperty(Widget::FlyoutKey, Ref<Widget>(menu))
                .withProperty(Widget::ContextMenuKey, Ref<Widget>(menu)),
            text(bind(layout)),
        });
    }
};

} // namespace gallery
