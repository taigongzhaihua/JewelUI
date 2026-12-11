#include <jewel/ui/controls/progress_bar.hpp>

#include <algorithm>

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
    const float span = maximum_ - minimum_;
    // 范围长度为 0 时没有"完成百分之几"可言；写入口已经保证 `maximum_ >= minimum_`。
    if (!(span > 0.0f)) {
        return 0.0f;
    }
    return (std::clamp)((value_ - minimum_) / span, 0.0f, 1.0f);
}

ProgressBar& ProgressBar::minimum(float value) {
    setProperty(MinimumKey, value);
    return *this;
}

void ProgressBar::writeMinimum(float value) {
    if (minimum_ == value) {
        return;
    }
    minimum_ = value;
    // 范围倒挂时把上界一并抬起：`progress()` 与夹取因此永远有定义，不用每一步都判一次。
    if (maximum_ < minimum_) {
        maximum_ = minimum_;
    }
    clampValue();
    invalidatePaint();
    notifyVisual();
}

ProgressBar& ProgressBar::maximum(float value) {
    setProperty(MaximumKey, value);
    return *this;
}

void ProgressBar::writeMaximum(float value) {
    // 上界写到下界之下时按"范围为空"处理，而不是把下界拉下来：那样写错一个数会连带
    // 改动另一个属性，声明式写法的结果更难预料。
    const float clamped = (std::max)(value, minimum_);
    if (maximum_ == clamped) {
        return;
    }
    maximum_ = clamped;
    clampValue();
    invalidatePaint();
    notifyVisual();
}

ProgressBar& ProgressBar::value(float value) {
    setProperty(ValueKey, value);
    return *this;
}

void ProgressBar::writeValue(float value) {
    const float clamped = (std::clamp)(value, minimum_, maximum_);
    if (value_ == clamped) {
        return;
    }
    value_ = clamped;
    invalidatePaint();
    notifyVisual();
}

ProgressBar& ProgressBar::isIndeterminate(bool value) {
    setProperty(IsIndeterminateKey, value);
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
    value_ = (std::clamp)(value_, minimum_, maximum_);
}

void ProgressBar::notifyVisual() {
    // 外观实现自己按快照差异决定要不要起过渡或循环，重复调用是幂等的。
    visual_->stateChanged(view());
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
    visual_->paint(context, view());
}

void ProgressBar::collectProperties(std::vector<PropertyEntry>& properties) const {
    Control::collectProperties(properties);
    addProperty(properties, MinimumKey, minimum_);
    addProperty(properties, MaximumKey, maximum_);
    addProperty(properties, ValueKey, value_);
    addProperty(properties, IsIndeterminateKey, indeterminate_);
}

} // namespace jewel
