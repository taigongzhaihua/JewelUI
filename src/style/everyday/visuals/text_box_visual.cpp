#include <jewel/style/control_visual.hpp>

#include <jewel/animation/tween.hpp>
#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/style/color_role.hpp>

#include <algorithm>
#include <cmath>
#include <string_view>

#include "common.hpp"

namespace jewel::style::everyday {
namespace {

// Everyday 输入框（设计 10 §5.1）：最小高 32、内距 10/6、圆角 6、边框 1，焦点边框
// 2（画在内部，不改变布局）；`outline`（默认）用卡片表面 + Outline，`subtle` 用次级
// 表面；`bare` 供搜索框等复合控件内嵌，只画正文与编辑反馈。
constexpr float kHorizontalPadding = 10.0f;
constexpr float kVerticalPadding = 6.0f;
constexpr float kMinHeight = 32.0f;
constexpr float kMinWidth = 120.0f;
constexpr std::int64_t kColorMs = 160;

enum class Variant : int {
    Outline = 0,
    Subtle = 1,
    Bare = 2,
};

Variant variantOf(const TextBoxView& view) noexcept {
    if (view.variant == "bare") {
        return Variant::Bare;
    }
    if (view.variant == "subtle") {
        return Variant::Subtle;
    }
    return Variant::Outline;
}

class EverydayTextBoxVisual final : public TextBoxVisual {
public:
    explicit EverydayTextBoxVisual(VisualHost& host)
        : host_(host),
          hover_(host.createAnimatedValue(0.0f)),
          focus_(host.createAnimatedValue(0.0f)) {}

    Size measure(const TextBoxView& view, Size available) override;
    Rect contentBox(const TextBoxView& view) const override;
    TextStyle textStyle(const TextBoxView& view, bool placeholder) const override;
    Shape surface(const TextBoxView& view) const override;
    void stateChanged(const TextBoxView& view) override;
    void paint(PaintContext& context, const TextBoxView& view) override;

private:
    Brush containerFill(const TextBoxView& view) const;
    Color borderColor(const TextBoxView& view) const;

    VisualHost& host_;
    anim::AnimatedValue<float> hover_;
    anim::AnimatedValue<float> focus_;
    bool hovered_ = false;
    bool focused_ = false;
};

Rect EverydayTextBoxVisual::contentBox(const TextBoxView& view) const {
    const Rect bounds = view.bounds;
    if (variantOf(view) == Variant::Bare) {
        return bounds;
    }
    // 焦点边框 2 DIP 画在内部：内容仍按 1 DIP 边框 + 内边距排，聚焦时只让边框变粗，
    // 不改变内容位置。
    return Rect{bounds.x + kHorizontalPadding,
                bounds.y + kVerticalPadding,
                (std::max)(bounds.width - 2.0f * kHorizontalPadding, 0.0f),
                (std::max)(bounds.height - 2.0f * kVerticalPadding, 0.0f)};
}

TextStyle EverydayTextBoxVisual::textStyle(const TextBoxView& view, bool placeholder) const {
    const Theme& theme = view.theme;
    if (!view.enabled) {
        return detail::textStyle(host_, theme, TypeScale::BodyLarge,
                                 SolidBrush{detail::disabledText(theme)});
    }
    const ColorRole role =
        placeholder ? ColorRole::OnSurfaceVariant : ColorRole::OnSurface;
    return detail::textStyle(host_, theme, TypeScale::BodyLarge,
                             host_.resolveVisualForeground(theme.brush(role)));
}

Brush EverydayTextBoxVisual::containerFill(const TextBoxView& view) const {
    const Theme& theme = view.theme;
    if (variantOf(view) == Variant::Bare) {
        return Brush::none();
    }
    if (!view.enabled) {
        return host_.resolveVisualBackground(SolidBrush{detail::disabledBackground(theme)});
    }
    const ColorRole role = variantOf(view) == Variant::Subtle ? ColorRole::SurfaceContainerLow
                                                              : ColorRole::SurfaceContainerLowest;
    return host_.resolveVisualBackground(theme.brush(role));
}

Color EverydayTextBoxVisual::borderColor(const TextBoxView& view) const {
    const Theme& theme = view.theme;
    if (!view.enabled) {
        return detail::disabledBorder(theme);
    }
    if (view.hovered) {
        return theme.color(ColorRole::OnSurfaceVariant);
    }
    return theme.color(ColorRole::Outline);
}

Size EverydayTextBoxVisual::measure(const TextBoxView& view, Size available) {
    const float bounded = std::isfinite(available.width) ? available.width : 0.0f;
    const float fieldWidth = bounded > 0.0f ? bounded : 0.0f;
    if (variantOf(view) == Variant::Bare) {
        const TextLayout& layout = view.layout(fieldWidth, !view.hasText);
        const float width = std::isfinite(available.width) ? fieldWidth : layout.width();
        return Size{width, (std::max)(layout.height(), 0.0f)};
    }
    const float textWidth = (std::max)(fieldWidth - 2.0f * kHorizontalPadding, 0.0f);
    const TextLayout& layout = view.layout(textWidth, !view.hasText);
    const float width = (std::max)(fieldWidth, kMinWidth);
    const float height = (std::max)(layout.height() + 2.0f * kVerticalPadding, kMinHeight);
    if (!view.multiline && view.hasText) {
        return Size{(std::max)((std::max)(layout.width() + 2.0f * kHorizontalPadding, kMinWidth),
                              fieldWidth),
                    height};
    }
    return Size{width, height};
}

Shape EverydayTextBoxVisual::surface(const TextBoxView& view) const {
    if (variantOf(view) == Variant::Bare) {
        return rectShape(view.bounds);
    }
    return detail::roundedRect(host_, view.theme, view.bounds, ShapeScale::Small);
}

void EverydayTextBoxVisual::stateChanged(const TextBoxView& view) {
    if (variantOf(view) == Variant::Bare) {
        return;
    }
    if (view.hovered != hovered_) {
        hovered_ = view.hovered;
        const std::int64_t ms = view.hovered ? 140 : 180;
        const anim::Duration duration = detail::scaledDuration(view.theme, ms);
        host_.animateVisual(anim::tween(hover_, view.hovered ? 1.0f : 0.0f, duration,
                                        view.hovered ? detail::kEaseOut
                                                     : detail::kEaseInOutSine));
    }
    if (view.focused != focused_) {
        focused_ = view.focused;
        const anim::Duration duration = detail::scaledDuration(view.theme, kColorMs);
        host_.animateVisual(anim::tween(focus_, view.focused ? 1.0f : 0.0f, duration,
                                        view.focused ? detail::kEaseOutBack
                                                     : detail::kEaseInOutSine));
    }
}

void EverydayTextBoxVisual::paint(PaintContext& context, const TextBoxView& view) {
    const Theme& theme = view.theme;
    const Rect bounds = view.bounds;
    const Variant variant = variantOf(view);
    if (variant != Variant::Bare) {
        const Shape background = surface(view);
        const float focus = std::clamp(focus_.get(), 0.0f, 1.0f);
        const float hover = std::clamp(hover_.get(), 0.0f, 1.0f);
        const Brush container = containerFill(view);
        if (!container.isNone()) {
            context.drawShape(background, container);
        }
        if (view.enabled && hover > 0.0f && focus < 1.0f) {
            context.drawShape(
                background,
                SolidBrush{theme.color(ColorRole::OnSurfaceVariant)
                               .withAlpha((detail::isDark(theme) ? detail::kHoverAlphaDark
                                                                 : detail::kHoverAlphaLight) *
                                          hover * (1.0f - focus))});
        }
        // 边框：静止/悬停 1 DIP；焦点为 2 DIP Primary 纯色，底层静态边框保持不动。
        BorderStyle rest = detail::uniformBorder(borderColor(view), detail::kStroke);
        if (const BorderStyle resolved = host_.resolveVisualBorder(rest); !resolved.isEmpty()) {
            context.drawBorder(background, resolved);
        }
        if (view.enabled && focus > 0.0f) {
            BorderStyle focused = detail::uniformBorder(
                theme.color(ColorRole::Primary).withAlpha(focus), detail::kFocusWidth);
            if (const BorderStyle resolved = host_.resolveVisualBorder(focused);
                !resolved.isEmpty()) {
                context.drawBorder(background, resolved);
            }
        }
    }

    const Rect content = contentBox(view);
    if (content.isEmpty()) {
        return;
    }
    const TextLayout& layout = view.layout(content.width, view.placeholderVisible);
    const float originY =
        view.multiline ? content.y - view.scrollOffset
                       : content.y + (content.height - layout.height()) * 0.5f;
    const Point origin{content.x - view.horizontalScrollOffset, originY};
    context.pushClip(rectShape(content));
    if (view.selectionLength > 0 && !view.placeholderVisible) {
        const Brush selection =
            SolidBrush{theme.color(ColorRole::Primary).withAlpha(0.24f)};
        for (const Rect& rect : layout.selectionRect(view.selectionStart,
                                                     view.selectionStart + view.selectionLength)) {
            context.drawShape(
                rectShape(Rect{origin.x + rect.x, origin.y + rect.y, rect.width, rect.height}),
                selection);
        }
    }
    context.drawText(layout, origin);
    if (view.compositionVisible && view.enabled) {
        const Brush underline = SolidBrush{theme.color(ColorRole::Primary)};
        for (const Rect& rect :
             layout.selectionRect(view.caret, view.caret + view.compositionLength)) {
            context.drawShape(rectShape(Rect{origin.x + rect.x,
                                             origin.y + rect.y + rect.height - 1.0f,
                                             rect.width, 1.0f}),
                              underline);
        }
    }
    if (view.showCaret) {
        const Rect caretRect = layout.caretRect(view.caret);
        context.drawShape(rectShape(Rect{origin.x + caretRect.x, origin.y + caretRect.y,
                                         view.caretWidth, caretRect.height}),
                          theme.brush(ColorRole::Primary));
    }
    context.popClip();
    if (view.multiline) {
        const float overflow = (std::max)(layout.height() - content.height, 0.0f);
        if (overflow > 0.0f && layout.height() > 0.0f) {
            const float trackHeight = content.height;
            const float thumbHeight =
                (std::max)(trackHeight * (content.height / layout.height()), 8.0f);
            const float travel = trackHeight - thumbHeight;
            const float t = std::clamp(view.scrollOffset / overflow, 0.0f, 1.0f);
            const float thumbY = content.y + travel * t;
            context.drawShape(rectShape(Rect{content.right() - 3.0f, thumbY, 3.0f, thumbHeight},
                                        CornerRadii::uniform(1.5f)),
                              SolidBrush{theme.color(ColorRole::OnSurfaceVariant)
                                             .withAlpha(0.38f)});
        }
    }
}

} // namespace

} // namespace jewel::style::everyday

namespace jewel::style {

std::unique_ptr<TextBoxVisual> createTextBoxVisual(VisualHost& host) {
    return std::make_unique<everyday::EverydayTextBoxVisual>(host);
}

} // namespace jewel::style
