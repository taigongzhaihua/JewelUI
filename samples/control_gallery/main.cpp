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
    }

    jewel::TypeId typeId() const noexcept override { return typeIdOf<GalleryPage>(); }

protected:
    jewel::Element build() override { return gallery::buildPage(state_); }

private:
    gallery::State state_;
};

class GalleryApp final : public jewel::Application {
protected:
    void onConfigure(jewel::CommandLine& cli, jewel::ApplicationOptions& options) override {
        cli.setUsage("[选项]");
        cli.addOption({.name = "--dark", .help = "深色主题"});
        cli.addOption({.name = "--tooltip", .help = "启动时在固定锚点打开一个透明提示条"});
        cli.addOption({.name = "--menu", .help = "启动时在固定锚点打开一个键盘可操作的菜单"});
        dark_ = cli.has("--dark");
        tooltipDemo_ = cli.has("--tooltip");
        menuDemo_ = cli.has("--menu");
        options.appName = "control_gallery";
    }

    void onStart() override {
        if (dark_) {
            setTheme(jewel::Theme::dark());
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
                jewel::MenuEntry{.label = "复制", .shortcut = "Ctrl+C"},
                jewel::MenuEntry{.label = "粘贴", .shortcut = "Ctrl+V"},
                jewel::MenuEntry{.separator = true},
                jewel::MenuEntry{.label = "显示网格", .mark = jewel::MenuMark::Check},
                jewel::MenuEntry{.label = "侧栏", .mark = jewel::MenuMark::Radio},
                jewel::MenuEntry{.label = "删除", .enabled = false},
                jewel::MenuEntry{.label = "属性"},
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
    bool dark_ = false;
    bool tooltipDemo_ = false;
    bool menuDemo_ = false;
    jewel::Ref<jewel::Window> window_;
    jewel::Ref<GalleryPage> page_;
    jewel::Ref<jewel::Popup> popup_;
    jewel::Ref<jewel::Menu> menu_;
    jewel::Ref<jewel::Popup> menuPopup_;
};

int main(int argc, char* argv[]) {
    return jewel::Application::run<GalleryApp>(argc, argv);
}