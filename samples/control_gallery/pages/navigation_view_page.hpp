#pragma once

#include <jewel/ui/controls/navigation_item.hpp>
#include <jewel/ui/controls/navigation_view.hpp>
#include <jewel/ui/controls/text_block.hpp>
#include <jewel/ui/controls/vector_image.hpp>

#include "../control_page.hpp"

namespace gallery {

class NavigationViewPage final : public Page {
public:
    static constexpr PageInfo info{
        .name = "NavigationView",
        .group = "导航",
        .description = "分组、二级导航、页脚项、设置入口与返回按钮，尝试折叠侧栏或缩窄窗口。",
        .code = "NavigationView().settingsVisible(true).backButtonVisible(true)",
    };

    explicit NavigationViewPage(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, preview()));
    }

private:
    template <style::StandardIcon Icon>
    static Ref<NavigationItem> makeItem(std::string text) {
        Ref<NavigationItem> item(new NavigationItem(std::move(text)));
        const SvgDocument document = style::standardIcon<Icon>();
        item->content(Ref<Widget>(new VectorImage(document)));
        return item;
    }

    Element preview() {
        Ref<NavigationItem> overviewHeader(new NavigationItem("概览"));
        overviewHeader->kind(NavigationItemKind::Header);
        Ref<NavigationItem> home = makeItem<style::StandardIcon::Home>("主页");
        Ref<NavigationItem> documents = makeItem<style::StandardIcon::FileText>("文档");
        Ref<NavigationItem> guide = makeItem<style::StandardIcon::Bookmark>("使用指南");
        documents->items({guide}).isExpanded(true);
        Ref<NavigationItem> separator(new NavigationItem());
        separator->kind(NavigationItemKind::Separator);
        Ref<NavigationItem> recent = makeItem<style::StandardIcon::Clock>("最近使用");
        Ref<NavigationItem> favorites = makeItem<style::StandardIcon::Star>("收藏");

        Ref<NavigationItem> help = makeItem<style::StandardIcon::CircleHelp>("帮助");
        Ref<NavigationItem> feedback = makeItem<style::StandardIcon::Bell>("通知");

        NavigationView view;
        view.items({overviewHeader, home, documents, separator, recent, favorites})
            .footerItems({help, feedback})
            .settingsVisible(true)
            .paneHeader(Element(TextBlock("JewelUI")))
            .paneFooter(Element(TextBlock("v0.1.0")))
            .header(Element(TextBlock("工作台")))
            .searchVisible(true)
            .searchPlaceholder("搜索页面…")
            .backButtonVisible(true)
            .paneDisplayMode(NavigationViewPaneDisplayMode::Left)
            .openPaneLength(240.0f)
            .selectedIndex(1)
            .content(text("展开“文档”查看二级导航；切换顶部模式后条目会横向排列并自动溢出。",
                          Scale::BodyMedium))
            .minWidth(600.0f)
            .minHeight(320.0f);

        return Column()
            .spacing(12.0f)
            .children({
                Row()
                    .spacing(8.0f)
                    .children({
                        action("左侧", [this] { mode_.set(NavigationViewPaneDisplayMode::Left); }),
                        action("紧凑", [this] {
                            mode_.set(NavigationViewPaneDisplayMode::LeftCompact);
                        }),
                        action("最小", [this] {
                            mode_.set(NavigationViewPaneDisplayMode::LeftMinimal);
                        }),
                        action("顶部", [this] { mode_.set(NavigationViewPaneDisplayMode::Top); }),
                    }),
                Element(std::move(view))
                    .withBinding(NavigationView::PaneDisplayModeKey, bind(mode_)),
            });
    }

    Property<NavigationViewPaneDisplayMode> mode_{NavigationViewPaneDisplayMode::Left};
};

} // namespace gallery
