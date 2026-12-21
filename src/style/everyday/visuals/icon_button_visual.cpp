#include <jewel/style/control_visual.hpp>

#include <algorithm>
#include <memory>
#include <optional>
#include <string_view>

#include "common.hpp"

namespace jewel::style::everyday {
namespace {

// Everyday 图标按钮（设计 10 §4.2）：32×32、图标 16、圆角 6；variant `plain`（空、
// 透明）、`normal`、`primary`、`danger`；选中为 PrimaryContainer / OnPrimaryContainer。
constexpr float kMinSide = 32.0f;
constexpr float kInset = 8.0f;

ButtonPalette paletteOf(const IconButtonView& view) {
    if (view.checked) {
        return ButtonPalette{ColorRole::PrimaryContainer, ColorRole::OnPrimaryContainer,
                             std::nullopt};
    }
    if (view.variant == "normal") {
        return ButtonPalette{ColorRole::SurfaceContainerLowest, ColorRole::OnSurface,
                             ColorRole::Outline};
    }
    if (view.variant == "primary") {
        return ButtonPalette{ColorRole::Primary, ColorRole::OnPrimary, std::nullopt};
    }
    if (view.variant == "danger") {
        return ButtonPalette{ColorRole::Error, ColorRole::OnError, std::nullopt};
    }
    // `plain`、空字符串与未知名称都落到透明默认样式。
    return ButtonPalette{std::nullopt, ColorRole::OnSurface, std::nullopt};
}

ButtonView buttonViewOf(const IconButtonView& view) {
    return ButtonView{
        .theme = view.theme,
        .text = {},
        .bounds = view.bounds,
        .contentBounds = view.contentBounds,
        .dpiScale = view.dpiScale,
        .variant = "normal",
        .enabled = view.enabled,
        .hovered = view.hovered,
        .pressed = view.pressed,
        .focused = view.focused,
        .palette = paletteOf(view),
    };
}

class EverydayIconButtonVisual final : public IconButtonVisual {
public:
    explicit EverydayIconButtonVisual(VisualHost& host) : button_(createButtonVisual(host)) {}

    Size measure(const IconButtonView& view,
                 Size available,
                 std::optional<Size> content) override;
    Shape surface(const IconButtonView& view) const override;
    void stateChanged(const IconButtonView& view) override;
    void paint(PaintContext& context, const IconButtonView& view) override;
    void pressed(const IconButtonView& view, Point position) override;
    void released(const IconButtonView& view) override;
    Color iconColor(const IconButtonView& view) const override;

private:
    std::unique_ptr<ButtonVisual> button_;
};

Size EverydayIconButtonVisual::measure(const IconButtonView& view,
                                       Size available,
                                       std::optional<Size> content) {
    (void)view;
    (void)available;
    const Size icon = content.value_or(Size{});
    return Size{(std::max)(icon.width + 2.0f * kInset, kMinSide),
                (std::max)(icon.height + 2.0f * kInset, kMinSide)};
}

Shape EverydayIconButtonVisual::surface(const IconButtonView& view) const {
    return button_->surface(buttonViewOf(view));
}

void EverydayIconButtonVisual::stateChanged(const IconButtonView& view) {
    button_->stateChanged(buttonViewOf(view));
}

void EverydayIconButtonVisual::paint(PaintContext& context, const IconButtonView& view) {
    button_->paint(context, buttonViewOf(view));
}

void EverydayIconButtonVisual::pressed(const IconButtonView& view, Point position) {
    button_->pressed(buttonViewOf(view), position);
}

void EverydayIconButtonVisual::released(const IconButtonView& view) {
    button_->released(buttonViewOf(view));
}

Color EverydayIconButtonVisual::iconColor(const IconButtonView& view) const {
    return button_->contentColor(buttonViewOf(view));
}

} // namespace

} // namespace jewel::style::everyday

namespace jewel::style {

std::unique_ptr<IconButtonVisual> createIconButtonVisual(VisualHost& host) {
    return std::make_unique<everyday::EverydayIconButtonVisual>(host);
}

} // namespace jewel::style
