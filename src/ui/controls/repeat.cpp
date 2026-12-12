#include <jewel/ui/controls/repeat.hpp>

#include <algorithm>
#include <memory>
#include <utility>

namespace jewel {

ItemsSource::ItemsSource(RowBuilder rows, Observer observe)
    : rows_(std::move(rows)), observe_(std::move(observe)),
      token_(std::make_shared<const int>(0)) {}

std::vector<Element> ItemsSource::buildRows() const {
    return rows_ != nullptr ? rows_() : std::vector<Element>{};
}

Subscription ItemsSource::observe(std::function<void()> onChange) const {
    return observe_ != nullptr ? observe_(std::move(onChange)) : Subscription{};
}

Repeat::Repeat(Dispatcher& dispatcher) : Component(dispatcher) {}

Repeat& Repeat::source(ItemsSource value) {
    setProperty(SourceKey, std::move(value));
    return *this;
}

void Repeat::writeSource(ItemsSource value) {
    // 同一份数据源的副本：订阅与行都还新鲜。属性写入路径总会调用这里（函数对象不可
    // 比较），因此这一句是"没变就不动"的唯一落点。
    if (source_ == value) {
        return;
    }
    source_ = std::move(value);
    // 换源先松手旧订阅：两路通知同时打进来会把同一趟重建请求算两次。
    change_ = Subscription{};
    if (source_) {
        change_ = source_.observe([this] { invalidate(); });
    }
    // 行数可能整个变了，因此重建子树（也就是重新测量）。
    invalidate();
}

Repeat& Repeat::axis(StackAxis value) {
    setProperty(AxisKey, value);
    return *this;
}

void Repeat::writeAxis(StackAxis value) {
    if (axis_ == value) {
        return;
    }
    axis_ = value;
    // 方向变了就换了容器，必须重建。
    invalidate();
}

Repeat& Repeat::spacing(float value) {
    setProperty(SpacingKey, value);
    return *this;
}

void Repeat::writeSpacing(float value) {
    const float clamped = (std::max)(value, 0.0f);
    if (spacing_ == clamped) {
        return;
    }
    spacing_ = clamped;
    // 间距是容器的属性，重建一次比去抓子控件简单，也只在属性真的变时发生。
    invalidate();
}

Element Repeat::build() {
    std::vector<Element> rows = source_.buildRows();
    if (axis_ == StackAxis::Horizontal) {
        return Element(Row().spacing(spacing_).children(std::move(rows)));
    }
    return Element(Column().spacing(spacing_).children(std::move(rows)));
}

void Repeat::collectProperties(std::vector<PropertyEntry>& properties) const {
    Component::collectProperties(properties);
    addProperty(properties, SourceKey, source_);
    addProperty(properties, AxisKey, axis_);
    addProperty(properties, SpacingKey, spacing_);
}

} // namespace jewel
