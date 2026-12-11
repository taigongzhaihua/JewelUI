#include <jewel/style/control_visual.hpp>

#include <algorithm>
#include <memory>
#include <optional>
#include <string_view>

namespace jewel::style::md3 {
namespace {

// MD3 图标按钮几何：40 DIP 见方，图标 24 DIP，四周 8 DIP。
constexpr float kMinSide = 40.0f;
constexpr float kInset = 8.0f;

// 图标按钮就是"没有标签、内容是图标的按钮"：容器、状态层、水波纹、按压缩放的形状变形
// 与焦点环全部交给 `button_visual.cpp`，这里只提供 MD3 图标按钮自己的令牌表。以前这里
// 另画了一套，结果是 opaque 容器的样式（filled/tonal）按下去既没有状态层也没有水波纹
// ——与普通按钮不一致，而且修不胜修。
//
// 配色按 `m3.material.io/components/icon-buttons` 的两态令牌表走，因此每种样式在选中与
// 未选中之间一定看得出区别；容器为空表示没有容器（透明），轮廓为空表示不画。
ButtonPalette paletteOf(const IconButtonView& view) {
    const std::string_view variant = view.variant == "filled" || view.variant == "tonal" ||
                                             view.variant == "outlined"
                                         ? view.variant
                                         : std::string_view{"standard"};
    if (variant == "filled") {
        return view.checked
                   ? ButtonPalette{ColorRole::Primary, ColorRole::OnPrimary, std::nullopt}
                   : ButtonPalette{ColorRole::SurfaceContainerHighest, ColorRole::Primary,
                                   std::nullopt};
    }
    if (variant == "tonal") {
        return view.checked
                   ? ButtonPalette{ColorRole::Secondary, ColorRole::OnSecondary, std::nullopt}
                   : ButtonPalette{ColorRole::SecondaryContainer,
                                   ColorRole::OnSecondaryContainer, std::nullopt};
    }
    if (variant == "outlined") {
        // 选中时换反色容器、去掉轮廓：容器色本身就把它和表面分开了（与芯片同一条取舍）。
        return view.checked
                   ? ButtonPalette{ColorRole::InverseSurface, ColorRole::InverseOnSurface,
                                   std::nullopt}
                   : ButtonPalette{std::nullopt, ColorRole::OnSurfaceVariant, ColorRole::Outline};
    }
    // standard：没有容器、没有轮廓，只有图标颜色在选中时升到 `primary`。
    return ButtonPalette{std::nullopt,
                         view.checked ? ColorRole::Primary : ColorRole::OnSurfaceVariant,
                         std::nullopt};
}

// 图标按钮的字段与按钮同构，只差"没有标签"（文本留空）与配色表。样式名固定成 `text`：
// 变体自带的容器、轮廓与高度层级都由上面的令牌表接管，避免叠两层令牌。
ButtonView buttonViewOf(const IconButtonView& view) {
    return ButtonView{
        .theme = view.theme,
        .text = {},
        .bounds = view.bounds,
        .contentBounds = view.contentBounds,
        .dpiScale = view.dpiScale,
        .variant = "text",
        .enabled = view.enabled,
        .hovered = view.hovered,
        .pressed = view.pressed,
        .focused = view.focused,
        .palette = paletteOf(view),
    };
}

class Md3IconButtonVisual final : public IconButtonVisual {
public:
    explicit Md3IconButtonVisual(VisualHost& host) : button_(createButtonVisual(host)) {}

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
    // 外观实现：悬停/按下/焦点的状态层、水波纹与按压缩放都在它身上。
    std::unique_ptr<ButtonVisual> button_;
};

Size Md3IconButtonVisual::measure(const IconButtonView& view,
                                  Size available,
                                  std::optional<Size> content) {
    // 尺寸仍按图标算：按钮的测量是"标签排版 + 内边距"，空标签会得到一条很窄的胶囊。
    // 40 DIP 见方、图标四周 8 DIP 是 MD3 图标按钮的规格。
    (void)view;
    (void)available;
    const Size icon = content.value_or(Size{});
    return Size{(std::max)(icon.width + kInset * 2.0f, kMinSide),
                (std::max)(icon.height + kInset * 2.0f, kMinSide)};
}

Shape Md3IconButtonVisual::surface(const IconButtonView& view) const {
    return button_->surface(buttonViewOf(view));
}

void Md3IconButtonVisual::stateChanged(const IconButtonView& view) {
    button_->stateChanged(buttonViewOf(view));
}

void Md3IconButtonVisual::paint(PaintContext& context, const IconButtonView& view) {
    // 标签为空，因此这里只画容器、状态层、水波纹与焦点环，不画文字。
    button_->paint(context, buttonViewOf(view));
}

void Md3IconButtonVisual::pressed(const IconButtonView& view, Point position) {
    button_->pressed(buttonViewOf(view), position);
}

void Md3IconButtonVisual::released(const IconButtonView& view) {
    button_->released(buttonViewOf(view));
}

Color Md3IconButtonVisual::iconColor(const IconButtonView& view) const {
    // 图标就是"标签"：按钮的标签色在这里当作图标色，包换配色时图标跟着换。
    return button_->contentColor(buttonViewOf(view));
}

} // namespace
} // namespace jewel::style::md3

namespace jewel::style {

std::unique_ptr<IconButtonVisual> createIconButtonVisual(VisualHost& host) {
    return std::make_unique<md3::Md3IconButtonVisual>(host);
}

} // namespace jewel::style
