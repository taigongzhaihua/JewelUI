#include <jewel/ui/content_control.hpp>

#include <algorithm>
#include <utility>

namespace jewel {

ContentControl::ContentControl(Dispatcher& dispatcher) : Control(dispatcher) {}

ContentControl::~ContentControl() = default;

ContentControl& ContentControl::content(Element value) {
    content_ = std::move(value);
    // The content is mounted by the reconciler, which turns this into a child;
    // until then only the declarative state changed.
    invalidateMeasure();
    return *this;
}

ContentControl& ContentControl::contentTemplate(ControlTemplate value) {
    contentTemplate_ = std::move(value);
    invalidateMeasure();
    return *this;
}

Size ContentControl::measure(Size availableSize) {
    const auto inner =
        Size{std::max(availableSize.width - (padding().left + padding().right), 0.0f),
             std::max(availableSize.height - (padding().top + padding().bottom), 0.0f)};
    Size desired;
    for (const Ref<Widget>& child : children()) {
        const Size childSize = detail::measureWidget(*child, inner);
        desired.width = std::max(desired.width, childSize.width);
        desired.height = std::max(desired.height, childSize.height);
    }
    return desired;
}

void ContentControl::arrange(Rect finalRect) {
    const Thickness inset = padding();
    const Size contentSize{std::max(finalRect.width - (inset.left + inset.right), 0.0f),
                           std::max(finalRect.height - (inset.top + inset.bottom), 0.0f)};
    const Rect content{
        finalRect.x + inset.left, finalRect.y + inset.top, contentSize.width, contentSize.height};
    for (const Ref<Widget>& child : children()) {
        detail::arrangeWidget(*child, content);
    }
}

} // namespace jewel
