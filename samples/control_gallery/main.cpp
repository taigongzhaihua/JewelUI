// 框架提供的每个控件都以 `Element` 树声明（设计 05 §2.2、§7）。
//
// 页面本身放在 `gallery_page.hpp`，黄金渲染测试因此可以挂载完全相同的树。
// 本文件只是应用外壳：由 `Component` 持有状态，通过 `setState` 声明式重建，
// 窗口承载它。
//
// 加 `--dark` 参数可启用深色主题。

#include "gallery_page.hpp"

#include <jewel/jewel.hpp>
#include <jewel/ui/component.hpp>
#include <jewel/ui/controls/menu.hpp>
#include <jewel/ui/controls/tooltip.hpp>
#include <jewel/ui/popup.hpp>

#include <string>

class GalleryPage final : public jewel::Component {
public:
    explicit GalleryPage(jewel::Dispatcher& dispatcher) : Component(dispatcher) {
        // 按钮上的菜单：同一个实例随每次声明式重建交给新元素（`Widget::FlyoutKey` 是
        // 属性，会穿过 `Element` 快照），因此重建不会把菜单变成第二个。
        state_.viewMenu = jewel::Ref<jewel::Menu>(new jewel::Menu(dispatcher));
        // "布局"那一行的下一级：子菜单是另一个 `Menu`，展开时是浮层里的浮层（父菜单不会
        // 因为焦点交给子菜单而消失，选中叶子项之后整条链一起收起）。
        state_.viewSubmenu = jewel::Ref<jewel::Menu>(new jewel::Menu(dispatcher));
        // 行由 `State` 声明：勾选/单选标记跟着状态走，每一行选中之后做什么写在它自己的
        // `MenuEntry::command` 上。菜单不是在放样子——选一项就改一次状态。
        refreshViewMenu();
        state_.viewSubmenu->onActivate([](std::size_t index) {
            jewel::log(jewel::LogLevel::Info, "view submenu: " + std::to_string(index));
        });
        state_.viewMenu->onActivate([](std::size_t index) {
            jewel::log(jewel::LogLevel::Info, "view menu: " + std::to_string(index));
        });
        state_.onClick = [this] {
            setState([this] { ++state_.clicks; });
        };
        state_.onToggle = [this] {
            // `on` 已由双向绑定写入；重建会刷新读取它的标签。
            setState([] {});
        };
        state_.onDensity = [this] {
            // 单选组的值刚被命令写入；重建会刷新读取它的标签。
            setState([] {});
        };
        state_.onVolume = [this] {
            // 滑杆的值已由双向绑定写入；重建会刷新读取它的标签。
            setState([] {});
        };
        state_.onSelect = [this] {
            // 列表项的选中态写进页面状态；重建后各行的 `SelectedKey` 才跟着变。
            setState([] {});
        };
        state_.onMenuAction = [this] {
            // 菜单刚把状态写掉：菜单自己的勾选标记重新声明一遍（`Menu::items()` 会重排
            // 尺寸与绘制，下一次打开就是新的标记），页面也按新状态重建一次。
            refreshViewMenu();
            setState([] {});
        };
        state_.onComboPick = [this] {
            // 下拉框刚把新下标写进双向绑定；重建会刷新右边那行标签。
            setState([] {});
        };
    }

    jewel::TypeId typeId() const noexcept override { return typeIdOf<GalleryPage>(); }

protected:
    jewel::Element build() override { return gallery::buildPage(state_); }

private:
    // 菜单的行是一份跟着 `State` 走的声明：状态一变就重新交一遍。
    void refreshViewMenu() {
        state_.viewSubmenu->items(gallery::viewSubmenuEntries(state_));
        state_.viewMenu->items(gallery::viewMenuEntries(state_));
    }

    gallery::State state_;
};

class GalleryApp final : public jewel::Application {
protected:
    void onConfigure(jewel::CommandLine& cli, jewel::ApplicationOptions& options) override {
        cli.setUsage("[选项]");
        cli.addOption({.name = "--dark", .help = "深色主题"});
        cli.addOption({.name = "--tooltip", .help = "启动时在固定锚点打开一个透明提示条"});
        cli.addOption({.name = "--menu", .help = "启动时在固定锚点打开一个键盘可操作的菜单"});
        cli.addOption(
            {.name = "--attach", .help = "只放一个挂了浮层的按钮，核对三条触发路径"});
        cli.addOption({.name = "--textbox",
                       .help = "只放一个预填文字的文本框，核对默认右键菜单"});
        cli.addOption({.name = "--combobox",
                       .help = "只放一个下拉选择框，核对展开、选择与键盘"});
        dark_ = cli.has("--dark");
        tooltipDemo_ = cli.has("--tooltip");
        menuDemo_ = cli.has("--menu");
        attachDemo_ = cli.has("--attach");
        textBoxDemo_ = cli.has("--textbox");
        comboBoxDemo_ = cli.has("--combobox");
        options.appName = "control_gallery";
    }

    void onStart() override {
        if (dark_) {
            setTheme(jewel::Theme::dark());
        }
        if (attachDemo_) {
            showAttachDemo();
            return;
        }
        if (textBoxDemo_) {
            showTextBoxDemo();
            return;
        }
        if (comboBoxDemo_) {
            showComboBoxDemo();
            return;
        }

        page_ = jewel::Ref<GalleryPage>(new GalleryPage(jewel::Dispatcher::current()));
        window_ = jewel::Ref<jewel::Window>(
            new jewel::Window(jewel::WindowOptions{.title = "JewelUI 控件预览",
                                                   .width = 640.0f,
                                                   .height = 780.0f}));
        window_->content(page_);
        window_->show();
        if (tooltipDemo_) {
            // 手动核对用：不经悬停，直接把一个透明提示条摆在固定锚点上。
            popup_ = jewel::Ref<jewel::Popup>(new jewel::Popup(*window_));
            popup_->placement(jewel::PopupPlacement::Below).gap(6.0f).transparent();
            popup_->content(jewel::Element(jewel::Tooltip(
                "透明提示条：容器、圆角与阴影都由设计包画，窗口只负责合成")));
            popup_->showAt(jewel::Rect{40.0f, 120.0f, 120.0f, 24.0f});
        }
        if (menuDemo_) {
            // 菜单要键盘：浮层必须抢焦点（`activates()`），否则方向键到不了它手上。
            menu_ = jewel::Ref<jewel::Menu>(new jewel::Menu(jewel::Dispatcher::current()));
            menu_->items({
                jewel::MenuEntry{.label = "编辑", .heading = true},
                jewel::MenuEntry{.label = "复制", .shortcut = "Ctrl+C"},
                jewel::MenuEntry{.label = "粘贴", .shortcut = "Ctrl+V", .icon = gallery::listIcon()},
                jewel::MenuEntry{.separator = true},
                jewel::MenuEntry{.label = "显示网格", .mark = jewel::MenuMark::Check},
                jewel::MenuEntry{.label = "侧栏", .mark = jewel::MenuMark::Radio},
                jewel::MenuEntry{.label = "删除", .enabled = false, .icon = gallery::infoIcon()},
                jewel::MenuEntry{.label = "属性", .icon = gallery::infoIcon()},
            });
            menuPopup_ = jewel::Ref<jewel::Popup>(new jewel::Popup(*window_));
            // 回调里只留浮层的裸指针：否则"浮层 → 菜单 → 回调 → 浮层"绕成一个环。
            jewel::Popup* popup = menuPopup_.get();
            jewel::Menu* menu = menu_.get();
            menu_->onActivate([popup, menu](std::size_t index) {
                jewel::log(jewel::LogLevel::Info,
                           "menu: " + menu->items()[index].label);
                popup->hide();
            });
            menu_->onDismiss([popup] { popup->hide(); });
            menuPopup_->placement(jewel::PopupPlacement::Below)
                .gap(6.0f)
                .activates()
                .transparent();
            menuPopup_->content(menu_);
            menuPopup_->showAt(jewel::Rect{40.0f, 120.0f, 120.0f, 24.0f});
        }
        jewel::log(jewel::LogLevel::Info, "gallery shown; close it to exit");
    }

private:
    // 浮层挂载的核对页：整个客户区就是一个挂了点击浮层与右键菜单的按钮，所以指针落在
    // 哪里都算点它、右键它——脚本不必算控件坐标。
    void showAttachDemo() {
        attachMenu_ = jewel::Ref<jewel::Menu>(new jewel::Menu(jewel::Dispatcher::current()));
        // 菜单以分组标题开头，标题之下第一行带下一级：核对"子菜单"这条链（展开、Esc 回
        // 上一级、选中收整条），顺带核对标题不会被高亮与激活。
        attachSubmenu_ = jewel::Ref<jewel::Menu>(new jewel::Menu(jewel::Dispatcher::current()));
        attachSubmenu_->items({
            jewel::MenuEntry{.label = "列表", .mark = jewel::MenuMark::Radio},
            jewel::MenuEntry{.label = "网格", .mark = jewel::MenuMark::Check},
            jewel::MenuEntry{.label = "紧凑"},
        });
        jewel::Menu* submenu = attachSubmenu_.get();
        attachSubmenu_->onActivate([submenu](std::size_t index) {
            jewel::log(jewel::LogLevel::Info,
                       "attach submenu: " + submenu->items()[index].label);
        });
        attachMenu_->items({
            jewel::MenuEntry{.label = "视图", .heading = true},
            jewel::MenuEntry{.label = "布局", .icon = gallery::listIcon(), .submenu = attachSubmenu_},
            jewel::MenuEntry{.label = "列表", .mark = jewel::MenuMark::Radio},
            jewel::MenuEntry{.label = "网格", .mark = jewel::MenuMark::Check},
            jewel::MenuEntry{.label = "其他", .heading = true},
            jewel::MenuEntry{.label = "属性", .shortcut = "Alt+Enter", .icon = gallery::infoIcon()},
        });
        jewel::Menu* menu = attachMenu_.get();
        attachMenu_->onActivate([menu](std::size_t index) {
            jewel::log(jewel::LogLevel::Info, "attach menu: " + menu->items()[index].label);
        });
        attachButton_ = jewel::Ref<jewel::Button>(new jewel::Button("菜单"));
        attachButton_->flyout(attachMenu_).contextMenu(attachMenu_);
        attachButton_->onClick([](const jewel::RoutedEventArgs&) {
            jewel::log(jewel::LogLevel::Info, "attach host activated");
        });
        window_ = jewel::Ref<jewel::Window>(new jewel::Window(
            jewel::WindowOptions{.title = "JewelUI 挂载浮层",
                                 .width = 480.0f,
                                 .height = 320.0f}));
        window_->content(attachButton_);
        window_->show();
        jewel::log(jewel::LogLevel::Info, "attach demo shown; close it to exit");
    }

    // 文本框默认右键菜单的核对页：一个预填了文字的文本框，正文一变就写一行日志——脚本右键
    // 它、点菜单里的项，再拿日志核对剪切/复制/粘贴/撤销真的改了正文。
    void showTextBoxDemo() {
        textBox_ = jewel::Ref<jewel::TextBox>(
            new jewel::TextBox("右键菜单：剪切、复制、粘贴、全选"));
        textSubscription_ = textBox_->observeProperty(
            jewel::TextBox::TextKey,
            [](const std::string& text) {
                jewel::log(jewel::LogLevel::Info, "textbox text: " + text);
            });
        window_ = jewel::Ref<jewel::Window>(
            new jewel::Window(jewel::WindowOptions{.title = "JewelUI 文本框右键菜单",
                                                   .width = 480.0f,
                                                   .height = 160.0f}));
        window_->content(textBox_);
        window_->show();
        jewel::log(jewel::LogLevel::Info, "textbox demo shown; close it to exit");
    }

    // 下拉选择框的核对页：一个字段，选中项一变就写一行日志——脚本点开菜单、选一行、
    // 再按方向键，拿日志核对选中项真的换了。
    void showComboBoxDemo() {
        window_ = jewel::Ref<jewel::Window>(
            new jewel::Window(jewel::WindowOptions{.title = "JewelUI 下拉选择框",
                                                   .width = 360.0f,
                                                   .height = 96.0f}));
        window_->content(jewel::Element(
            jewel::Column().padding(jewel::Thickness::all(24.0f)).children({
                jewel::Element(jewel::ComboBox())
                    .withProperty(jewel::ComboBox::ItemsKey,
                                  std::vector<std::string>{"列表", "网格", "紧凑"})
                    .withProperty(jewel::ComboBox::PlaceholderKey, std::string("请选择…"))
                    .withProperty(jewel::Widget::MaxWidthKey, 240.0f)
                    .withProperty(jewel::Widget::MaxHeightKey, 40.0f)
                    .withProperty(jewel::Widget::HorizontalAlignmentKey,
                                  jewel::HorizontalAlignment::Left)
                    .withBinding(jewel::ComboBox::SelectedIndexKey,
                                 jewel::bindTwoWay(comboIndex_))
                    .withCommand(jewel::Command([this] {
                        jewel::log(jewel::LogLevel::Info,
                                   "combobox selection: " +
                                       std::to_string(comboIndex_.get()));
                    })),
            })));
        window_->show();
        jewel::log(jewel::LogLevel::Info, "combobox demo shown; close it to exit");
    }

    bool dark_ = false;
    bool tooltipDemo_ = false;
    bool menuDemo_ = false;
    bool attachDemo_ = false;
    bool textBoxDemo_ = false;
    bool comboBoxDemo_ = false;
    // 下拉选择框演示绑定的下标：命令里读它写日志（双向绑定先写、命令后跑）。
    jewel::Property<int> comboIndex_{-1};
    jewel::Ref<jewel::Window> window_;
    jewel::Ref<GalleryPage> page_;
    jewel::Ref<jewel::Popup> popup_;
    jewel::Ref<jewel::Menu> menu_;
    jewel::Ref<jewel::Popup> menuPopup_;
    jewel::Ref<jewel::Button> attachButton_;
    jewel::Ref<jewel::Menu> attachMenu_;
    jewel::Ref<jewel::Menu> attachSubmenu_;
    jewel::Ref<jewel::TextBox> textBox_;
    jewel::Subscription textSubscription_;
};

int main(int argc, char* argv[]) {
    return jewel::Application::run<GalleryApp>(argc, argv);
}