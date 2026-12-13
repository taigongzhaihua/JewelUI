#include <jewel/ui/controls/tooltip.hpp>

#include <utility>

namespace jewel {

Tooltip::Tooltip() {
    // 提示条不接受焦点、也不响应指针：它只是画在屏幕上的一块内容。
    focusable(false);
}

Tooltip::Tooltip(std::string text) : Tooltip() { text_ = std::move(text); }

Tooltip::Tooltip(Dispatcher& dispatcher) : Control(dispatcher) { focusable(false); }

Tooltip& Tooltip::text(std::string value) {
    setProperty(TextKey, std::move(value));
    return *this;
}

void Tooltip::writeText(std::string value) {
    if (text_ == value) {
        return;
    }
    text_ = std::move(value);
    // 文字决定排版与尺寸，因此测量与绘制都要失效——提示条没有别的可视化状态。
    invalidateMeasure();
    invalidatePaint();
}

style::TooltipView Tooltip::view() const {
    return style::TooltipView{
        .theme = theme(),
        .bounds = localBounds(),
        .text = text_,
        .dpiScale = dpiScale(),
    };
}

Size Tooltip::measure(Size availableSize) {
    return visual_->measure(view(), availableSize);
}

Thickness Tooltip::visualInset() const { return Thickness::all(visual_->shadowBleed()); }

void Tooltip::paint(PaintContext& context) { visual_->paint(context, view()); }

void Tooltip::collectProperties(std::vector<PropertyEntry>& properties) const {
    Control::collectProperties(properties);
    addProperty(properties, TextKey, text_);
}

} // namespace jewel
