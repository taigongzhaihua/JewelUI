#pragma once

#include <jewel/ui/controls/navigation_view.hpp>
#include <jewel/ui/controls/title_bar.hpp>
#include <jewel/ui/controls/vector_image.hpp>

#include "pages/home_page.hpp"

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
    static int indexOf(std::string_view name) {
        if (name == "Home") {
            return 0;
        }
        int index = 1;
        for (const auto& item : catalog) {
            if (item.name == name) {
                return index;
            }
            ++index;
        }
        return -1;
    }

    Element navigation() {
        std::vector<Ref<NavigationItem>> items;
        const auto add = [&](std::string name, jewel::SvgDocument icon) {
            Ref<NavigationItem> item(new NavigationItem(name));
            item->content(Ref<Widget>(new VectorImage(std::move(icon))));
            item->tooltip(name);
            items.push_back(std::move(item));
        };
        add("首页", style::standardIcon<style::StandardIcon::Home>());
        for (const auto& item : catalog) {
            add(std::string(item.name), style::standardIcon<style::StandardIcon::Folder>());
        }

        NavigationView view;
        view.openPaneLength(260.0f)
            .paneHeader(text("控件目录", Scale::TitleMedium))
            .items(std::move(items))
            .searchVisible(true)
            .searchPlaceholder("搜索控件，回车打开")
            .onSearchSubmitted([this](const std::string& query) { search(query); })
            .onItemInvoked([this](int index) {
                if (index == 0) {
                    home();
                } else {
                    open(catalog[index - 1]);
                }
            })
            .header(toolbar())
            .content(frame_);
        return Element(view).withBinding(NavigationView::SelectedIndexKey, bind(selected_));
    }

    Element toolbar() {
        return Row()
            .spacing(8.0f)
            .padding(Thickness::all(8.0f))
            .children({
                action("后退", [this] { frame_->goBack(); })
                    .withBinding(Control::EnabledKey, bind(back_)),
                action("前进", [this] { frame_->goForward(); })
                    .withBinding(Control::EnabledKey, bind(forward_)),
                action("切换主题",
                       [this] {
                           dark_ = !dark_;
                           Application::current().setTheme(dark_ ? Theme::dark() : Theme::light());
                       }),
            });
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
    bool dark_ = false;
};

} // namespace gallery
