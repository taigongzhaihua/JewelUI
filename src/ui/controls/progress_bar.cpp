#include <jewel/ui/controls/progress_bar.hpp>

#include "ui/controls/range_util.hpp"
#include "ui/property_snapshot.hpp"

namespace jewel {

ProgressBar::ProgressBar() {
    // 进度条不接受输入：Tab 不该停在它上面，它也没有悬停/按下可言。
    focusable(false);
}

ProgressBar::ProgressBar(Dispatcher& dispatcher) : Control(dispatcher) {
    focusable(false);
}

ProgressBar::~ProgressBar() = default;

float ProgressBar::progress() const noexcept {
    return detail::normalizedProgress(value_, minimum_, maximum_);
}

ProgressBar& ProgressBar::minimum(float value) {
    setProperty(MinimumProperty, value);
    return *this;
}

void ProgressBar::writeMinimum(float value) {
    if (minimum_ == value) {
        return;
    }
    detail::writeRangeMinimum(minimum_, maximum_, value);
    clampValue();
    invalidatePaint();
    notifyVisual();
}

ProgressBar& ProgressBar::maximum(float value) {
    setProperty(MaximumProperty, value);
    return *this;
}

void ProgressBar::writeMaximum(float value) {
    const float clamped = (std::max)(value, minimum_);
    if (maximum_ == clamped) {
        return;
    }
    detail::writeRangeMaximum(minimum_, maximum_, value);
    clampValue();
    invalidatePaint();
    notifyVisual();
}

ProgressBar& ProgressBar::value(float value) {
    setProperty(ValueProperty, value);
    return *this;
}

void ProgressBar::writeValue(float value) {
    const float clamped = detail::clampToRange(value, minimum_, maximum_);
    if (value_ == clamped) {
        return;
    }
    value_ = clamped;
    invalidatePaint();
    notifyVisual();
}

ProgressBar& ProgressBar::isIndeterminate(bool value) {
    setProperty(IsIndeterminateProperty, value);
    return *this;
}

void ProgressBar::writeIndeterminate(bool value) {
    if (indeterminate_ == value) {
        return;
    }
    indeterminate_ = value;
    invalidatePaint();
    notifyVisual();
}

void ProgressBar::clampValue() {
    value_ = detail::clampToRange(value_, minimum_, maximum_);
}

void ProgressBar::notifyVisual() {
    if (isAttached()) {
        visual_->stateChanged(view());
    }
}

style::ProgressBarView ProgressBar::view() const {
    return style::ProgressBarView{
        .theme = theme(),
        .bounds = localBounds(),
        .dpiScale = dpiScale(),
        .enabled = isEnabled(),
        .progress = progress(),
        .indeterminate = indeterminate_,
    };
}

Size ProgressBar::measure(Size availableSize) {
    return visual_->measure(view(), contentConstraint(availableSize));
}

void ProgressBar::paint(PaintContext& context) {
    const auto snapshot = view();
    if (!isAttached()) {
        visual_->stateChanged(snapshot);
    }
    visual_->paint(context, snapshot);
}

void ProgressBar::collectProperties(std::vector<PropertyEntry>& properties) const {
    Control::collectProperties(properties);
    detail::snapshotProperties(*this, properties, MinimumProperty, MaximumProperty, ValueProperty,
                               IsIndeterminateProperty);
}

} // namespace jewel
