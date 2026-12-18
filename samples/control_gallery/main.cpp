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
#include <jewel/ui/controls/badge.hpp>
#include <jewel/ui/controls/dialog.hpp>
#include <jewel/ui/controls/dock.hpp>
#include <jewel/ui/controls/fab.hpp>
#include <jewel/ui/controls/icon_button.hpp>
#include <jewel/ui/controls/menu.hpp>
#include <jewel/ui/controls/search_box.hpp>
#include <jewel/ui/controls/navigation_view.hpp>
#include <jewel/ui/controls/snackbar.hpp>
#include <jewel/ui/controls/split_view.hpp>
#include <jewel/ui/controls/title_bar.hpp>
#include <jewel/ui/controls/tooltip.hpp>
#include <jewel/ui/snackbar_service.hpp>
#include <jewel/ui/tooltip_service.hpp>
#include <jewel/ui/popup.hpp>

#include <chrono>
#include <optional>
#include <string>
#include <utility>

class GalleryPage final : public jewel::Component {
public:
    explicit GalleryPage(jewel::Dispatcher& dispatcher) : Component(dispatcher) {
        // 按钮上的菜单：同一个实例随每次声明式重建交给新元素（`Widget::FlyoutKey` 是
        // 属性，会穿过 `Element` 快照），因此重建不会把菜单变成第二个。
        state_.viewMenu = jewel::Ref<jewel::Menu>(new jewel::Menu(dispatcher));
        // "布局"那一行的下一级：子菜单是另一个 `Menu`，展开时是浮层里的浮层（父菜单不会
        // 因为焦点交给子菜单而消失，选中叶子项之后整条链一起收起）。
        state_.viewSubmenu = jewel::Ref<jewel::Menu>(new jewel::Menu(dispatcher));
        // 行由 `State` 声明成 `MenuItem` 控件：勾选/单选标记跟着状态走，每一行选中之后做什么
        // 写在它自己的 `command()` 上。菜单不是在放样子——选一项就改一次状态。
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
        state_.onRange = [this] {
            // 范围滑杆的两个值已由双向绑定写入；重建会刷新读取它们的标签。
            setState([] {});
        };
        state_.onCount = [this] {
            // 数字输入框的值已由双向绑定写入；重建会刷新读取它的标签。
            setState([] {});
        };
        state_.onTab = [this] {
            // 标签控件的选中下标已由双向绑定写入；重建会刷新读取它的标签。
            setState([] {});
        };
        state_.onSelect = [this] {
            // 列表项的选中态写进页面状态；重建后各行的 `SelectedKey` 才跟着变。
            setState([] {});
        };
        state_.onMenuAction = [this] {
            // 菜单刚把状态写掉：菜单自己的 `MenuItem` 勾选标记重新声明一遍（`Menu::items()`
            // 会重排尺寸与绘制，下一次打开就是新的标记），页面也按新状态重建一次。
            refreshViewMenu();
            setState([] {});
        };
        state_.onComboPick = [this] {
            // 下拉框刚把新下标写进双向绑定；重建会刷新右边那行标签。
            setState([] {});
        };
        state_.onOpenDialog = [this] {
            // 页面不持有窗口：打开对话框这件事交给应用外壳。
            if (onOpenDialogRequest) {
                onOpenDialogRequest();
            }
        };
    }

    /// 页面里"打开对话框"按钮提出请求时调用（应用外壳负责开、收与记日志）。
    std::function<void()> onOpenDialogRequest;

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

namespace {

jewel::Ref<jewel::MenuItem> makeMenuItem(std::string label) {
    return jewel::Ref<jewel::MenuItem>(new jewel::MenuItem(std::move(label)));
}

jewel::Ref<jewel::MenuItem> makeMenuHeading(std::string label) {
    jewel::Ref<jewel::MenuItem> item = makeMenuItem(std::move(label));
    item->kind(jewel::MenuItemKind::Heading);
    return item;
}

jewel::Ref<jewel::MenuItem> makeMenuSeparator() {
    jewel::Ref<jewel::MenuItem> item(new jewel::MenuItem());
    item->kind(jewel::MenuItemKind::Separator);
    return item;
}

// 对话框结果的名字：演示页的日志与探针核对都认这几个词。
const char* dialogResultName(jewel::DialogResult result) noexcept {
    switch (result) {
    case jewel::DialogResult::None:
        return "None";
    case jewel::DialogResult::OK:
        return "OK";
    case jewel::DialogResult::Cancel:
        return "Cancel";
    case jewel::DialogResult::Yes:
        return "Yes";
    case jewel::DialogResult::No:
        return "No";
    case jewel::DialogResult::Retry:
        return "Retry";
    case jewel::DialogResult::Ignore:
        return "Ignore";
    }
    return "None";
}

const char* snackbarResultName(jewel::SnackbarResult result) noexcept {
    switch (result) {
    case jewel::SnackbarResult::None:
        return "None";
    case jewel::SnackbarResult::Dismissed:
        return "Dismissed";
    case jewel::SnackbarResult::Action:
        return "Action";
    case jewel::SnackbarResult::TimedOut:
        return "TimedOut";
    case jewel::SnackbarResult::Replaced:
        return "Replaced";
    case jewel::SnackbarResult::Cancelled:
        return "Cancelled";
    }
    return "None";
}

} // namespace

class GalleryApp final : public jewel::Application {
protected:
    void onConfigure(jewel::CommandLine& cli, jewel::ApplicationOptions& options) override {
        cli.setUsage("[选项]");
        cli.addOption({.name = "--dark", .help = "深色主题"});
        cli.addOption({.name = "--tooltip", .help = "启动时在固定锚点打开一个透明提示条"});
        cli.addOption({.name = "--tooltips", .help = "放两个带附加提示条的按钮，悬停/聚焦查看"});
        cli.addOption({.name = "--menu", .help = "启动时在固定锚点打开一个键盘可操作的菜单"});
        cli.addOption(
            {.name = "--attach", .help = "只放一个挂了浮层的按钮，核对三条触发路径"});
        cli.addOption({.name = "--textbox",
                       .help = "只放一个预填文字的文本框，核对默认右键菜单"});
        cli.addOption({.name = "--combobox",
                       .help = "只放一个下拉选择框，核对展开、选择与键盘"});
        cli.addOption({.name = "--dialog",
                       .help = "只放一个按钮，点开窗口内对话框，核对动作、Esc 与遮罩"});
        cli.addOption({.name = "--modal-dialog",
                       .help = "放一个按钮，点开独立的模态对话框窗口，核对模态与结果"});
        cli.addOption({.name = "--snackbar",
                       .help = "显示底部消息条，核对动作、关闭、自动收起与外观"});
        cli.addOption({.name = "--fab",
                       .help = "展示四种尺寸与配色变体的 FAB，核对形状、阴影与状态层"});
        cli.addOption({.name = "--badge",
                       .help = "展示小徽标、大徽标与叠在图标按钮上的徽标"});
        cli.addOption({.name = "--titlebar",
                       .help = "无系统标题栏窗口，展示自绘标题栏与窗口按钮"});
        cli.addOption({.name = "--splitview",
                       .help = "展示 SplitView：四种模式、左右贴靠、遮罩与开合动画"});
        cli.addOption({.name = "--searchbox",
                       .help = "展示 SearchBox：填入/清除文本、提交回调与描边变体"});
        cli.addOption({.name = "--navigationview",
                       .help = "展示 NavigationView：自适应面板、条目选中、搜索框与浮层遮罩"});
        dark_ = cli.has("--dark");
        tooltipDemo_ = cli.has("--tooltip");
        tooltipServiceDemo_ = cli.has("--tooltips");
        menuDemo_ = cli.has("--menu");
        attachDemo_ = cli.has("--attach");
        textBoxDemo_ = cli.has("--textbox");
        comboBoxDemo_ = cli.has("--combobox");
        dialogDemo_ = cli.has("--dialog");
        modalDialogDemo_ = cli.has("--modal-dialog");
        snackbarDemo_ = cli.has("--snackbar");
        fabDemo_ = cli.has("--fab");
        badgeDemo_ = cli.has("--badge");
        titleBarDemo_ = cli.has("--titlebar");
        splitViewDemo_ = cli.has("--splitview");
        searchBoxDemo_ = cli.has("--searchbox");
        navigationViewDemo_ = cli.has("--navigationview");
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
        if (dialogDemo_) {
            showDialogDemo();
            return;
        }
        if (modalDialogDemo_) {
            showModalDialogDemo();
            return;
        }
        if (snackbarDemo_) {
            showSnackbarDemo();
            return;
        }
        if (fabDemo_) {
            showFabDemo();
            return;
        }
        if (badgeDemo_) {
            showBadgeDemo();
            return;
        }
        if (titleBarDemo_) {
            showTitleBarDemo();
            return;
        }
        if (splitViewDemo_) {
            showSplitViewDemo();
            return;
        }
        if (searchBoxDemo_) {
            showSearchBoxDemo();
            return;
        }
        if (navigationViewDemo_) {
            showNavigationViewDemo();
            return;
        }
        if (tooltipServiceDemo_) {
            showTooltipServiceDemo();
            return;
        }

        page_ = jewel::Ref<GalleryPage>(new GalleryPage(jewel::Dispatcher::current()));
        page_->onOpenDialogRequest = [this] { showPageDialog(); };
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
            jewel::Ref<jewel::MenuItem> copy(new jewel::MenuItem("复制"));
            copy->shortcut("Ctrl+C");
            jewel::Ref<jewel::MenuItem> paste(new jewel::MenuItem("粘贴"));
            paste->shortcut("Ctrl+V");
            paste->icon(gallery::listIcon());
            jewel::Ref<jewel::MenuItem> grid(new jewel::MenuItem("显示网格"));
            grid->mark(jewel::MenuMark::Check);
            jewel::Ref<jewel::MenuItem> sidebar(new jewel::MenuItem("侧栏"));
            sidebar->mark(jewel::MenuMark::Radio);
            jewel::Ref<jewel::MenuItem> remove(new jewel::MenuItem("删除"));
            remove->enabled(false);
            remove->icon(gallery::infoIcon());
            jewel::Ref<jewel::MenuItem> properties(new jewel::MenuItem("属性"));
            properties->icon(gallery::infoIcon());
            menu_->items({makeMenuHeading("编辑"), copy, paste, makeMenuSeparator(), grid,
                          sidebar, remove, properties});
            menuPopup_ = jewel::Ref<jewel::Popup>(new jewel::Popup(*window_));
            // 回调里只留浮层的裸指针：否则"浮层 → 菜单 → 回调 → 浮层"绕成一个环。
            jewel::Popup* popup = menuPopup_.get();
            jewel::Menu* menu = menu_.get();
            menu_->onActivate([popup, menu](std::size_t index) {
                const auto& items = menu->items();
                const std::string label = index < items.size() && items[index] != nullptr
                                              ? items[index]->label()
                                              : std::string{};
                jewel::log(jewel::LogLevel::Info, "menu: " + label);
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
        jewel::Ref<jewel::MenuItem> list(new jewel::MenuItem("列表"));
        list->mark(jewel::MenuMark::Radio);
        jewel::Ref<jewel::MenuItem> grid(new jewel::MenuItem("网格"));
        grid->mark(jewel::MenuMark::Check);
        jewel::Ref<jewel::MenuItem> compact(new jewel::MenuItem("紧凑"));
        attachSubmenu_->items({list, grid, compact});
        jewel::Menu* submenu = attachSubmenu_.get();
        attachSubmenu_->onActivate([submenu](std::size_t index) {
            const auto& items = submenu->items();
            const std::string label = index < items.size() && items[index] != nullptr
                                          ? items[index]->label()
                                          : std::string{};
            jewel::log(jewel::LogLevel::Info, "attach submenu: " + label);
        });
        jewel::Ref<jewel::MenuItem> layout(new jewel::MenuItem("布局"));
        layout->icon(gallery::listIcon());
        layout->submenu(jewel::Ref<jewel::Widget>(attachSubmenu_));
        jewel::Ref<jewel::MenuItem> listEntry(new jewel::MenuItem("列表"));
        listEntry->mark(jewel::MenuMark::Radio);
        jewel::Ref<jewel::MenuItem> gridEntry(new jewel::MenuItem("网格"));
        gridEntry->mark(jewel::MenuMark::Check);
        jewel::Ref<jewel::MenuItem> info(new jewel::MenuItem("属性"));
        info->shortcut("Alt+Enter");
        info->icon(gallery::infoIcon());
        attachMenu_->items({makeMenuHeading("视图"), layout, listEntry, gridEntry,
                            makeMenuHeading("其他"), info});
        jewel::Menu* menu = attachMenu_.get();
        attachMenu_->onActivate([menu](std::size_t index) {
            const auto& items = menu->items();
            const std::string label = index < items.size() && items[index] != nullptr
                                          ? items[index]->label()
                                          : std::string{};
            jewel::log(jewel::LogLevel::Info, "attach menu: " + label);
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

    // 画廊页的对话框：结果写一行日志；关闭之后页面重建一次（`setState` 顺手刷新它）。
    void showPageDialog() {
        jewel::Ref<jewel::Dialog> dialog(new jewel::Dialog(jewel::Dispatcher::current()));
        dialog->title("删除记录");
        dialog->message("删除之后无法恢复，确定继续吗？");
        dialog->actions({jewel::DialogAction{"取消", jewel::DialogResult::Cancel},
                         jewel::DialogAction{"删除", jewel::DialogResult::OK}});
        dialog->onClosed([this](jewel::DialogResult result) {
            jewel::log(jewel::LogLevel::Info,
                       std::string("dialog result: ") + dialogResultName(result));
            page_->setState([] {});
        });
        window_->presentDialog(dialog);
    }

    // 对话框的核对页：一个按钮负责打开，结果写一行日志——脚本点按钮、点动作 / Esc /
    // 点遮罩 / Tab+Enter，拿日志核对结果，也核对模态（开着的时候底下按钮收不到点击）。
    void showDialogDemo() {
        window_ = jewel::Ref<jewel::Window>(
            new jewel::Window(jewel::WindowOptions{.title = "JewelUI 对话框",
                                                   .width = 480.0f,
                                                   .height = 320.0f}));
        window_->content(jewel::Element(
            jewel::Column().padding(jewel::Thickness::all(24.0f)).children({
                jewel::Element(jewel::Button("打开对话框"))
                    .withProperty(jewel::Widget::MaxWidthKey, 180.0f)
                    .withProperty(jewel::Widget::MaxHeightKey, 40.0f)
                    .withProperty(jewel::Widget::HorizontalAlignmentKey,
                                  jewel::HorizontalAlignment::Left)
                    .withCommand(jewel::Command([this] {
                        jewel::log(jewel::LogLevel::Info, "dialog demo button clicked");
                        openDialogDemoDialog();
                    })),
            })));
        window_->show();
        jewel::log(jewel::LogLevel::Info, "dialog demo shown; close it to exit");
    }

    void openDialogDemoDialog() {
        jewel::Ref<jewel::Dialog> dialog(new jewel::Dialog(jewel::Dispatcher::current()));
        dialog->title("删除记录");
        dialog->message("删除之后无法恢复，确定继续吗？");
        dialog->actions({jewel::DialogAction{"取消", jewel::DialogResult::Cancel},
                         jewel::DialogAction{"删除", jewel::DialogResult::OK}});
        dialog->onClosed([this](jewel::DialogResult result) {
            jewel::log(jewel::LogLevel::Info,
                       std::string("dialog demo result: ") + dialogResultName(result));
        });
        window_->presentDialog(dialog);
    }

    // 模态对话框窗口的核对页：所有者窗口里只有一个按钮，点开一个独立的对话框窗口
    // （`showDialogAsync()`）——所有者在对话框开着期间被禁用输入，关闭之后恢复。
    void showModalDialogDemo() {
        window_ = jewel::Ref<jewel::Window>(
            new jewel::Window(jewel::WindowOptions{.title = "JewelUI 模态对话框演示",
                                                   .width = 480.0f,
                                                   .height = 320.0f}));
        window_->content(jewel::Element(
            jewel::Column().padding(jewel::Thickness::all(24.0f)).children({
                jewel::Element(jewel::Button("打开模态对话框"))
                    .withProperty(jewel::Widget::MaxWidthKey, 180.0f)
                    .withProperty(jewel::Widget::MaxHeightKey, 40.0f)
                    .withProperty(jewel::Widget::HorizontalAlignmentKey,
                                  jewel::HorizontalAlignment::Left)
                    .withCommand(jewel::Command([this] {
                        jewel::log(jewel::LogLevel::Info, "modal demo button clicked");
                        modalTask_.emplace(openModalDialogWindow());
                    })),
            })));
        window_->show();
        jewel::log(jewel::LogLevel::Info, "modal dialog demo shown; close it to exit");
    }

    // 消息条的核对页：启动即显示一条定时消息，页面上的按钮可再触发短消息、手动关闭
    // 的长消息与连续排队的三条消息；结果与自动收起都写日志。
    void showSnackbarDemo() {
        window_ = jewel::Ref<jewel::Window>(
            new jewel::Window(jewel::WindowOptions{.title = "JewelUI 消息条",
                                                   .width = 640.0f,
                                                   .height = 400.0f}));
        window_->content(jewel::Element(
            jewel::Column().padding(jewel::Thickness::all(24.0f)).children({
                jewel::Element(jewel::Button("显示消息条"))
                    .withProperty(jewel::Widget::MaxWidthKey, 180.0f)
                    .withProperty(jewel::Widget::MaxHeightKey, 40.0f)
                    .withProperty(jewel::Widget::HorizontalAlignmentKey,
                                  jewel::HorizontalAlignment::Left)
                    .withCommand(jewel::Command([this] {
                        showSnackbarDemoMessage("已保存更改", false);
                    })),
                jewel::Element(jewel::Button("显示双行消息条"))
                    .withProperty(jewel::Widget::MaxWidthKey, 220.0f)
                    .withProperty(jewel::Widget::MaxHeightKey, 40.0f)
                    .withProperty(jewel::Widget::HorizontalAlignmentKey,
                                  jewel::HorizontalAlignment::Left)
                    .withCommand(jewel::Command([this] {
                        showSnackbarDemoMessage(
                            "这是一条较长的消息文字，用来在消息条里折成两行并保持动作按钮在右侧居中",
                            true);
                    })),
                jewel::Element(jewel::Button("连续三条消息"))
                    .withProperty(jewel::Widget::MaxWidthKey, 180.0f)
                    .withProperty(jewel::Widget::MaxHeightKey, 40.0f)
                    .withProperty(jewel::Widget::HorizontalAlignmentKey,
                                  jewel::HorizontalAlignment::Left)
                    .withCommand(jewel::Command([this] {
                        for (int index = 1; index <= 3; ++index) {
                            jewel::SnackbarRequest request;
                            request.message = "排队消息 " + std::to_string(index);
                            request.duration = std::chrono::milliseconds(1200);
                            request.onClosed = [index](jewel::SnackbarResult result) {
                                jewel::log(jewel::LogLevel::Info,
                                           "snackbar queue " + std::to_string(index) +
                                               " result: " + snackbarResultName(result));
                            };
                            jewel::Application::current().snackbarService().show(
                                std::move(request), window_.get());
                        }
                    })),
            })));
        window_->show();
        showSnackbarDemoMessage("已保存更改", false);
        jewel::log(jewel::LogLevel::Info, "snackbar demo shown; close it to exit");
    }

    void showSnackbarDemoMessage(std::string text, bool withAction) {
        jewel::SnackbarRequest request;
        request.message = std::move(text);
        if (withAction) {
            request.actionLabel = "撤销";
            request.onAction = jewel::Command(
                [] { jewel::log(jewel::LogLevel::Info, "snackbar action: undo"); });
            request.closeIcon = true;
            request.timeout = jewel::SnackbarTimeout::Indefinite;
        } else {
            request.duration = std::chrono::milliseconds(4000);
        }
        request.onClosed = [](jewel::SnackbarResult result) {
            jewel::log(jewel::LogLevel::Info,
                       std::string("snackbar result: ") + snackbarResultName(result));
        };
        jewel::Application::current().snackbarService().show(std::move(request), window_.get());
    }

    // FAB 核对页：四种尺寸/形态与四种配色各放一只，另放一只禁用态。
    void showFabDemo() {
        window_ = jewel::Ref<jewel::Window>(
            new jewel::Window(jewel::WindowOptions{.title = "JewelUI FAB",
                                                   .width = 640.0f,
                                                   .height = 360.0f}));
        const jewel::SvgDocument icon = gallery::iconDocument();
        const jewel::Element iconElement = jewel::Element(jewel::VectorImage(icon));
        const auto place = [](jewel::Element element) {
            return element
                .withProperty(jewel::Widget::HorizontalAlignmentKey,
                              jewel::HorizontalAlignment::Left)
                .withProperty(jewel::Widget::VerticalAlignmentKey,
                              jewel::VerticalAlignment::Center);
        };
        const auto logClick = [](std::string name) {
            return [name = std::move(name)](const jewel::RoutedEventArgs&) {
                jewel::log(jewel::LogLevel::Info, "fab clicked: " + name);
            };
        };
        jewel::Fab small(iconElement);
        small.size(jewel::style::FabSize::Small)
            .variant("primary")
            .onClick(logClick("small"));
        jewel::Fab regular(iconElement);
        regular.size(jewel::style::FabSize::Regular)
            .variant("secondary")
            .onClick(logClick("regular"));
        jewel::Fab large(iconElement);
        large.size(jewel::style::FabSize::Large)
            .variant("tertiary")
            .onClick(logClick("large"));
        jewel::Fab extended(iconElement, "Compose");
        extended.variant("primary").onClick(logClick("extended"));
        jewel::Fab labelOnly("Reroute");
        labelOnly.variant("surface").onClick(logClick("label-only"));
        jewel::Fab disabled(iconElement, "Disabled");
        disabled.variant("primary").enabled(false);
        window_->content(jewel::Element(
            jewel::Column().spacing(24.0f).padding(jewel::Thickness::all(24.0f)).children({
                jewel::Row().spacing(24.0f).children({
                    place(jewel::Element(std::move(small))),
                    place(jewel::Element(std::move(regular))),
                    place(jewel::Element(std::move(large))),
                }),
                jewel::Row().spacing(24.0f).children({
                    place(jewel::Element(std::move(extended))),
                    place(jewel::Element(std::move(labelOnly))),
                    place(jewel::Element(std::move(disabled))),
                }),
            })));
        window_->show();
        jewel::log(jewel::LogLevel::Info, "fab demo shown; close it to exit");
    }

    // 徽标核对页：上排独立小徽标/大徽标，下排叠在图标按钮右上角的徽标。
    void showBadgeDemo() {
        window_ = jewel::Ref<jewel::Window>(
            new jewel::Window(jewel::WindowOptions{.title = "JewelUI Badge",
                                                   .width = 520.0f,
                                                   .height = 240.0f}));
        const jewel::Element iconElement =
            jewel::Element(jewel::VectorImage(gallery::iconDocument()));
        const auto place = [](jewel::Element element) {
            return element
                .withProperty(jewel::Widget::HorizontalAlignmentKey,
                              jewel::HorizontalAlignment::Left)
                .withProperty(jewel::Widget::VerticalAlignmentKey,
                              jewel::VerticalAlignment::Center);
        };
        const auto badgedIcon = [&iconElement](std::string text) {
            jewel::IconButton button;
            button.content(iconElement);
            button.onClick([](const jewel::RoutedEventArgs&) {
                jewel::log(jewel::LogLevel::Info, "badged icon clicked");
            });
            return jewel::Badge::attach(jewel::Element(std::move(button)),
                                        jewel::BadgeOptions{.text = std::move(text)});
        };
        jewel::Badge small;
        jewel::Badge digit("3");
        jewel::Badge twoDigits("12");
        jewel::Badge overflow("99+");
        jewel::Badge maxOverflow("999+");
        window_->content(jewel::Element(
            jewel::Column().spacing(24.0f).padding(jewel::Thickness::all(24.0f)).children({
                jewel::Row().spacing(20.0f).children({
                    place(jewel::Element(std::move(small))),
                    place(jewel::Element(std::move(digit))),
                    place(jewel::Element(std::move(twoDigits))),
                    place(jewel::Element(std::move(overflow))),
                    place(jewel::Element(std::move(maxOverflow))),
                }),
                jewel::Row().spacing(24.0f).children({
                    place(badgedIcon("3")),
                    place(badgedIcon("")),
                    place(badgedIcon("99+")),
                }),
            })));
        window_->show();
        jewel::log(jewel::LogLevel::Info, "badge demo shown; close it to exit");
    }

    // 标题栏核对页：无系统标题栏窗口，顶部是自绘 TitleBar，其余区域是内容。
    void showTitleBarDemo() {
        jewel::WindowOptions options;
        options.title = "JewelUI 标题栏";
        options.width = 640.0f;
        options.height = 420.0f;
        options.mode = jewel::WindowMode::TitleBarless;
        window_ = jewel::Ref<jewel::Window>(new jewel::Window(options));

        jewel::TitleBar titleBar(jewel::Dispatcher::current());
        jewel::Element body = jewel::Element(
            jewel::Column().spacing(12.0f).padding(jewel::Thickness::all(24.0f)).children({
                jewel::Element(jewel::TextBlock("拖动标题栏移动窗口，双击最大化/还原，右键打开系统菜单。")),
                jewel::Element(jewel::TextBlock("右上角依次是最小化、最大化/还原与关闭按钮。")),
            }));
        window_->content(jewel::Element(
            jewel::Dock().children({
                jewel::Dock::dock(jewel::Element(std::move(titleBar)), jewel::DockSide::Top),
                jewel::Dock::dock(std::move(body), jewel::DockSide::Fill),
            })));
        window_->show();
        jewel::log(jewel::LogLevel::Info, "title bar demo shown; close it to exit");
    }

    // SplitView 核对页：面板里是导航列表，内容区可切换模式、贴靠侧与开合。
    void showSplitViewDemo() {
        window_ = jewel::Ref<jewel::Window>(
            new jewel::Window(jewel::WindowOptions{.title = "JewelUI SplitView",
                                                   .width = 760.0f,
                                                   .height = 480.0f}));
        const auto modeButton = [this](std::string label, jewel::SplitViewMode mode) {
            return jewel::Element(jewel::Button(std::move(label)))
                .withProperty(jewel::Button::VariantKey, std::string("tonal"))
                .withCommand(jewel::Command([this, mode] { splitMode_.set(mode); }));
        };
        jewel::List navigation;
        navigation
            .source(jewel::rowsSource({
                jewel::Element(jewel::ListItem("收件箱").trailingText("24")).withKey("inbox"),
                jewel::Element(jewel::ListItem("已发送")).withKey("sent"),
                jewel::Element(jewel::ListItem("草稿").supportingText("3 封待发"))
                    .withKey("drafts"),
                jewel::Element(jewel::ListItem("废纸篓")).withKey("trash"),
            }))
            .selectedIndex(0)
            .onActivated([this](std::size_t index) {
                jewel::log(jewel::LogLevel::Info,
                           "splitview pane row: " + std::to_string(index));
            });
        jewel::Element pane = jewel::Element(
            jewel::Column().spacing(8.0f).padding(jewel::Thickness::all(12.0f)).children({
                jewel::Element(jewel::TextBlock("导航"))
                    .withProperty(jewel::TextBlock::TypeScaleKey,
                                  jewel::style::TypeScale::TitleMedium),
                jewel::Element(std::move(navigation)),
            }));
        jewel::Element content = jewel::Element(
            jewel::Column().spacing(12.0f).padding(jewel::Thickness::all(24.0f)).children({
                jewel::Element(jewel::TextBlock("SplitView"))
                    .withProperty(jewel::TextBlock::TypeScaleKey,
                                  jewel::style::TypeScale::TitleLarge),
                jewel::Element(jewel::TextBlock(
                                   "浮层模式下点击遮罩或按 Esc 收起面板；内嵌模式下内容区为面板让位。"))
                    .withProperty(jewel::TextBlock::TypeScaleKey,
                                  jewel::style::TypeScale::BodyMedium),
                jewel::Row().spacing(8.0f).children({
                    jewel::Element(jewel::Button("切换面板"))
                        .withCommand(jewel::Command([this] {
                            splitPaneOpen_.set(!splitPaneOpen_.get());
                        })),
                    modeButton("Overlay", jewel::SplitViewMode::Overlay),
                    modeButton("Inline", jewel::SplitViewMode::Inline),
                    modeButton("CompactOverlay", jewel::SplitViewMode::CompactOverlay),
                    modeButton("CompactInline", jewel::SplitViewMode::CompactInline),
                }),
                jewel::Row().spacing(8.0f).children({
                    jewel::Element(jewel::Button("切换贴靠侧"))
                        .withProperty(jewel::Button::VariantKey, std::string("text"))
                        .withCommand(jewel::Command([this] {
                            splitPlacement_.set(
                                splitPlacement_.get() == jewel::SplitViewPanePlacement::Left
                                    ? jewel::SplitViewPanePlacement::Right
                                    : jewel::SplitViewPanePlacement::Left);
                        })),
                }),
            }));
        window_->content(jewel::Element(
            jewel::SplitView()
                .pane(std::move(pane))
                .content(std::move(content))
                .onPaneOpenChanged([this](bool open) {
                    splitPaneOpen_.set(open);
                    jewel::log(jewel::LogLevel::Info,
                               std::string("splitview pane open: ") + (open ? "true" : "false"));
                }))
                             .withBinding(jewel::SplitView::ModeKey, jewel::bind(splitMode_))
                             .withBinding(jewel::SplitView::IsPaneOpenKey,
                                          jewel::bind(splitPaneOpen_))
                             .withBinding(jewel::SplitView::PanePlacementKey,
                                          jewel::bind(splitPlacement_)));
        window_->show();
        jewel::log(jewel::LogLevel::Info, "split view demo shown; close it to exit");
    }

    // SearchBox 核对页：填入文字看清除按钮出现，回车提交，Esc 清空。
    void showSearchBoxDemo() {
        window_ = jewel::Ref<jewel::Window>(
            new jewel::Window(jewel::WindowOptions{.title = "JewelUI SearchBox",
                                                   .width = 480.0f,
                                                   .height = 280.0f}));
        jewel::SearchBox filled;
        filled.placeholder("输入关键词，回车提交").onSubmit([](const std::string& text) {
            jewel::log(jewel::LogLevel::Info, "searchbox submitted: " + text);
        });
        jewel::SearchBox outlined;
        outlined.placeholder("描边变体 Outlined").variant("outlined");
        window_->content(jewel::Element(
            jewel::Column().spacing(16.0f).padding(jewel::Thickness::all(24.0f)).children({
                jewel::Element(jewel::TextBlock("SearchBox"))
                    .withProperty(jewel::TextBlock::TypeScaleKey,
                                  jewel::style::TypeScale::TitleLarge),
                jewel::Element(std::move(filled))
                    .withProperty(jewel::Widget::MinWidthKey, 360.0f)
                    .withProperty(jewel::Widget::MaxWidthKey, 360.0f)
                    .withProperty(jewel::Widget::HorizontalAlignmentKey,
                                  jewel::HorizontalAlignment::Left)
                    .withBinding(jewel::SearchBox::TextKey, jewel::bindTwoWay(searchQuery_)),
                jewel::Element(std::move(outlined))
                    .withProperty(jewel::Widget::MinWidthKey, 360.0f)
                    .withProperty(jewel::Widget::MaxWidthKey, 360.0f)
                    .withProperty(jewel::Widget::HorizontalAlignmentKey,
                                  jewel::HorizontalAlignment::Left),
                jewel::Element(jewel::TextBlock())
                    .withProperty(jewel::TextBlock::TypeScaleKey,
                                  jewel::style::TypeScale::BodyMedium)
                    .withProperty(jewel::Widget::HorizontalAlignmentKey,
                                  jewel::HorizontalAlignment::Left)
                    .withBinding(jewel::TextBlock::TextKey, jewel::bind(searchQuery_)),
            })));
        window_->show();
        jewel::log(jewel::LogLevel::Info, "search box demo shown; close it to exit");
    }

    // NavigationView 核对页：窄窗口自动切到图标栏/浮层，点击条目切换选中。
    void showNavigationViewDemo() {
        window_ = jewel::Ref<jewel::Window>(
            new jewel::Window(jewel::WindowOptions{.title = "JewelUI NavigationView",
                                                   .width = 1080.0f,
                                                   .height = 680.0f}));
        const auto makeItem = [](std::string text, jewel::style::StandardIcon icon) {
            jewel::Ref<jewel::ListItem> item(new jewel::ListItem(std::move(text)));
            item->content(jewel::Ref<jewel::Widget>(
                new jewel::VectorImage(jewel::style::standardIcon(icon))));
            return item;
        };
        jewel::Ref<jewel::ListItem> home = makeItem("主页", jewel::style::StandardIcon::Home);
        jewel::Ref<jewel::ListItem> files =
            makeItem("文件", jewel::style::StandardIcon::Folder);
        jewel::Ref<jewel::ListItem> settings =
            makeItem("设置", jewel::style::StandardIcon::Settings);
        jewel::NavigationView navigation;
        navigation.paneDisplayMode(jewel::NavigationViewPaneDisplayMode::Auto)
            .paneHeader(jewel::Element(jewel::TextBlock("JewelUI")))
            .paneFooter(jewel::Element(jewel::TextBlock("NavigationView")))
            .header(jewel::Element(jewel::TextBlock("主页")))
            .content(jewel::Element(
                jewel::Column()
                    .spacing(12.0f)
                    .padding(jewel::Thickness::all(24.0f))
                    .children({
                        jewel::Element(jewel::TextBlock("NavigationView"))
                            .withProperty(jewel::TextBlock::TypeScaleKey,
                                          jewel::style::TypeScale::TitleLarge),
                        jewel::Element(jewel::TextBlock(
                            "窄窗口自动切换为图标窄栏或浮层；点击面板按钮、遮罩或按 Esc 收起。"))
                            .withProperty(jewel::TextBlock::TypeScaleKey,
                                          jewel::style::TypeScale::BodyMedium),
                    })))
            .searchVisible(true)
            .searchPlaceholder("搜索")
            .items({home, files})
            .footerItems({settings})
            .selectedIndex(0)
            .onSelectionChanged([](int index) {
                jewel::log(jewel::LogLevel::Info,
                           "navigationview selection: " + std::to_string(index));
            })
            .onSearchSubmitted([](const std::string& text) {
                jewel::log(jewel::LogLevel::Info, "navigationview search: " + text);
            });
        window_->content(jewel::Element(std::move(navigation)));
        window_->show();
        jewel::log(jewel::LogLevel::Info, "navigation view demo shown; close it to exit");
    }

    // 提示条服务的核对页：两只按钮分别用悬停与焦点触发附加提示条。
    void showTooltipServiceDemo() {
        window_ = jewel::Ref<jewel::Window>(
            new jewel::Window(jewel::WindowOptions{.title = "JewelUI 提示条服务",
                                                   .width = 480.0f,
                                                   .height = 240.0f}));
        window_->content(jewel::Element(
            jewel::Column().padding(jewel::Thickness::all(24.0f)).children({
                jewel::TooltipService::attach(
                    jewel::Element(jewel::Button("悬停查看提示")),
                    jewel::TooltipOptions{.text = "保存文件（悬停触发）",
                                          .placement = jewel::PopupPlacement::Above,
                                          .trigger = jewel::TooltipTrigger::Hover,
                                          .showDelay = std::chrono::milliseconds(400)}),
                jewel::TooltipService::attach(
                    jewel::Element(jewel::Button("聚焦查看提示")),
                    jewel::TooltipOptions{
                        .text = "键盘焦点提示（2 秒后自动收起）",
                        .placement = jewel::PopupPlacement::Right,
                        .trigger = jewel::TooltipTrigger::HoverOrFocus,
                        .showDelay = std::chrono::milliseconds(200),
                        .duration = std::chrono::milliseconds(2000)}),
            })));
        window_->show();
        jewel::log(jewel::LogLevel::Info, "tooltip demo shown; close it to exit");
    }

    // 打开模态对话框窗口并等待结果：协程里的局部 `Ref` 让对话框窗口活到关闭为止。
    jewel::Task<void> openModalDialogWindow() {
        jewel::Ref<jewel::Window> dialog(new jewel::Window(
            jewel::WindowOptions{.title = "JewelUI 模态对话框",
                                 .width = 360.0f,
                                 .height = 180.0f}));
        jewel::Window* dialogWindow = dialog.get();
        dialog->content(jewel::Element(
            jewel::Column().padding(jewel::Thickness::all(24.0f)).children({
                jewel::Element(jewel::TextBlock("删除之后无法恢复，确定继续吗？"))
                    .withProperty(jewel::TextBlock::TypeScaleKey,
                                  jewel::style::TypeScale::BodyMedium),
                jewel::Row().spacing(12.0f).children({
                    jewel::Element(jewel::Button("取消"))
                        .withProperty(jewel::Button::VariantKey, std::string("text"))
                        .withCommand(jewel::Command([dialogWindow] {
                            dialogWindow->close(jewel::DialogResult::Cancel);
                        })),
                    jewel::Element(jewel::Button("删除"))
                        .withProperty(jewel::Button::VariantKey, std::string("filled"))
                        .withCommand(jewel::Command([dialogWindow] {
                            dialogWindow->close(jewel::DialogResult::OK);
                        })),
                }),
            })));
        const jewel::DialogOutcome outcome = co_await dialog->showDialogAsync(window_.get());
        jewel::log(jewel::LogLevel::Info,
                   std::string("modal dialog result: ") + dialogResultName(outcome.result));
    }

    bool dark_ = false;
    bool tooltipDemo_ = false;
    bool tooltipServiceDemo_ = false;
    bool menuDemo_ = false;
    bool attachDemo_ = false;
    bool textBoxDemo_ = false;
    bool comboBoxDemo_ = false;
    bool dialogDemo_ = false;
    bool modalDialogDemo_ = false;
    bool snackbarDemo_ = false;
    bool fabDemo_ = false;
    bool badgeDemo_ = false;
    bool titleBarDemo_ = false;
    bool splitViewDemo_ = false;
    bool searchBoxDemo_ = false;
    bool navigationViewDemo_ = false;
    // SearchBox 演示的当前文本。
    jewel::Property<std::string> searchQuery_{std::string{}};
    // SplitView 演示的状态：绑定到控件的模式、开合与贴靠侧属性。
    jewel::Property<bool> splitPaneOpen_{true};
    jewel::Property<jewel::SplitViewMode> splitMode_{jewel::SplitViewMode::Inline};
    jewel::Property<jewel::SplitViewPanePlacement> splitPlacement_{
        jewel::SplitViewPanePlacement::Left};
    // 模态对话框窗口的等待任务：必须活过它的挂起点，因此留到应用结束。
    std::optional<jewel::Task<void>> modalTask_;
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