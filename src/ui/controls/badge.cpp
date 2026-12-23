#include <jewel/ui/controls/badge.hpp>

#include <jewel/animation/animated_value.hpp>
#include <jewel/ui/paint_context.hpp>
#include <jewel/ui/widget.hpp>

#include <limits>
#include <memory>
#include <optional>
#include <utility>

namespace jewel {

Badge::Badge() { focusable(false); }

Badge::Badge(std::string text) : text_(std::move(text)) { focusable(false); }

Badge::Badge(Dispatcher& dispatcher) : Control(dispatcher) { focusable(false); }

Element Badge::attach(Element child, const BadgeOptions& options) {
    if (!child.isValid()) {
        return child;
    }
    return child.withProperty(AttachedTextProperty, options.text)
        .withProperty(AnchorProperty, options.anchor)
        .withProperty(OffsetXProperty, options.offset.x)
        .withProperty(OffsetYProperty, options.offset.y);
}

void Badge::attach(Widget& widget, const BadgeOptions& options) {
    widget.setProperty(AttachedTextProperty, options.text)
        .setProperty(AnchorProperty, options.anchor)
        .setProperty(OffsetXProperty, options.offset.x)
        .setProperty(OffsetYProperty, options.offset.y);
}

void Badge::detach(Widget& widget) {
    widget.clearAttached(AttachedTextProperty);
    widget.clearAttached(AnchorProperty);
    widget.clearAttached(OffsetXProperty);
    widget.clearAttached(OffsetYProperty);
}

std::optional<BadgeOptions> Badge::optionsOf(const Widget& widget) {
    if (!widget.hasAttached(AttachedTextProperty)) {
        return std::nullopt;
    }
    BadgeOptions options;
    options.text = widget.getProperty(AttachedTextProperty);
    const auto anchor = widget.getProperty(AnchorProperty);
    options.anchor = anchor >= BadgeAnchor::TopLeft && anchor <= BadgeAnchor::BottomRight
                         ? anchor : BadgeAnchor::TopRight;
    options.offset.x = widget.getProperty(OffsetXProperty);
    options.offset.y = widget.getProperty(OffsetYProperty);
    return options;
}

Badge& Badge::text(std::string value) {
    setProperty(TextProperty, std::move(value));
    return *this;
}

void Badge::writeText(std::string value) {
    if (text_ == value) {
        return;
    }
    text_ = std::move(value);
    // 空与非空之间切换会改形态与尺寸；文字改了就算尺寸不变也要重录文字。
    detail::invalidateMeasureAndPaint(*this);
}

style::BadgeView Badge::view() const {
    return style::BadgeView{
        .theme = theme(),
        .text = text_,
        .bounds = localBounds(),
        .dpiScale = dpiScale(),
    };
}

Size Badge::measure(Size availableSize) { return visual_->measure(view(), availableSize); }

void Badge::paint(PaintContext& context) { visual_->paint(context, view()); }

bool Badge::hitTestCore(Point localPoint,
                        const HitTestOptions& options,
                        HitTestResult& result) const {
    (void)localPoint;
    (void)options;
    (void)result;
    // 独立徽标只是状态标记，永不成为命中目标，叠在可交互控件上时不挡点击。
    return false;
}

void Badge::collectProperties(std::vector<PropertyEntry>& properties) const {
    Control::collectProperties(properties);
    addProperty(properties, TextProperty, text_);
}

namespace {

// 附着徽标只吃主题令牌：锚点控件上的背景/前景/字体覆盖（例如按钮的配色）不应
// 染到徽标上，因此这里提供一个原样返回令牌的 VisualHost。
class AttachedBadgeHost final : public style::VisualHost {
public:
    anim::AnimationHandle animateVisual(anim::Animation) override { return {}; }

    anim::AnimatedValue<float> createAnimatedValue(float initial) override {
        return anim::AnimatedValue<float>(initial);
    }

    Brush resolveVisualBackground(const Brush& token) const override { return token; }

    Brush resolveVisualForeground(const Brush& token) const override { return token; }

    BorderStyle resolveVisualBorder(const BorderStyle& token) const override { return token; }

    ShadowStyle resolveVisualShadow(const ShadowStyle& token) const override { return token; }

    CornerRadii resolveVisualCorners(const CornerRadii& token) const override { return token; }

    CornerSmoothing resolveVisualSmoothing(const CornerSmoothing& token) const override {
        return token;
    }

    Font resolveVisualFont(const Font& token) const override { return token; }
};

Point anchorPoint(const Rect& bounds, BadgeAnchor anchor) noexcept {
    const float centerX = bounds.x + bounds.width * 0.5f;
    const float centerY = bounds.y + bounds.height * 0.5f;
    const float right = bounds.x + bounds.width;
    const float bottom = bounds.y + bounds.height;
    switch (anchor) {
    case BadgeAnchor::TopLeft:
        return Point{bounds.x, bounds.y};
    case BadgeAnchor::Top:
        return Point{centerX, bounds.y};
    case BadgeAnchor::Left:
        return Point{bounds.x, centerY};
    case BadgeAnchor::Center:
        return Point{centerX, centerY};
    case BadgeAnchor::Right:
        return Point{right, centerY};
    case BadgeAnchor::BottomLeft:
        return Point{bounds.x, bottom};
    case BadgeAnchor::Bottom:
        return Point{centerX, bottom};
    case BadgeAnchor::BottomRight:
        return Point{right, bottom};
    case BadgeAnchor::TopRight:
    default:
        return Point{right, bounds.y};
    }
}

} // namespace

void Badge::paintAttached(PaintContext& context, const Widget& widget, const std::string& text) {
    AttachedBadgeHost host;
    const std::unique_ptr<style::BadgeVisual> visual = style::createBadgeVisual(host);
    if (!visual) {
        return;
    }
    const Rect anchor = widget.localBounds();
    style::BadgeView view{widget.theme(), text, Rect{}, widget.dpiScale()};
    constexpr float kUnbounded = std::numeric_limits<float>::infinity();
    const Size badgeSize = visual->measure(view, Size{kUnbounded, kUnbounded});
    if (!(badgeSize.width > 0.0f) || !(badgeSize.height > 0.0f)) {
        return;
    }
    const Point attachment = anchorPoint(anchor, widget.getProperty(AnchorProperty));
    view.bounds = Rect{attachment.x - badgeSize.width * 0.5f + widget.getProperty(OffsetXProperty),
                       attachment.y - badgeSize.height * 0.5f + widget.getProperty(OffsetYProperty),
                       badgeSize.width,
                       badgeSize.height};
    visual->paint(context, view);
}

} // namespace jewel
