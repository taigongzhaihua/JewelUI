#pragma once

#include <jewel/ui/controls/grid.hpp>
#include <jewel/ui/controls/icon_button.hpp>
#include <jewel/ui/controls/navigation_view.hpp>
#include <jewel/ui/controls/title_bar.hpp>
#include <jewel/ui/controls/vector_image.hpp>
#include <jewel/ui/properties.hpp>

#include "artwork.hpp"
#include "pages/home_page.hpp"
#include "pages/settings_page.hpp"

#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace gallery {

class GalleryWindow final : public Window {
public:
    GalleryWindow()
        : Window(WindowOptions{.title = "JewelUI Gallery",
                               .width = 1200.0f,
                               .height = 800.0f,
                               .minWidth = 1000.0f,
                               .mode = WindowMode::TitleBarless}),
          frame_(new Frame(dispatcher())) {
        galleryThemeHandler() = [this](const Theme& theme) { applyTheme(theme); };
        installFrame();
        rebuildShell();
        home();
    }

    ~GalleryWindow() override {
        if (galleryThemeHandler()) {
            galleryThemeHandler() = {};
        }
    }

private:
    // 沉浸式布局的用户级做法：框架不为标题栏和导航控件做特例联动，只调整现有
    // 属性值——导航视图用负外边距伸入标题栏，内容帧用上内边距把正文原样留在原处。
    void installFrame() {
        frame_->padding(jewel::Thickness{0.0f, titleBarHeight(), 0.0f, 0.0f});
        frame_->onNavigated([this](NavigationEventArgs& event) {
            selected_.set(indexOf(event.to.key()));
            back_.set(frame_->canGoBack());
            forward_.set(frame_->canGoForward());
        });
    }

    void rebuildShell() {
        const Theme& current = Application::current().theme();
        const float buttonTop = (titleBarHeight() - 40.0f) * 0.5f;
        const float iconTop = (titleBarHeight() - 16.0f) * 0.5f;
        const float titleTop = (titleBarHeight() - 18.0f) * 0.5f;
        content(Grid() | Children << Elements{
            Dock() | Children << Elements{
                Dock::dock(titleBar(), DockSide::Top),
                Dock::dock(navigation(), DockSide::Fill),
            },
            // 标题栏覆盖层只让按钮自己参与命中测试；图标、标题与按钮之间的空隙都透明
            // 穿透到下层 TitleBar，整条标题栏除按钮外都可以拖动窗口。
            IconButton(VectorImage(style::standardIcon<style::StandardIcon::Menu>()))
                | TooltipService::Text << "收起 / 展开导航"
                | Name << "导航面板"
                | properties::HorizontalAlignment << HorizontalAlignment::Left
                | properties::VerticalAlignment << VerticalAlignment::Top
                | Margin << jewel::Thickness{12.0f, buttonTop, 0.0f, 0.0f}
                | ZIndex << 2
                | OnCommand << [this] { togglePane(); },
            IconButton(VectorImage(style::standardIcon<style::StandardIcon::ArrowLeft>()))
                | TooltipService::Text << "后退" | Name << "后退"
                | Enabled << bind(back_)
                | properties::HorizontalAlignment << HorizontalAlignment::Left
                | properties::VerticalAlignment << VerticalAlignment::Top
                | Margin << jewel::Thickness{56.0f, buttonTop, 0.0f, 0.0f}
                | ZIndex << 2
                | OnCommand << [this] {
                      if (frame_->canGoBack()) {
                          frame_->goBack();
                      }
                  },
            IconButton(VectorImage(style::standardIcon<style::StandardIcon::ArrowRight>()))
                | TooltipService::Text << "前进" | Name << "前进"
                | Enabled << bind(forward_)
                | properties::HorizontalAlignment << HorizontalAlignment::Left
                | properties::VerticalAlignment << VerticalAlignment::Top
                | Margin << jewel::Thickness{100.0f, buttonTop, 0.0f, 0.0f}
                | ZIndex << 2
                | OnCommand << [this] { frame_->goForward(); },
            VectorImage(appIcon())
                | Palette << SvgPalette{current.color(style::ColorRole::Primary)}
                | MinWidth << 16.0f | MaxWidth << 16.0f
                | MinHeight << 16.0f | MaxHeight << 16.0f
                | HitTestVisible << false
                | properties::HorizontalAlignment << HorizontalAlignment::Left
                | properties::VerticalAlignment << VerticalAlignment::Top
                | Margin << jewel::Thickness{148.0f, iconTop, 0.0f, 0.0f}
                | ZIndex << 2,
            TextBlock("JewelUI Gallery") | FontSize << 13.0f
                | properties::FontWeight << jewel::FontWeight::Medium
                | Foreground << current.brush(style::ColorRole::OnSurface)
                | HitTestVisible << false
                | properties::HorizontalAlignment << HorizontalAlignment::Left
                | properties::VerticalAlignment << VerticalAlignment::Top
                | Margin << jewel::Thickness{172.0f, titleTop, 0.0f, 0.0f}
                | ZIndex << 2,
            IconButton(VectorImage(style::standardIcon<style::StandardIcon::Palette>())
                           | MinWidth << 16.0f | MaxWidth << 16.0f
                           | MinHeight << 16.0f
                           | MaxHeight << 16.0f)
                | TooltipService::Text << "切换主题" | Name << "切换主题"
                | properties::HorizontalAlignment << HorizontalAlignment::Right
                | properties::VerticalAlignment << VerticalAlignment::Top
                | Margin << jewel::Thickness{0.0f, 4.0f, 3.0f * 46.0f + 4.0f, 0.0f}
                | ZIndex << 2
                | OnCommand << [this] { toggleTheme(); },
        });
    }

    static constexpr float kPaneWidth = 280.0f;

    static float titleBarHeight() noexcept { return everydayDesign() ? 40.0f : 48.0f; }

    Element titleBar() const {
        // 图标与标题由标题栏覆盖层绘制，这里只保留透明标题栏与右侧窗口按钮；
        // 空格标题让标题栏不再回退显示窗口标题。
        return TitleBar(" ") | ZIndex << 1;
    }

    int indexOf(std::string_view name) const {
        if (name == "Settings") {
            return settingsIndex_;
        }
        if (name.starts_with("Search:")) {
            const auto home = pageIndex_.find("Home");
            return home != pageIndex_.end() ? home->second : -1;
        }
        const auto found = pageIndex_.find(std::string(name));
        return found != pageIndex_.end() ? found->second : -1;
    }

    Element navigation() {
        pageIndex_.clear();
        entryByIndex_.clear();
        groupItems_.clear();
        pageGroupIndex_.clear();

        std::vector<Ref<NavigationItem>> items;
        int cursor = 0;
        Ref<NavigationItem> homeItem(new NavigationItem("首页"));
        homeItem->content(Ref<Widget>(
            new VectorImage(style::standardIcon<style::StandardIcon::Home>())));
        pageIndex_["Home"] = cursor++;
        items.push_back(std::move(homeItem));

        for (const std::string_view group : kGroupOrder) {
            std::vector<const Entry*> entries;
            for (const Entry& entry : catalog) {
                if (std::string_view(entry.group) == group) {
                    entries.push_back(&entry);
                }
            }
            if (entries.empty()) {
                continue;
            }
            const int groupIndex = cursor++;
            Ref<NavigationItem> groupItem(new NavigationItem(std::string(group)));
            groupItem->content(Ref<Widget>(new VectorImage(groupIcon(group))));
            std::vector<Ref<NavigationItem>> children;
            children.reserve(entries.size());
            for (const Entry* entry : entries) {
                Ref<NavigationItem> child(new NavigationItem(std::string(entry->name)));
                child->content(
                    Ref<Widget>(new VectorImage(pageIcon(entry->name))));
                entryByIndex_[cursor] = entry;
                pageIndex_[std::string(entry->name)] = cursor;
                pageGroupIndex_[cursor] = groupIndex;
                children.push_back(std::move(child));
                ++cursor;
            }
            groupItems_[groupIndex] = groupItem;
            groupItem->items(std::move(children));
            items.push_back(std::move(groupItem));
        }
        settingsIndex_ = cursor;

        Element paneFooter = Column() | Spacing << 2.0f
            | Padding << Thickness::all(12.0f) | Children << Elements{
                  text(everydayDesign() ? "JewelUI · Everyday" : "JewelUI · MD3",
                       Scale::BodySmall),
                  text("C++  ·  控件、框架与示例", Scale::BodySmall),
              };

        // 内置开合与返回按钮位于面板左上角，会被沉浸式标题栏覆盖；它们改由标题栏
        // 左上角品牌区承担，这里关闭内置按钮，内容区也不再为头部预留高度。
        return NavigationView()
            | PaneDisplayMode << NavigationViewPaneDisplayMode::Left
            | OpenPaneLength << kPaneWidth
            | CompactPaneLength << 48.0f
            | IsPaneOpen << bindTwoWay(paneOpen_)
            | PaneToggleVisible << false
            | Margin << jewel::Thickness{0.0f, -titleBarHeight(), 0.0f, 0.0f}
            | PaneFooter << std::move(paneFooter)
            | Items << std::move(items)
            | SettingsVisible << true
            | SearchVisible << true
            | SearchPlaceholder << "搜索名称、分类或用途"
            | BackButtonVisible << false
            | BackButtonEnabled << bind(back_)
            | SelectedIndex << bindTwoWay(selected_)
            | ContentView << frame_
            | OnBackRequested << [this] {
                if (frame_->canGoBack()) {
                    frame_->goBack();
                }
            }
            | OnSearchSubmitted << [this](const std::string& query) {
                search(query);
            }
            | OnItemInvoked << [this](int index) { invoke(index); };
    }

    void togglePane() { paneOpen_.set(!paneOpen_.get()); }

    void invoke(int index) {
        if (index == 0) {
            home();
            return;
        }
        if (index == settingsIndex_) {
            openSettings();
            return;
        }
        if (const auto group = groupItems_.find(index); group != groupItems_.end()) {
            const int current = indexOf(frame_->currentPage().key());
            bool keepGroupSelection = false;
            if (current >= 0 && !group->second->isExpanded()) {
                const auto pageGroup = pageGroupIndex_.find(current);
                keepGroupSelection =
                    pageGroup != pageGroupIndex_.end() && pageGroup->second == index;
            }
            if (!keepGroupSelection && current >= 0) {
                selected_.set(current);
            }
            return;
        }
        if (const auto entry = entryByIndex_.find(index); entry != entryByIndex_.end()) {
            open(*entry->second);
        }
    }

    void applyTheme(const Theme& theme) {
        const std::string key(frame_->currentPage().key());
        Application::current().setTheme(theme);
        // 页面元素把主题色保存为画刷与矢量调色板，切换主题后重建当前页才能刷新这些静态取值。
        selected_.set(0);
        back_.set(false);
        forward_.set(false);
        frame_ = Ref<Frame>(new Frame(dispatcher()));
        installFrame();
        rebuildShell();
        restorePage(key);
    }

    void toggleTheme() {
        // 在现有快照上只改明暗模式，保留用户已在主题页设置过的强调色、对比度与动效缩放。
        const Theme current = Application::current().theme();
        const ThemeMode next =
            current.mode() == ThemeMode::Dark ? ThemeMode::Light : ThemeMode::Dark;
        applyTheme(current.withMode(next));
    }

    void restorePage(const std::string& key) {
        if (key.starts_with("Search:")) {
            frame_->navigateTo<HomePage>(key.substr(7));
            return;
        }
        if (key == "Settings") {
            frame_->navigateTo<SettingsPage>();
            return;
        }
        for (const Entry& entry : catalog) {
            if (std::string_view(entry.name) == key) {
                entry.navigate(*frame_);
                return;
            }
        }
        frame_->navigateTo<HomePage>();
    }

    void openSettings() {
        if (frame_->currentPage().key() != "Settings") {
            frame_->navigateTo<SettingsPage>();
        }
    }

    void home(const std::string& term = {}) {
        if (frame_->currentPage().key() != (term.empty() ? "Home" : "Search:" + term)) {
            frame_->navigateTo<HomePage>(term);
        }
    }

    void search(const std::string& query) {
        const auto term = normalizeSearch(query);
        for (const auto& item : catalog) {
            if (normalizeSearch(item.name) == term) {
                open(item);
                return;
            }
        }
        home(term);
    }

    void open(const Entry& item) {
        if (frame_->currentPage().key() != item.name) {
            item.navigate(*frame_);
        }
    }

    Ref<Frame> frame_;
    Property<bool> paneOpen_{true};
    Property<int> selected_{0};
    Property<bool> back_{false};
    Property<bool> forward_{false};
    std::unordered_map<std::string, int> pageIndex_;
    std::unordered_map<int, const Entry*> entryByIndex_;
    std::unordered_map<int, Ref<NavigationItem>> groupItems_;
    std::unordered_map<int, int> pageGroupIndex_;
    int settingsIndex_ = -1;
};

} // namespace gallery
