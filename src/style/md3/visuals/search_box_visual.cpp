#include <jewel/style/control_visual.hpp>

#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/graphics/stroke_style.hpp>
#include <jewel/graphics/svg_document.hpp>
#include <jewel/style/color_role.hpp>
#include <jewel/ui/control_paint.hpp>

#include <algorithm>
#include <cmath>

#include "interaction_feedback.hpp"

namespace jewel::style::md3 {
namespace {

// MD3 搜索栏：高 56 DIP、胶囊容器（SurfaceContainerHigh）、前置 24 DIP 搜索图标、
// 尾部 40 DIP 圆形清除按钮。左右留白按 4 DIP 网格给出。
constexpr float kHeight = 56.0f;
constexpr float kMinWidth = 240.0f;
constexpr float kLeadingPadding = 16.0f;
constexpr float kTrailingPadding = 8.0f;
constexpr float kIconSize = 24.0f;
constexpr float kLeadingGap = 12.0f;
constexpr float kClearGap = 4.0f;
constexpr float kClearButtonSize = 40.0f;
constexpr float kOutlineWidth = 1.0f;
// 焦点环中线相对容器轮廓的偏移，与按钮一致（见 button_visual.cpp）。
constexpr float kFocusRingOffset = 3.5f;
// 禁用内容的统一不透明度（与按钮、文本框一致）。
constexpr float kDisabledContentAlpha = 0.38f;
constexpr float kDisabledContainerAlpha = 0.04f;
constexpr float kDisabledOutlineAlpha = 0.12f;

enum class Variant : int {
    Filled = 0,
    Outlined = 1,
};

Variant variantOf(const SearchBoxView& view) noexcept {
    return view.variant == "outlined" ? Variant::Outlined : Variant::Filled;
}

Rect clearButtonRect(const SearchBoxView& view) {
    const Rect& bounds = view.bounds;
    const float x = bounds.x + bounds.width - kTrailingPadding - kClearButtonSize;
    const float y = bounds.y + (bounds.height - kClearButtonSize) * 0.5f;
    return Rect{x, y, kClearButtonSize, kClearButtonSize};
}

// MD3 搜索框外观：胶囊容器、搜索图标、清除按钮与状态层/焦点环；文本框由子控件绘制。
class Md3SearchBoxVisual final : public SearchBoxVisual {
public:
    explicit Md3SearchBoxVisual(VisualHost& host)
        : host_(host), bar_(host), clear_(host) {}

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
    Shape pillShape(const SearchBoxView& view, const Rect& box) const;
    void paintIcon(PaintContext& context,
                   const Rect& box,
                   StandardIcon icon,
                   const Color& tint) const;

    VisualHost& host_;
    InteractionFeedback bar_;
    InteractionFeedback clear_;
};

float Md3SearchBoxVisual::leadingInset(const SearchBoxView& view) const {
    (void)view;
    return kLeadingPadding + kIconSize + kLeadingGap;
}

float Md3SearchBoxVisual::trailingInset(const SearchBoxView& view) const {
    (void)view;
    return kClearGap + kClearButtonSize + kTrailingPadding;
}

Size Md3SearchBoxVisual::measure(const SearchBoxView& view, Size available, Size field) {
    const float insets = leadingInset(view) + trailingInset(view);
    const float natural = (std::max)(field.width + insets, kMinWidth);
    const float width =
        std::isfinite(available.width) ? (std::max)(available.width, kMinWidth) : natural;
    const float height = (std::max)(field.height, kHeight);
    return Size{width, height};
}

Rect Md3SearchBoxVisual::fieldBounds(const SearchBoxView& view) const {
    const Rect& bounds = view.bounds;
    const float leading = leadingInset(view);
    const float trailing = trailingInset(view);
    return Rect{bounds.x + leading, bounds.y,
                (std::max)(bounds.width - leading - trailing, 0.0f), bounds.height};
}

bool Md3SearchBoxVisual::clearButtonAt(const SearchBoxView& view, Point position) const {
    if (!view.hasText) {
        return false;
    }
    const Rect button = clearButtonRect(view);
    return button.width > 0.0f && button.height > 0.0f && button.contains(position);
}

Shape Md3SearchBoxVisual::pillShape(const SearchBoxView& view, const Rect& box) const {
    const float shorter = (std::max)(
        0.0f, (std::min)((std::max)(box.width, 0.0f), (std::max)(box.height, 0.0f)));
    const float radius = view.theme.cornerRadius(ShapeScale::Full, shorter);
    return rectShape(box, host_.resolveVisualCorners(CornerRadii::uniform(radius)),
                     host_.resolveVisualSmoothing(CornerSmoothing{}));
}

Shape Md3SearchBoxVisual::surface(const SearchBoxView& view) const {
    return pillShape(view, view.bounds);
}

void Md3SearchBoxVisual::stateChanged(const SearchBoxView& view) {
    bar_.stateChanged(view.theme, view.enabled && view.hovered, false,
                      view.enabled && view.focused);
    clear_.stateChanged(view.theme, view.enabled && view.hasText && view.clearHovered,
                        view.enabled && view.hasText && view.clearPressed, false);
}

void Md3SearchBoxVisual::clearPressed(const SearchBoxView& view, Point position) {
    (void)view;
    clear_.pressed(position);
}

void Md3SearchBoxVisual::clearReleased(const SearchBoxView& view) {
    (void)view;
    clear_.released();
}

void Md3SearchBoxVisual::paintIcon(PaintContext& context,
                                   const Rect& box,
                                   StandardIcon icon,
                                   const Color& tint) const {
    const SvgDocument document = standardIcon(icon);
    if (document.isEmpty()) {
        return;
    }
    const float size = (std::min)(kIconSize, (std::min)(box.width, box.height));
    if (!(size > 0.0f)) {
        return;
    }
    const Rect target{box.x + (box.width - size) * 0.5f, box.y + (box.height - size) * 0.5f,
                      size, size};
    const Transform2D transform =
        document.placement(Size{size, size}, SvgAspectRatio{SvgAlign::MidMid, false})
            .then(Transform2D::translation(Point{target.x, target.y}));
    for (const SvgShape& shape : document.toShapes(SvgPalette{.currentColor = tint})) {
        const Shape geometry = shape.shape.transformed(transform);
        if (geometry.isEmpty()) {
            continue;
        }
        const Shape clip = shape.clip.isEmpty() ? Shape{} : shape.clip.transformed(transform);
        if (!clip.isEmpty()) {
            context.pushClip(clip);
        }
        context.drawShape(geometry, shape.fill, shape.stroke);
        if (!clip.isEmpty()) {
            context.popClip();
        }
    }
}

void Md3SearchBoxVisual::paint(PaintContext& context, const SearchBoxView& view) {
    const Rect& bounds = view.bounds;
    if (!(bounds.width > 0.0f) || !(bounds.height > 0.0f)) {
        return;
    }
    const Theme& theme = view.theme;
    const Shape shape = surface(view);
    const Variant variant = variantOf(view);

    if (variant == Variant::Filled) {
        Brush container = Brush::none();
        if (view.enabled) {
            container = host_.resolveVisualBackground(
                theme.brush(ColorRole::SurfaceContainerHigh));
        } else {
            container = SolidBrush{
                theme.color(ColorRole::OnSurface).withAlpha(kDisabledContainerAlpha)};
        }
        if (!container.isNone()) {
            context.drawShape(shape, container);
        }
    }
    if (view.enabled) {
        bar_.paintStateLayers(context, shape, theme.color(ColorRole::OnSurface));
    }
    if (variant == Variant::Outlined) {
        BorderStyle outline;
        const Color color =
            view.enabled ? theme.color(ColorRole::Outline)
                         : theme.color(ColorRole::OnSurface).withAlpha(kDisabledOutlineAlpha);
        for (const BorderEdge edge : {BorderEdge::Top, BorderEdge::Right, BorderEdge::Bottom,
                                      BorderEdge::Left}) {
            outline.edge(edge).width = kOutlineWidth;
            outline.edge(edge).brush = SolidBrush{color};
        }
        if (const BorderStyle border = host_.resolveVisualBorder(outline); !border.isEmpty()) {
            context.drawBorder(shape, border);
        }
    }

    const Color iconTint =
        view.enabled ? theme.color(ColorRole::OnSurfaceVariant)
                     : theme.color(ColorRole::OnSurface).withAlpha(kDisabledContentAlpha);
    const Rect leadingIconBox{bounds.x + kLeadingPadding,
                              bounds.y + (bounds.height - kIconSize) * 0.5f, kIconSize,
                              kIconSize};
    paintIcon(context, leadingIconBox, StandardIcon::Search, iconTint);

    if (view.hasText) {
        const Rect button = clearButtonRect(view);
        if (button.width > 0.0f && button.height > 0.0f) {
            const Shape circle = pillShape(view, button);
            clear_.paintStateLayers(context, circle, iconTint);
            clear_.paintRipple(context, circle, button, iconTint);
            paintIcon(context, button, StandardIcon::Close, iconTint);
        }
    }
    if (view.enabled) {
        bar_.paintFocus(context, theme, shape, kFocusRingOffset);
    }
}

} // namespace

} // namespace jewel::style::md3

namespace jewel::style {

std::unique_ptr<SearchBoxVisual> createSearchBoxVisual(VisualHost& host) {
    return std::make_unique<md3::Md3SearchBoxVisual>(host);
}

} // namespace jewel::style
