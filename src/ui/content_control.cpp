#include <jewel/ui/content_control.hpp>

#include <algorithm>
#include <utility>

namespace jewel {

ContentControl::ContentControl(Dispatcher& dispatcher) : Control(dispatcher) {}

ContentControl::~ContentControl() = default;

ContentControl& ContentControl::content(Element value) {
    // One channel at a time: an element releases a directly attached view.
    contentView_.reset();
    content_ = value;
    // A content control hosts exactly one child, and the declarative snapshot reads
    // its children: keep the two in sync so `ScrollViewer().content(view)` mounts.
    // `children()` already schedules the layout pass, so no extra invalidation here.
    if (value.isValid()) {
        children({value});
    } else {
        children({});
    }
    onContentChanged();
    return *this;
}

ContentControl& ContentControl::content(Ref<Widget> view) {
    // Storing only: a view is already built, so nothing here can mount it. The host
    // does that in `onContentChanged()` when it has somewhere to put it.
    content_ = Element{};
    children({});
    contentView_ = std::move(view);
    onContentChanged();
    return *this;
}

ContentControl& ContentControl::contentTemplate(ControlTemplate value) {
    contentTemplate_ = std::move(value);
    invalidateMeasure();
    return *this;
}

Size ContentControl::measure(Size availableSize) {
    const Size inner = contentConstraint(availableSize);
    Size desired;
    for (const Ref<Widget>& child : children()) {
        const Size childSize = detail::measureWidget(*child, inner);
        desired.width = std::max(desired.width, childSize.width);
        desired.height = std::max(desired.height, childSize.height);
    }
    return desired;
}

void ContentControl::arrange(Rect finalRect) {
    (void)finalRect;
    // Children are placed in this widget's own coordinates, not the parent's.
    const Rect content = contentSlot();
    for (const Ref<Widget>& child : children()) {
        detail::arrangeWidget(*child, content);
    }
}

} // namespace jewel
