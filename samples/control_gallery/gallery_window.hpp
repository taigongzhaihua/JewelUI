#pragma once

#include <jewel/ui/controls/navigation_view.hpp>
#include <jewel/ui/controls/title_bar.hpp>
#include <jewel/ui/controls/vector_image.hpp>
#include <jewel/ui/properties.hpp>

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
            .paneHeader(text("JewelUI Gallery", Scale::TitleMedium))
            .paneFooter(Element(Column()
                                    .spacing(2.0f)
                                    .padding(Thickness::all(12.0f))
                                    .children({
                                        text(everydayDesign() ? "JewelUI · Everyday"
                                                              : "JewelUI · MD3",
                                             Scale::BodySmall),
                                        text("C++  ·  控件与示例", Scale::BodySmall),
                                    })))
            .items(std::move(items))
            .settingsVisible(true)
            .searchVisible(true)
            .searchPlaceholder("搜索名称、分类或用途")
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
        return std::move(view) | properties::SelectedIndex << bindTwoWay(selected_)
            | properties::BackButtonEnabled << bind(back_);
    }

    Element toolbar() {
        return Row()
            .spacing(8.0f)
            .padding(Thickness::all(8.0f))
            .children({
                action("前进", [this] { frame_->goForward(); })
                    | jewel::as<jewel::Button> | properties::Enabled << bind(forward_),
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
