#include <jewel/ui/controls/wrap.hpp>

#include <algorithm>
#include <memory>

#include "ui/controls/panel_support.hpp"
#include "ui/element_payloads.hpp"

namespace jewel {

namespace {

/// One pass of the line filling algorithm, shared by measure and arrange so both
/// always agree on where a line breaks.
///
/// `place` receives the child, its outer size and its slot offset on the current
/// line; it returns false when the line is full and the child belongs to the next
/// one. The measured `availableWidth` and the arranged `lineWidth` are the same
/// number, which is what keeps the two passes consistent.
template <class Place>
Size flowChildren(const std::span<const Ref<Widget>> children,
                  float lineWidth,
                  float spacing,
                  float lineSpacing,
                  Place place) {
    float lineUsed = 0.0f;
    float lineHeight = 0.0f;
    float lineTop = 0.0f;
    float widestLine = 0.0f;
    bool lineEmpty = true;

    for (const Ref<Widget>& child : children) {
        if (!child->isVisible()) {
            continue;
        }
        const Size outer = detail::outerSize(*child);
        const float width = detail::finiteExtent(outer.width);
        const float height = detail::finiteExtent(outer.height);
        const float advance = lineEmpty ? 0.0f : spacing + width;

        if (!lineEmpty && lineUsed + advance > lineWidth) {
            widestLine = (std::max)(widestLine, lineUsed);
            lineTop += lineHeight + lineSpacing;
            lineUsed = 0.0f;
            lineHeight = 0.0f;
            lineEmpty = true;
        }

        const float x = lineEmpty ? 0.0f : lineUsed + spacing;
        place(*child, outer, Point{x, lineTop});
        lineUsed = x + width;
        lineHeight = (std::max)(lineHeight, height);
        lineEmpty = false;
    }

    widestLine = (std::max)(widestLine, lineUsed);
    const float totalHeight = lineEmpty ? lineTop : lineTop + lineHeight;
    return Size{widestLine, totalHeight};
}

} // namespace

Wrap::Wrap(Dispatcher& dispatcher) : Panel(dispatcher) {}

std::shared_ptr<const detail::ElementPayload> Wrap::snapshotPayload() const {
    auto payload = std::make_shared<detail::WrapPanelPayload>();
    payload->capture(*this);
    payload->spacing = spacing_;
    payload->lineSpacing = lineSpacing_;
    return payload;
}

void Wrap::applyElement(const detail::ElementPayload& payload) {
    Widget::applyElement(payload);
    if (const auto* wrap = dynamic_cast<const detail::WrapPanelPayload*>(&payload)) {
        spacing(wrap->spacing);
        lineSpacing(wrap->lineSpacing);
    }
}

Wrap& Wrap::spacing(float value) {
    const float clamped = (std::max)(value, 0.0f);
    if (spacing_ == clamped) {
        return *this;
    }
    spacing_ = clamped;
    invalidateMeasure();
    return *this;
}

Wrap& Wrap::lineSpacing(float value) {
    const float clamped = (std::max)(value, 0.0f);
    if (lineSpacing_ == clamped) {
        return *this;
    }
    lineSpacing_ = clamped;
    invalidateMeasure();
    return *this;
}

Size Wrap::measure(Size availableSize) {
    const Size inner = contentConstraint(availableSize);
    for (const Ref<Widget>& child : children()) {
        if (child->isVisible()) {
            detail::measureWidget(*child, inner);
        }
    }
    return flowChildren(
        children(), inner.width, spacing_, lineSpacing_, [](Widget&, Size, Point) {});
}

void Wrap::arrange(Rect finalRect) {
    (void)finalRect;
    const Rect content = contentSlot();
    flowChildren(
        children(),
        content.width,
        spacing_,
        lineSpacing_,
        [&content](Widget& child, Size outer, Point offset) {
            detail::arrangeWidget(
                child, Rect{content.x + offset.x, content.y + offset.y, outer.width, outer.height});
        });
}

} // namespace jewel
