#pragma once

#include <jewel/ui/controls/navigation_item.hpp>
#include <jewel/ui/controls/navigation_view.hpp>
#include <jewel/ui/controls/text_block.hpp>
#include <jewel/ui/controls/vector_image.hpp>

#include "../control_page.hpp"

namespace gallery {

class NavigationViewPage final : public jewel::Page {
public:
    static constexpr PageInfo info{
        .name = "NavigationView",
        .group = "导航",
        .description = "演示左侧展开、紧凑窄栏与顶部导航三种常见形态。",
        .sourcePath = "samples/control_gallery/pages/navigation_view_page.hpp",
    };

    explicit NavigationViewPage(Dispatcher& dispatcher) : jewel::Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, examples()));
    }

private:
    template <style::StandardIcon Icon>
    static Ref<NavigationItem> makeItem(std::string text) {
        Ref<NavigationItem> item(new NavigationItem(std::move(text)));
        const SvgDocument document = style::standardIcon<Icon>();
        item->content(Ref<Widget>(new VectorImage(document)));
        return item;
    }

    Element makeView(NavigationViewPaneDisplayMode mode, const char* body) {
        Ref<NavigationItem> overviewHeader(new NavigationItem("概览"));
        overviewHeader->kind(NavigationItemKind::Header);
        Ref<NavigationItem> home = makeItem<style::StandardIcon::Home>("主页");
        Ref<NavigationItem> documents = makeItem<style::StandardIcon::FileText>("文档");
        Ref<NavigationItem> guide = makeItem<style::StandardIcon::Bookmark>("使用指南");
        documents->setProperty(NavigationItem::ItemsProperty,
                               std::vector<Ref<NavigationItem>>{guide});
        documents->setProperty(NavigationItem::ExpandedProperty, true);
        Ref<NavigationItem> separator(new NavigationItem());
        separator->kind(NavigationItemKind::Separator);
        Ref<NavigationItem> recent = makeItem<style::StandardIcon::Clock>("最近使用");
        Ref<NavigationItem> favorites = makeItem<style::StandardIcon::Star>("收藏");
        Ref<NavigationItem> help = makeItem<style::StandardIcon::CircleHelp>("帮助");
        Ref<NavigationItem> feedback = makeItem<style::StandardIcon::Bell>("通知");

        return NavigationView()
            | Items << std::vector<Ref<NavigationItem>>{
                  overviewHeader, home, documents, separator, recent, favorites}
            | FooterItems << std::vector<Ref<NavigationItem>>{help, feedback}
            | SettingsVisible << true
            | PaneHeader << Element(TextBlock("JewelUI"))
            | PaneFooter << Element(TextBlock("v0.1.0"))
            | Header << Element(TextBlock("工作台"))
            | SearchVisible << true
            | SearchPlaceholder << "搜索页面…"
            | BackButtonVisible << true
            | PaneDisplayMode << mode
            | OpenPaneLength << 240.0f
            | SelectedIndex << 1
            | Content << text(body, Scale::BodyMedium)
            | MinWidth << 600.0f
            | MinHeight << 320.0f;
    }

    std::vector<DemoCase> examples() {
        return {
            demoCase(
                "左侧展开导航",
                "NavigationView()\n"
                "    | PaneDisplayMode << NavigationViewPaneDisplayMode::Left\n"
                "    | OpenPaneLength << 240.0f\n"
                "    | Items << std::vector<Ref<NavigationItem>>{home, documents, recent, favorites}\n"
                "    | FooterItems << std::vector<Ref<NavigationItem>>{help, feedback}\n"
                "    | SettingsVisible << true\n"
                "    | SelectedIndex << 1",
                makeView(NavigationViewPaneDisplayMode::Left,
                         "展开侧栏显示图标与标签，点击父项展开二级导航。"),
                "桌面端最常用的宽侧栏形态；内容区随面板宽度让位。"),
            demoCase(
                "紧凑窄栏",
                "NavigationView()\n"
                "    | PaneDisplayMode << NavigationViewPaneDisplayMode::LeftCompact\n"
                "    | SelectedIndex << 1",
                makeView(NavigationViewPaneDisplayMode::LeftCompact,
                         "窄栏只显示图标，带子项的条目在右侧弹出二级列表。"),
                "适合空间有限的窗口；悬停一级条目显示附着在窗口内侧的提示。"),
            demoCase(
                "顶部导航",
                "NavigationView()\n"
                "    | PaneDisplayMode << NavigationViewPaneDisplayMode::Top\n"
                "    | Items << std::vector<Ref<NavigationItem>>{home, documents, recent, favorites}",
                makeView(NavigationViewPaneDisplayMode::Top,
                         "条目横向排列，空间不足时自动收进右侧溢出菜单。"),
                "适合内容型应用或横向步骤导航。"),
        };
    }
};

} // namespace gallery
