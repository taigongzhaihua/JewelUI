#include <jewel/ui/controls/progress_ring.hpp>

#include <algorithm>

#include "ui/controls/range_util.hpp"
#include "ui/property_snapshot.hpp"

namespace jewel {

ProgressRing::ProgressRing() {
    // 只读控件：Tab 不该停在它上面，它也没有悬停/按下可言。
    focusable(false);
}

ProgressRing::ProgressRing(Dispatcher& dispatcher) : Control(dispatcher) {
    focusable(false);
}

ProgressRing::~ProgressRing() = default;

float ProgressRing::progress() const noexcept {
    return detail::normalizedProgress(value_, minimum_, maximum_);
}

ProgressRing& ProgressRing::minimum(float value) {
    setProperty(MinimumProperty, value);
    return *this;
}

void ProgressRing::writeMinimum(float value) {
    if (minimum_ == value) {
        return;
    }
    detail::writeRangeMinimum(minimum_, maximum_, value);
    clampValue();
    invalidatePaint();
    notifyVisual();
}

ProgressRing& ProgressRing::maximum(float value) {
    setProperty(MaximumProperty, value);
    return *this;
}

void ProgressRing::writeMaximum(float value) {
    if (maximum_ == (std::max)(value, minimum_)) {
        return;
    }
    detail::writeRangeMaximum(minimum_, maximum_, value);
    clampValue();
    invalidatePaint();
    notifyVisual();
}

ProgressRing& ProgressRing::value(float value) {
    setProperty(ValueProperty, value);
    return *this;
}

void ProgressRing::writeValue(float value) {
    const float clamped = detail::clampToRange(value, minimum_, maximum_);
    if (value_ == clamped) {
        return;
    }
    value_ = clamped;
    invalidatePaint();
    notifyVisual();
}

ProgressRing& ProgressRing::isIndeterminate(bool value) {
    setProperty(IsIndeterminateProperty, value);
    return *this;
}

void ProgressRing::writeIndeterminate(bool value) {
    if (indeterminate_ == value) {
        return;
    }
    indeterminate_ = value;
    invalidatePaint();
    notifyVisual();
}

void ProgressRing::clampValue() {
    value_ = detail::clampToRange(value_, minimum_, maximum_);
}

void ProgressRing::notifyVisual() {
    if (isAttached()) {
        visual_->stateChanged(view());
    }
}

style::ProgressRingView ProgressRing::view() const {
    return style::ProgressRingView{
        .theme = theme(),
        .bounds = localBounds(),
        .dpiScale = dpiScale(),
        .enabled = isEnabled(),
        .progress = progress(),
        .indeterminate = indeterminate_,
    };
}

Size ProgressRing::measure(Size availableSize) {
    return visual_->measure(view(), contentConstraint(availableSize));
}

void ProgressRing::paint(PaintContext& context) {
    const auto snapshot = view();
    if (!isAttached()) {
        visual_->stateChanged(snapshot);
    }
    visual_->paint(context, snapshot);
}

void ProgressRing::collectProperties(std::vector<PropertyEntry>& properties) const {
    Control::collectProperties(properties);
    detail::snapshotProperties(*this, properties, MinimumProperty, MaximumProperty, ValueProperty,
                               IsIndeterminateProperty);
}

} // namespace jewel
