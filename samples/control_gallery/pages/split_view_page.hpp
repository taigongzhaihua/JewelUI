#pragma once

#include <jewel/ui/controls/list.hpp>
#include <jewel/ui/controls/list_item.hpp>
#include <jewel/ui/controls/split_view.hpp>
#include <jewel/ui/controls/wrap.hpp>
#include <jewel/ui/properties.hpp>

#include "../control_page.hpp"

namespace gallery {

class SplitViewPage final : public jewel::Page {
public:
    static constexpr PageInfo info{
        .name = "SplitView",
        .group = "导航",
        .description = "演示内嵌、浮层、紧凑与收起四种常见侧栏状态。",
        .sourcePath = "samples/control_gallery/pages/split_view_page.hpp",
    };

    explicit SplitViewPage(Dispatcher& dispatcher) : jewel::Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, examples()));
    }

private:
    Element makeContent(const char* body) {
        return Column()
            | Spacing << (12.0f)
            | Padding << (Thickness::all(20.0f))
            | Children << Elements{
                text("内容区", Scale::TitleLarge),
                text(body, Scale::BodyMedium),
            };
    }

    Element makeSplit(SplitViewMode mode,
                      SplitViewPanePlacement placement,
                      bool open,
                      const char* body) {
        Element navigation = List() | properties::Source << rowsSource({
            Element(ListItem("收件箱") | TrailingText << "24") | Key << "inbox",
            Element(ListItem("已发送")) | Key << "sent",
            Element(ListItem("草稿") | SupportingText << "3 封待发")
                | Key << "drafts",
            Element(ListItem("废纸篓")) | Key << "trash",
        }) | SelectedIndex << 0;
        Element pane = Column() | Spacing << 8.0f
            | Padding << Thickness::all(12.0f)
            | Children << Elements{
                  text("导航", Scale::TitleMedium),
                  std::move(navigation),
              };
        return SplitView()
            | Pane << std::move(pane)
            | Content << makeContent(body)
            | OnPaneOpenChanged << [](bool openNow) {
                log(LogLevel::Info, std::string("splitview pane open: ") + (openNow ? "true" : "false"));
            }
            | Mode << mode
            | IsPaneOpen << open
            | PanePlacement << placement
            | MinWidth << 760.0f
            | MinHeight << 260.0f;
    }

    std::vector<DemoCase> examples() {
        return {
            demoCase(
                "内嵌侧栏",
                "SplitView()\n"
                "    | Mode << SplitViewMode::Inline\n"
                "    | PanePlacement << SplitViewPanePlacement::Left\n"
                "    | IsPaneOpen << true",
                makeSplit(SplitViewMode::Inline, SplitViewPanePlacement::Left, true,
                          "面板挤占内容区宽度，适合大窗口。"),
                "面板与内容并排显示。"),
            demoCase(
                "浮层侧栏",
                "SplitView()\n"
                "    | Mode << SplitViewMode::Overlay\n"
                "    | PanePlacement << SplitViewPanePlacement::Right\n"
                "    | IsPaneOpen << true",
                makeSplit(SplitViewMode::Overlay, SplitViewPanePlacement::Right, true,
                          "面板覆盖在内容上方，点击遮罩或按 Esc 收起。"),
                "面板贴在右侧，不改变内容区布局。"),
            demoCase(
                "紧凑内嵌",
                "SplitView()\n"
                "    | Mode << SplitViewMode::CompactInline\n"
                "    | IsPaneOpen << true",
                makeSplit(SplitViewMode::CompactInline, SplitViewPanePlacement::Left, true,
                          "紧凑模式收起为窄条，点击可展开完整面板。"),
                "适合中等宽度窗口。"),
            demoCase(
                "收起状态",
                "SplitView()\n"
                "    | Mode << SplitViewMode::Inline\n"
                "    | IsPaneOpen << false",
                makeSplit(SplitViewMode::Inline, SplitViewPanePlacement::Left, false,
                          "侧栏收起后仅保留内容区。"),
                "isPaneOpen(false) 时隐藏面板。"),
        };
    }
};

} // namespace gallery
