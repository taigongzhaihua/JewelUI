#pragma once

// The gallery page, declared once and shared by the sample application and the golden
// render test (design 05 §2.2, §7). Everything here is an Element tree: no widget is
// constructed and nothing is added imperatively — state lives in State, the tree binds
// to it, and commands describe what "the user acted on this" means.

#include <jewel/core/binding.hpp>
#include <jewel/core/property.hpp>
#include <jewel/ui/command.hpp>
#include <jewel/ui/controls/border.hpp>
#include <jewel/ui/controls/button.hpp>
#include <jewel/ui/controls/stack.hpp>
#include <jewel/ui/controls/text_block.hpp>
#include <jewel/ui/controls/text_box.hpp>
#include <jewel/ui/controls/toggle_switch.hpp>
#include <jewel/ui/element.hpp>
#include <jewel/ui/widget.hpp>

#include <cstdint>
#include <functional>
#include <string>
#include <utility>

namespace gallery {

inline jewel::Color color(std::uint32_t argb) {
    return jewel::Color::fromArgb(argb);
}

/// State the page binds to and the commands it raises. The host owns it; the tree only
/// reads and writes through bindings, so a rebuild never loses the values.
struct State {
    int clicks = 0;
    jewel::Property<std::string> typed{std::string("可编辑文本")};
    jewel::Property<bool> on{true};
    std::function<void()> onClick;
    std::function<void()> onToggle;
};

/// Text at one type scale, left aligned so a Column does not stretch it.
inline jewel::Element text(std::string value, jewel::style::TypeScale scale) {
    return jewel::Element(jewel::TextBlock(std::move(value)))
        .withProperty(jewel::TextBlock::TypeScaleKey, scale)
        .withProperty(jewel::Widget::HorizontalAlignmentKey, jewel::HorizontalAlignment::Left);
}

inline jewel::Element buildPage(State& state) {
    const jewel::Brush accent = jewel::SolidBrush{color(0xFF6750A4)};
    const jewel::Brush tint = jewel::SolidBrush{color(0x336750A4)};

    return jewel::Column()
        .spacing(16.0f)
        .padding(jewel::Thickness::all(24.0f))
        .children({
            text("JewelUI 控件", jewel::style::TypeScale::HeadlineMedium),
            text("整页是一棵 Element 树：布局、状态与文案都在声明里",
                 jewel::style::TypeScale::BodyMedium),

            // A command is the declarative form of "when the user acts on this".
            jewel::Row().spacing(12.0f).children({
                jewel::Element(jewel::Button("确定"))
                    .withCommand(jewel::Command([&state] {
                        if (state.onClick) {
                            state.onClick();
                        }
                    })),
                jewel::Element(jewel::Button("不可用"))
                    .withProperty(jewel::Control::EnabledKey, false),
                jewel::Element(jewel::Button("轮廓按钮"))
                    .withProperty(jewel::Control::StyleOverridesKey,
                                  jewel::StyleOverrides{
                                      .background = jewel::SolidBrush{color(0xFFFDF7FF)},
                                      .foreground = accent,
                                      .border = jewel::StrokeStyle{.width = 1.0f, .brush = accent},
                                  }),
            }),
            text("已点击 " + std::to_string(state.clicks) + " 次",
                 jewel::style::TypeScale::BodySmall),

            // Two-way binding: typing writes typed, the label below reads it.
            jewel::Element(jewel::TextBox())
                .withProperty(jewel::TextBox::PlaceholderKey, std::string("在这里输入…"))
                .withProperty(jewel::Widget::HorizontalAlignmentKey,
                              jewel::HorizontalAlignment::Left)
                .withBinding(jewel::TextBox::TextKey, jewel::bindTwoWay(state.typed)),
            jewel::Element(jewel::TextBlock())
                .withProperty(jewel::TextBlock::TypeScaleKey, jewel::style::TypeScale::BodyLarge)
                .withProperty(jewel::Widget::HorizontalAlignmentKey,
                              jewel::HorizontalAlignment::Left)
                .withBinding(jewel::TextBlock::TextKey, jewel::bind(state.typed)),

            // Toggle state lives in "on"; the command rebuilds so the label follows.
            jewel::Row().spacing(12.0f).children({
                jewel::Element(jewel::ToggleSwitch())
                    .withBinding(jewel::ToggleSwitch::CheckedKey, jewel::bindTwoWay(state.on))
                    .withCommand(jewel::Command([&state] {
                        if (state.onToggle) {
                            state.onToggle();
                        }
                    })),
                text(state.on.get() ? "开关：开" : "开关：关", jewel::style::TypeScale::BodyMedium),
            }),

            text("TitleLarge", jewel::style::TypeScale::TitleLarge),
            text("BodyMedium — 行高与字距来自主题", jewel::style::TypeScale::BodyMedium),
            text("LabelSmall 说明文字", jewel::style::TypeScale::LabelSmall),

            // Four independent corners: geometry, not a single radius.
            jewel::Border()
                .cornerRadius(jewel::CornerRadii{4.0f, 12.0f, 24.0f, 12.0f})
                .background(tint)
                .padding(jewel::Thickness::all(16.0f))
                .children({text("四角不同圆角 4 / 12 / 24 / 12",
                                jewel::style::TypeScale::BodyMedium)}),
        });
}

} // namespace gallery