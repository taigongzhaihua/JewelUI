#pragma once

#include <jewel/ui/controls/expander.hpp>

#include "../control_page.hpp"

namespace gallery {

class ExpanderPage final : public Page {
public:
    static constexpr PageInfo info{
        .name = "Expander",
        .group = "布局",
        .description = "展开或收起内容区，并切换内容展开方向。",
        .code = "Expander(\"高级设置\", Element(TextBlock(\"详细内容\")))",
    };

    explicit ExpanderPage(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, preview()));
    }

private:
    Property<bool> expanded_{true};
    Property<ExpanderExpandDirection> direction_{ExpanderExpandDirection::Down};

    Element preview() {
        Element body = Column().spacing(8.0f).children({
            text("内容区由任意元素组成，收起时只折叠宿主，不会卸载内容。", Scale::BodyMedium),
            Element(Button("内容里的按钮"))
                .withProperty(Button::VariantKey, actionButtonVariant())
                .withCommand(Command([] {
                    log(LogLevel::Info, "expander content button clicked");
                })),
        });
        Expander expander("高级设置", std::move(body));
        expander.onExpandedChanged([](bool open) {
            log(LogLevel::Info, std::string("expander expanded: ") + (open ? "true" : "false"));
        });
        return Element(
            Column()
                .spacing(12.0f)
                .padding(Thickness::all(24.0f))
                .children({
                    text("Expander", Scale::TitleLarge),
                    Row().spacing(8.0f).children({
                        Element(Button("展开 / 收起"))
                            .withProperty(Button::VariantKey, actionButtonVariant())
                            .withCommand(Command([this] { expanded_.set(!expanded_.get()); })),
                        Element(Button("切换方向"))
                            .withProperty(Button::VariantKey, subtleButtonVariant())
                            .withCommand(Command([this] {
                                direction_.set(direction_.get() == ExpanderExpandDirection::Down
                                                   ? ExpanderExpandDirection::Up
                                                   : ExpanderExpandDirection::Down);
                            })),
                    }),
                    Element(std::move(expander))
                        .withBinding(Expander::IsExpandedKey, bindTwoWay(expanded_))
                        .withBinding(Expander::ExpandDirectionKey, bind(direction_))
                        .withProperty(Widget::HorizontalAlignmentKey, HorizontalAlignment::Left)
                        .withProperty(Widget::MinWidthKey, 480.0f)
                        .withProperty(Widget::MaxWidthKey, 480.0f),
                }));
    }
};

} // namespace gallery
