#include <jewel/ui/content_control.hpp>

#include <algorithm>
#include <utility>

#include "ui/templates/template_instantiation.hpp"

namespace jewel {

ContentControl::ContentControl(Dispatcher& dispatcher) : Control(dispatcher) {}

ContentControl::~ContentControl() = default;

ContentControl& ContentControl::content(Element value) {
    // One channel at a time: an element releases a directly attached view.
    contentView_.reset();
    content_ = value;
    // 声明子节点供分离构建器快照使用；真正挂载由协调器在模板展开后把 `content_`
    // 投到内容宿主里完成。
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
    contentView_ = std::move(view);
    Widget* host = detail::TemplateAccess::contentHost(*this);
    if (auto* contentHost = dynamic_cast<ContentControl*>(host);
        contentHost != nullptr && contentHost != this) {
        contentHost->content(contentView_);
    } else {
        children({});
    }
    onContentChanged();
    return *this;
}

ContentControl& ContentControl::contentTemplate(ControlTemplate value) {
    contentTemplate_ = std::move(value);
    invalidateMeasure();
    return *this;
}

void ContentControl::writeContent(Element value) { content(std::move(value)); }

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
