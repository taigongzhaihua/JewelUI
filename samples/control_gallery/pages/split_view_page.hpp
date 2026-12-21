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
        .description = "切换侧面板的显示模式、位置与开合状态。",
        .code = "SplitView().isPaneOpen(true)",
    };

    explicit SplitViewPage(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, preview()));
    }

private:
    Property<bool> splitPaneOpen_{true};
    Property<SplitViewMode> splitMode_{SplitViewMode::Inline};
    Property<SplitViewPanePlacement> splitPlacement_{SplitViewPanePlacement::Left};

    Element preview() {
        const auto modeButton = [this](std::string label, SplitViewMode mode) {
            return Element(Button(std::move(label)))
                .withProperty(Button::VariantKey, actionButtonVariant())
                .withCommand(Command([this, mode] { splitMode_.set(mode); }));
        };
        List navigation;
        navigation
            .source(rowsSource({
                Element(ListItem("收件箱").trailingText("24")).withKey("inbox"),
                Element(ListItem("已发送")).withKey("sent"),
                Element(ListItem("草稿").supportingText("3 封待发")).withKey("drafts"),
                Element(ListItem("废纸篓")).withKey("trash"),
            }))
            .selectedIndex(0)
            .onActivated([this](std::size_t index) {
                log(LogLevel::Info, "splitview pane row: " + std::to_string(index));
            });
        Element pane =
            Element(Column()
                        .spacing(8.0f)
                        .padding(Thickness::all(12.0f))
                        .children({
                            Element(TextBlock("导航"))
                                .withProperty(TextBlock::TypeScaleKey, Scale::TitleMedium),
                            Element(std::move(navigation)),
                        }));
        Element content = Element(
            Column()
                .spacing(12.0f)
                .padding(Thickness::all(24.0f))
                .children({
                    Element(TextBlock("SplitView"))
                        .withProperty(TextBlock::TypeScaleKey, Scale::TitleLarge),
                    Element(
                        TextBlock(
                            "浮层模式下点击遮罩或按 Esc 收起面板；内嵌模式下内容区为面板让位。"))
                        .withProperty(TextBlock::TypeScaleKey, Scale::BodyMedium),
                    Row().spacing(8.0f).children({
                        Element(Button("切换面板")).withCommand(Command([this] {
                            splitPaneOpen_.set(!splitPaneOpen_.get());
                        })),
                        modeButton("Overlay", SplitViewMode::Overlay),
                        modeButton("Inline", SplitViewMode::Inline),
                        modeButton("CompactOverlay", SplitViewMode::CompactOverlay),
                        modeButton("CompactInline", SplitViewMode::CompactInline),
                    }),
                    Row().spacing(8.0f).children({
                        Element(Button("切换贴靠侧"))
                            .withProperty(Button::VariantKey, subtleButtonVariant())
                            .withCommand(Command([this] {
                                splitPlacement_.set(splitPlacement_.get() ==
                                                            SplitViewPanePlacement::Left
                                                        ? SplitViewPanePlacement::Right
                                                        : SplitViewPanePlacement::Left);
                            })),
                    }),
                }));
        return Element(SplitView()
                           .pane(std::move(pane))
                           .content(std::move(content))
                           .onPaneOpenChanged([this](bool open) {
                               splitPaneOpen_.set(open);
                               log(LogLevel::Info,
                                   std::string("splitview pane open: ") +
                                       (open ? "true" : "false"));
                           }))
            .withBinding(SplitView::ModeKey, bind(splitMode_))
            .withBinding(SplitView::IsPaneOpenKey, bind(splitPaneOpen_))
            .withBinding(SplitView::PanePlacementKey, bind(splitPlacement_))
            .withProperty(Widget::MinWidthKey, 920.0f)
            .withProperty(Widget::MinHeightKey, 400.0f);
    }
};

} // namespace gallery
