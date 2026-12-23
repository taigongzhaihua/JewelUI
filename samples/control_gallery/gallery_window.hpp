#pragma once

#include <jewel/ui/controls/navigation_view.hpp>
#include <jewel/ui/controls/title_bar.hpp>
#include <jewel/ui/controls/vector_image.hpp>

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
                               .mode = WindowMode::TitleBarless}),
          frame_(new Frame(dispatcher())) {
        frame_->onNavigated([this](NavigationEventArgs& event) {
            selected_.set(indexOf(event.to.key()));
            back_.set(frame_->canGoBack());
            forward_.set(frame_->canGoForward());
        });
        content(Dock().children({
            Dock::dock(TitleBar(), DockSide::Top),
            Dock::dock(navigation(), DockSide::Fill),
        }));
        home();
    }

private:
    static constexpr std::string_view kGroupOrder[] = {
        "按钮", "选择", "输入", "集合", "导航", "浮层", "反馈", "滚动", "布局", "媒体",
    };

    static SvgDocument groupIcon(std::string_view group) {
        using style::StandardIcon;
        if (group == "按钮") {
            return style::standardIcon<StandardIcon::MousePointer>();
        }
        if (group == "选择") {
            return style::standardIcon<StandardIcon::Check>();
        }
        if (group == "输入") {
            return style::standardIcon<StandardIcon::Keyboard>();
        }
        if (group == "集合") {
            return style::standardIcon<StandardIcon::List>();
        }
        if (group == "导航") {
            return style::standardIcon<StandardIcon::Compass>();
        }
        if (group == "浮层") {
            return style::standardIcon<StandardIcon::Menu>();
        }
        if (group == "反馈") {
            return style::standardIcon<StandardIcon::Bell>();
        }
        if (group == "滚动") {
            return style::standardIcon<StandardIcon::ArrowUpDown>();
        }
        if (group == "布局") {
            return style::standardIcon<StandardIcon::LayoutGrid>();
        }
        if (group == "媒体") {
            return style::standardIcon<StandardIcon::Image>();
        }
        return style::standardIcon<StandardIcon::Folder>();
    }

    static SvgDocument pageIcon(std::string_view name) {
        using style::StandardIcon;
        if (name == "Button" || name == "SplitButton" || name == "IconButton") {
            return style::standardIcon<StandardIcon::MousePointer>();
        }
        if (name == "ToggleButton" || name == "CheckBox") {
            return style::standardIcon<StandardIcon::Check>();
        }
        if (name == "SegmentedButton" || name == "LayoutList") {
            return style::standardIcon<StandardIcon::LayoutList>();
        }
        if (name == "Chip" || name == "TabItem") {
            return style::standardIcon<StandardIcon::Tag>();
        }
        if (name == "Fab") {
            return style::standardIcon<StandardIcon::Plus>();
        }
        if (name == "RadioButton") {
            return style::standardIcon<StandardIcon::CircleCheck>();
        }
        if (name == "ToggleSwitch" || name == "Slider" || name == "RangeSlider") {
            return style::standardIcon<StandardIcon::SlidersHorizontal>();
        }
        if (name == "ComboBox" || name == "Expander") {
            return style::standardIcon<StandardIcon::ChevronDown>();
        }
        if (name == "TextBox") {
            return style::standardIcon<StandardIcon::Pencil>();
        }
        if (name == "NumberBox") {
            return style::standardIcon<StandardIcon::Calculator>();
        }
        if (name == "SearchBox") {
            return style::standardIcon<StandardIcon::Search>();
        }
        if (name == "List" || name == "ListItem" || name == "Wrap") {
            return style::standardIcon<StandardIcon::List>();
        }
        if (name == "TreeView") {
            return style::standardIcon<StandardIcon::GitBranch>();
        }
        if (name == "Repeat") {
            return style::standardIcon<StandardIcon::RefreshCw>();
        }
        if (name == "VirtualRowsPanel" || name == "Row" || name == "Divider") {
            return style::standardIcon<StandardIcon::Rows2>();
        }
        if (name == "NavigationView") {
            return style::standardIcon<StandardIcon::Compass>();
        }
        if (name == "Frame" || name == "Border") {
            return style::standardIcon<StandardIcon::Box>();
        }
        if (name == "PageDemo") {
            return style::standardIcon<StandardIcon::FileText>();
        }
        if (name == "TabControl" || name == "Column") {
            return style::standardIcon<StandardIcon::Columns2>();
        }
        if (name == "TitleBar") {
            return style::standardIcon<StandardIcon::Monitor>();
        }
        if (name == "SplitView") {
            return style::standardIcon<StandardIcon::PanelLeft>();
        }
        if (name == "Menu" || name == "MenuItem") {
            return style::standardIcon<StandardIcon::Menu>();
        }
        if (name == "Dialog" || name == "DialogAction" || name == "Snackbar") {
            return style::standardIcon<StandardIcon::MessageSquare>();
        }
        if (name == "Tooltip") {
            return style::standardIcon<StandardIcon::Info>();
        }
        if (name == "Badge") {
            return style::standardIcon<StandardIcon::Flag>();
        }
        if (name == "ProgressBar") {
            return style::standardIcon<StandardIcon::Activity>();
        }
        if (name == "ProgressRing") {
            return style::standardIcon<StandardIcon::Loader>();
        }
        if (name == "Stack" || name == "ScrollContentPresenter") {
            return style::standardIcon<StandardIcon::LayoutDashboard>();
        }
        if (name == "Grid") {
            return style::standardIcon<StandardIcon::Grid3x3>();
        }
        if (name == "Canvas") {
            return style::standardIcon<StandardIcon::Paintbrush>();
        }
        if (name == "Dock") {
            return style::standardIcon<StandardIcon::PanelBottom>();
        }
        if (name == "ScrollViewer") {
            return style::standardIcon<StandardIcon::Move>();
        }
        if (name == "ScrollBar") {
            return style::standardIcon<StandardIcon::GripVertical>();
        }
        if (name == "TextBlock") {
            return style::standardIcon<StandardIcon::Type>();
        }
        if (name == "Image") {
            return style::standardIcon<StandardIcon::Image>();
        }
        if (name == "VectorImage") {
            return style::standardIcon<StandardIcon::FileImage>();
        }
        if (name == "Card") {
            return style::standardIcon<StandardIcon::LayoutGrid>();
        }
        return style::standardIcon<StandardIcon::FileText>();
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

        NavigationView view;
        view.openPaneLength(280.0f)
            .paneHeader(text("JewelUI 图库", Scale::TitleMedium))
            .paneFooter(Element(Column()
                                    .spacing(2.0f)
                                    .padding(Thickness::all(12.0f))
                                    .children({
                                        text(everydayDesign() ? "JewelUI · Everyday"
                                                              : "JewelUI · MD3",
                                             Scale::BodySmall),
                                        text("控件图库 · v0.1", Scale::BodySmall),
                                    })))
            .items(std::move(items))
            .settingsVisible(true)
            .searchVisible(true)
            .searchPlaceholder("搜索控件，回车打开")
            .backButtonVisible(true)
            .onBackRequested([this] {
                if (frame_->canGoBack()) {
                    frame_->goBack();
                }
            })
            .onSearchSubmitted([this](const std::string& query) { search(query); })
            .onItemInvoked([this](int index) { invoke(index); })
            .header(toolbar())
            .content(frame_);
        Element element(view);
        element.withBinding(NavigationView::SelectedIndexProperty, bindTwoWay(selected_))
            .withBinding(NavigationView::BackButtonEnabledProperty, bind(back_));
        return element;
    }

    Element toolbar() {
        return Row()
            .spacing(8.0f)
            .padding(Thickness::all(8.0f))
            .children({
                action("前进", [this] { frame_->goForward(); })
                    .withBinding(Control::EnabledProperty, bind(forward_)),
                action("切换主题", [this] { toggleTheme(); }),
            });
    }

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

    void toggleTheme() {
        const bool dark = Application::current().theme().mode() == ThemeMode::Dark;
        Application::current().setTheme(dark ? Theme::light() : Theme::dark());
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
        const auto term = fold(query);
        for (const auto& item : catalog) {
            if (fold(std::string(item.name)) == term) {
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
