#include <jewel/ui/controls/badge.hpp>

#include <jewel/animation/animated_value.hpp>
#include <jewel/ui/paint_context.hpp>
#include <jewel/ui/widget.hpp>

#include <limits>
#include <memory>
#include <optional>
#include <utility>

#include "ui/badge_internal.hpp"

namespace jewel {

namespace detail {
inline const char kBadgeTextTag = 0;
inline const char kBadgeOffsetXTag = 0;
inline const char kBadgeOffsetYTag = 0;
} // namespace detail

Badge::Badge() { focusable(false); }

Badge::Badge(std::string text) : text_(std::move(text)) { focusable(false); }

Badge::Badge(Dispatcher& dispatcher) : Control(dispatcher) { focusable(false); }

TypeId Badge::textProperty() noexcept { return TypeId{&detail::kBadgeTextTag}; }

TypeId Badge::offsetXProperty() noexcept { return TypeId{&detail::kBadgeOffsetXTag}; }

TypeId Badge::offsetYProperty() noexcept { return TypeId{&detail::kBadgeOffsetYTag}; }

Element Badge::attach(Element child, const BadgeOptions& options) {
    if (!child.isValid()) {
        return child;
    }
    child = child.withAttached(textProperty(), AttachedValue(options.text));
    child = child.withAttached(offsetXProperty(), AttachedValue(options.offset.x));
    child = child.withAttached(offsetYProperty(), AttachedValue(options.offset.y));
    return child;
}

void Badge::attach(Widget& widget, const BadgeOptions& options) {
    widget.attached(textProperty(), options.text);
    widget.attached(offsetXProperty(), options.offset.x);
    widget.attached(offsetYProperty(), options.offset.y);
}

void Badge::detach(Widget& widget) {
    widget.clearAttached(textProperty());
    widget.clearAttached(offsetXProperty());
    widget.clearAttached(offsetYProperty());
}

std::optional<BadgeOptions> Badge::optionsOf(const Widget& widget) {
    if (!widget.hasAttached(textProperty())) {
        return std::nullopt;
    }
    BadgeOptions options;
    options.text = widget.attachedOr<std::string>(textProperty(), std::string{});
    options.offset.x = widget.attachedOr<float>(offsetXProperty(), 0.0f);
    options.offset.y = widget.attachedOr<float>(offsetYProperty(), 0.0f);
    return options;
}

Badge& Badge::text(std::string value) {
    setProperty(TextKey, std::move(value));
    return *this;
}

void Badge::writeText(std::string value) {
    if (text_ == value) {
        return;
    }
    text_ = std::move(value);
    // 空与非空之间切换会改形态与尺寸；文字改了就算尺寸不变也要重录文字。
    invalidateMeasure();
    invalidatePaint();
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
    addProperty(properties, TextKey, text_);
}

namespace detail {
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

} // namespace

bool hasAttachedBadge(const Widget& widget) { return Badge::optionsOf(widget).has_value(); }

void paintAttachedBadge(PaintContext& context, const Widget& widget) {
    const std::optional<BadgeOptions> options = Badge::optionsOf(widget);
    if (!options.has_value()) {
        return;
    }
    AttachedBadgeHost host;
    const std::unique_ptr<style::BadgeVisual> visual = style::createBadgeVisual(host);
    if (!visual) {
        return;
    }
    const Rect anchor = widget.localBounds();
    const style::BadgeView measureView{widget.theme(), options->text, Rect{}, widget.dpiScale()};
    constexpr float kUnbounded = std::numeric_limits<float>::infinity();
    const Size badgeSize = visual->measure(measureView, Size{kUnbounded, kUnbounded});
    if (!(badgeSize.width > 0.0f) || !(badgeSize.height > 0.0f)) {
        return;
    }
    const Rect bounds{anchor.x + anchor.width - badgeSize.width + options->offset.x,
                      anchor.y + options->offset.y,
                      badgeSize.width,
                      badgeSize.height};
    const style::BadgeView view{widget.theme(), options->text, bounds, widget.dpiScale()};
    visual->paint(context, view);
}

} // namespace detail

} // namespace jewel
