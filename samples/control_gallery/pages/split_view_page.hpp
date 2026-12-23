#pragma once

#include <jewel/ui/controls/list.hpp>
#include <jewel/ui/controls/list_item.hpp>
#include <jewel/ui/controls/split_view.hpp>
#include <jewel/ui/controls/wrap.hpp>

#include "../control_page.hpp"

namespace gallery {

class SplitViewPage final : public Page {
public:
    static constexpr PageInfo info{
        .name = "SplitView",
        .group = "导航",
        .description = "演示内嵌、浮层、紧凑与收起四种常见侧栏状态。",
        .sourcePath = "samples/control_gallery/pages/split_view_page.hpp",
    };

    explicit SplitViewPage(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, examples()));
    }

private:
    Element makeContent(const char* body) {
        return Column()
            .spacing(12.0f)
            .padding(Thickness::all(20.0f))
            .children({
                text("内容区", Scale::TitleLarge),
                text(body, Scale::BodyMedium),
            });
    }

    Element makeSplit(SplitViewMode mode,
                      SplitViewPanePlacement placement,
                      bool open,
                      const char* body) {
        List navigation;
        navigation
            .source(rowsSource({
                Element(ListItem("收件箱").trailingText("24")).withKey("inbox"),
                Element(ListItem("已发送")).withKey("sent"),
                Element(ListItem("草稿").supportingText("3 封待发")).withKey("drafts"),
                Element(ListItem("废纸篓")).withKey("trash"),
            }))
            .selectedIndex(0);
        Element pane = Column()
                           .spacing(8.0f)
                           .padding(Thickness::all(12.0f))
                           .children({
                               text("导航", Scale::TitleMedium),
                               Element(std::move(navigation)),
                           });
        return Element(SplitView()
                           .pane(std::move(pane))
                           .content(makeContent(body))
                           .onPaneOpenChanged([](bool openNow) {
                               log(LogLevel::Info,
                                   std::string("splitview pane open: ") +
                                       (openNow ? "true" : "false"));
                           }))
            .withProperty(SplitView::ModeProperty, mode)
            .withProperty(SplitView::IsPaneOpenProperty, open)
            .withProperty(SplitView::PanePlacementProperty, placement)
            .withProperty(Widget::MinWidthProperty, 760.0f)
            .withProperty(Widget::MinHeightProperty, 260.0f);
    }

    std::vector<DemoCase> examples() {
        return {
            demoCase(
                "内嵌侧栏",
                "SplitView()\n"
                "    .mode(SplitViewMode::Inline)\n"
                "    .panePlacement(SplitViewPanePlacement::Left)\n"
                "    .isPaneOpen(true)",
                makeSplit(SplitViewMode::Inline, SplitViewPanePlacement::Left, true,
                          "面板挤占内容区宽度，适合大窗口。"),
                "面板与内容并排显示。"),
            demoCase(
                "浮层侧栏",
                "SplitView()\n"
                "    .mode(SplitViewMode::Overlay)\n"
                "    .panePlacement(SplitViewPanePlacement::Right)\n"
                "    .isPaneOpen(true)",
                makeSplit(SplitViewMode::Overlay, SplitViewPanePlacement::Right, true,
                          "面板覆盖在内容上方，点击遮罩或按 Esc 收起。"),
                "面板贴在右侧，不改变内容区布局。"),
            demoCase(
                "紧凑内嵌",
                "SplitView()\n"
                "    .mode(SplitViewMode::CompactInline)\n"
                "    .isPaneOpen(true)",
                makeSplit(SplitViewMode::CompactInline, SplitViewPanePlacement::Left, true,
                          "紧凑模式收起为窄条，点击可展开完整面板。"),
                "适合中等宽度窗口。"),
            demoCase(
                "收起状态",
                "SplitView()\n"
                "    .mode(SplitViewMode::Inline)\n"
                "    .isPaneOpen(false)",
                makeSplit(SplitViewMode::Inline, SplitViewPanePlacement::Left, false,
                          "侧栏收起后仅保留内容区。"),
                "isPaneOpen(false) 时隐藏面板。"),
        };
    }
};

} // namespace gallery
