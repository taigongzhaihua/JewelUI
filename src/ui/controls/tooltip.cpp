#include <jewel/ui/controls/tooltip.hpp>

#include <utility>

namespace jewel {

Tooltip::Tooltip() { initialize(); }

Tooltip::Tooltip(std::string text) : Tooltip() { text_ = std::move(text); }

Tooltip::Tooltip(Dispatcher& dispatcher) : Control(dispatcher) { initialize(); }

void Tooltip::initialize() {
    // 提示条不接受焦点、也不响应指针：它只是画在屏幕上的一块内容。
    focusable(false);
    // 设计包可以给容器一条宽度上限（移动端那种窄容器），控件把它换算成整块浮层的宽度
    // 写进布局约束；包说"不限宽"时留 0，窗口按落点工作区决定什么时候折行——PC 上的
    // 提示条就是这样：短句窄、长句也还是一行，只在贴到屏幕边缘时才换行。
    if (const float cap = visual_->maxWidth(); cap > 0.0f) {
        maxWidth(cap + 2.0f * visual_->shadowBleed());
    }
}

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
