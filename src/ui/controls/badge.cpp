#include <jewel/ui/controls/badge.hpp>

#include <limits>
#include <utility>

namespace jewel {

Badge::Badge() { configure(); }

Badge::Badge(std::string text) : text_(std::move(text)) { configure(); }

Badge::Badge(Element anchor) {
    configure();
    content(std::move(anchor));
}

Badge::Badge(Element anchor, std::string text) : text_(std::move(text)) {
    configure();
    content(std::move(anchor));
}

Badge::Badge(Dispatcher& dispatcher) : ContentControl(dispatcher) { configure(); }

void Badge::configure() noexcept {
    // 徽标本体不抢焦点；命中另由 `hitTestCore()` 拒绝，锚点子树因此仍可点击。
    focusable(false);
}

Element Badge::attach(Element anchor, std::string text) {
    Badge badge(std::move(anchor), std::move(text));
    return Element(std::move(badge));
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

Badge& Badge::offset(Point value) {
    setProperty(OffsetKey, value);
    return *this;
}

void Badge::writeOffset(Point value) {
    if (offset_ == value) {
        return;
    }
    offset_ = value;
    // 偏移只改变前景层里徽标的位置，不动布局。
    invalidatePaint();
}

style::BadgeView Badge::view(Rect bounds) const {
    return style::BadgeView{
        .theme = theme(),
        .text = text_,
        .bounds = bounds,
        .dpiScale = dpiScale(),
    };
}

Size Badge::measure(Size availableSize) {
    if (hasAnchor()) {
        return ContentControl::measure(availableSize);
    }
    return visual_->measure(view(localBounds()), availableSize);
}

void Badge::arrange(Rect finalRect) {
    if (hasAnchor()) {
        ContentControl::arrange(finalRect);
    }
}

void Badge::paint(PaintContext& context) {
    if (!hasAnchor()) {
        visual_->paint(context, view(localBounds()));
    }
}

bool Badge::paintsOverChildren() const { return hasAnchor(); }

void Badge::paintOverChildren(PaintContext& context) {
    if (!hasAnchor()) {
        return;
    }
    constexpr float kUnbounded = std::numeric_limits<float>::infinity();
    const Size badgeSize = visual_->measure(view(Rect{}), Size{kUnbounded, kUnbounded});
    if (!(badgeSize.width > 0.0f) || !(badgeSize.height > 0.0f)) {
        return;
    }
    const Rect anchor = localBounds();
    const Rect bounds{anchor.x + anchor.width - badgeSize.width + offset_.x,
                      anchor.y + offset_.y,
                      badgeSize.width,
                      badgeSize.height};
    visual_->paint(context, view(bounds));
}

bool Badge::hitTestCore(Point localPoint,
                        const HitTestOptions& options,
                        HitTestResult& result) const {
    (void)localPoint;
    (void)options;
    (void)result;
    // 自己永不成为命中目标：独立摆放时不挡事件，附着时不拦截锚点之外的区域。
    return false;
}

void Badge::collectProperties(std::vector<PropertyEntry>& properties) const {
    ContentControl::collectProperties(properties);
    addProperty(properties, TextKey, text_);
    addProperty(properties, OffsetKey, offset_);
}

} // namespace jewel
