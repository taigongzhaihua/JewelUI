#include <jewel/style/control_visual.hpp>

#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/graphics/svg_document.hpp>
#include <jewel/style/color_role.hpp>

#include <algorithm>
#include <cmath>

#include "common.hpp"
#include "feedback.hpp"

namespace jewel::style::everyday {
namespace {

// Everyday 搜索框（设计 10 §5.1）：最小高 32、圆角 6；左侧图标 16、左距 10、文字间距 8；
// 清除目标 28×28、图标 14；容器表面与边框与 TextBox 的 `outline` 一致，内部文本框
// 使用 `bare` 变体绘制，不重复外框。
constexpr float kMinHeight = 32.0f;
constexpr float kMinWidth = 160.0f;
constexpr float kLeadingPadding = 10.0f;
constexpr float kIconSize = 16.0f;
constexpr float kLeadingGap = 8.0f;
constexpr float kTrailingPadding = 4.0f;
constexpr float kClearSize = 28.0f;
constexpr float kClearIcon = 14.0f;

Rect clearButtonRect(const SearchBoxView& view) {
    const Rect& bounds = view.bounds;
    return Rect{bounds.right() - kTrailingPadding - kClearSize,
                bounds.y + (bounds.height - kClearSize) * 0.5f, kClearSize, kClearSize};
}

class EverydaySearchBoxVisual final : public SearchBoxVisual {
public:
    explicit EverydaySearchBoxVisual(VisualHost& host)
        : host_(host), container_(host), clear_(host) {}

    float leadingInset(const SearchBoxView& view) const override;
    float trailingInset(const SearchBoxView& view) const override;
    Size measure(const SearchBoxView& view, Size available, Size field) override;
    Rect fieldBounds(const SearchBoxView& view) const override;
    bool clearButtonAt(const SearchBoxView& view, Point position) const override;
    Shape surface(const SearchBoxView& view) const override;
    void stateChanged(const SearchBoxView& view) override;
    void clearPressed(const SearchBoxView& view, Point position) override;
    void clearReleased(const SearchBoxView& view) override;
    void paint(PaintContext& context, const SearchBoxView& view) override;

private:
    void paintIcon(PaintContext& context,
                   const Rect& box,
                   const SvgDocument& document,
                   Color tint,
                   float size) const;

    VisualHost& host_;
    detail::InteractionFeedback container_;
    detail::InteractionFeedback clear_;
};

float EverydaySearchBoxVisual::leadingInset(const SearchBoxView& view) const {
    (void)view;
    return kLeadingPadding + kIconSize + kLeadingGap;
}

float EverydaySearchBoxVisual::trailingInset(const SearchBoxView& view) const {
    (void)view;
    return kTrailingPadding + kClearSize;
}

Size EverydaySearchBoxVisual::measure(const SearchBoxView& view, Size available, Size field) {
    const float insets = leadingInset(view) + trailingInset(view);
    const float natural = (std::max)(field.width + insets, kMinWidth);
    const float width =
        std::isfinite(available.width) ? std::max(available.width, kMinWidth) : natural;
    return Size{width, (std::max)(field.height, kMinHeight)};
}

Rect EverydaySearchBoxVisual::fieldBounds(const SearchBoxView& view) const {
    const Rect& bounds = view.bounds;
    const float leading = leadingInset(view);
    const float trailing = trailingInset(view);
    return Rect{bounds.x + leading, bounds.y,
                (std::max)(bounds.width - leading - trailing, 0.0f), bounds.height};
}

bool EverydaySearchBoxVisual::clearButtonAt(const SearchBoxView& view, Point position) const {
    if (!view.hasText) {
        return false;
    }
    const Rect button = clearButtonRect(view);
    return button.width > 0.0f && button.height > 0.0f && button.contains(position);
}

Shape EverydaySearchBoxVisual::surface(const SearchBoxView& view) const {
    return detail::roundedRect(host_, view.theme, view.bounds, ShapeScale::Small);
}

void EverydaySearchBoxVisual::stateChanged(const SearchBoxView& view) {
    container_.stateChanged(view.theme, view.enabled, view.hovered, false, view.focused);
    clear_.stateChanged(view.theme, view.enabled && view.hasText, view.clearHovered,
                        view.clearPressed, false);
}

void EverydaySearchBoxVisual::clearPressed(const SearchBoxView& view, Point position) {
    clear_.pressed(view.theme, position);
}

void EverydaySearchBoxVisual::clearReleased(const SearchBoxView& view) {
    clear_.released(view.theme);
}

void EverydaySearchBoxVisual::paintIcon(PaintContext& context,
                                       const Rect& box,
                                       const SvgDocument& document,
                                       Color tint,
                                       float size) const {
    if (document.isEmpty()) {
        return;
    }
    const float actual = (std::min)(size, (std::min)(box.width, box.height));
    if (!(actual > 0.0f)) {
        return;
    }
    const Rect target{box.x + (box.width - actual) * 0.5f, box.y + (box.height - actual) * 0.5f,
                      actual, actual};
    const Transform2D transform =
        document.placement(Size{actual, actual}, SvgAspectRatio{SvgAlign::MidMid, false})
            .then(Transform2D::translation(Point{target.x, target.y}));
    for (const SvgShape& shape : document.toShapes(SvgPalette{.currentColor = tint})) {
        const SvgShape placed = shape.transformed(transform);
        if (placed.shape.isEmpty()) {
            continue;
        }
        if (!placed.clip.isEmpty()) {
            context.pushClip(placed.clip);
        }
        context.drawShape(placed.shape, placed.fill, placed.stroke);
        if (!placed.clip.isEmpty()) {
            context.popClip();
        }
    }
}

void EverydaySearchBoxVisual::paint(PaintContext& context, const SearchBoxView& view) {
    const Rect& bounds = view.bounds;
    if (!(bounds.width > 0.0f) || !(bounds.height > 0.0f)) {
        return;
    }
    const Theme& theme = view.theme;
    const Shape shape = surface(view);
    const ColorRole fillRole =
        view.variant == "subtle" ? ColorRole::SurfaceContainerLow
                                 : ColorRole::SurfaceContainerLowest;
    if (view.enabled) {
        const Brush container = host_.resolveVisualBackground(theme.brush(fillRole));
        if (!container.isNone()) {
            context.drawShape(shape, container);
        }
        container_.paintStateLayers(context, theme, shape, detail::neutralFeedback(theme));
    } else {
        const Brush disabled =
            host_.resolveVisualBackground(SolidBrush{detail::disabledBackground(theme)});
        if (!disabled.isNone()) {
            context.drawShape(shape, disabled);
        }
    }
    const Color borderColor =
        !view.enabled ? detail::disabledBorder(theme)
                      : (view.hovered ? theme.color(ColorRole::OnSurfaceVariant)
                                      : theme.color(ColorRole::Outline));
    BorderStyle border = detail::uniformBorder(borderColor, detail::kStroke);
    if (const BorderStyle resolved = host_.resolveVisualBorder(border); !resolved.isEmpty()) {
        context.drawBorder(shape, resolved);
    }
    if (view.enabled) {
        container_.paintFocus(context, theme, shape);
    }

    const Color iconTint =
        view.enabled ? theme.color(ColorRole::OnSurfaceVariant) : detail::disabledText(theme);
    const Rect leadingBox{bounds.x + kLeadingPadding,
                          bounds.y + (bounds.height - kIconSize) * 0.5f, kIconSize, kIconSize};
    paintIcon(context, leadingBox, standardIcon<StandardIcon::Search>(), iconTint, kIconSize);

    if (view.hasText) {
        const Rect button = clearButtonRect(view);
        if (button.width > 0.0f && button.height > 0.0f) {
            const Shape clearShape = detail::roundedRect(host_, button, kClearSize * 0.5f);
            if (view.enabled) {
                const detail::FeedbackColors colors = detail::neutralFeedback(theme);
                clear_.paintStateLayers(context, theme, clearShape, colors);
                clear_.paintRipple(context, theme, clearShape, button, colors);
            }
            paintIcon(context, button, standardIcon<StandardIcon::Close>(), iconTint,
                      kClearIcon);
        }
    }
}

} // namespace

} // namespace jewel::style::everyday

namespace jewel::style {

std::unique_ptr<SearchBoxVisual> createSearchBoxVisual(VisualHost& host) {
    return std::make_unique<everyday::EverydaySearchBoxVisual>(host);
}

} // namespace jewel::style
