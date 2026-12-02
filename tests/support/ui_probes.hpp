#pragma once

// Minimal widgets shared by the UI and golden suites.
//
// They live here so the same probe is not re-implemented in every test file: the
// copies had already drifted, one arranging its children in the parent's
// coordinates and another in its own.

#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/ui/paint_context.hpp>
#include <jewel/ui/widget.hpp>

#include <algorithm>
#include <utility>
#include <vector>

namespace jewel::test {

/// Leaf with a fixed content size, so layout arithmetic can be asserted exactly.
class FixedSizeWidget : public Widget {
public:
    FixedSizeWidget(Dispatcher& dispatcher, Size content) : Widget(dispatcher), content_(content) {}

    static TypeId typeTag() noexcept { return typeIdOf<FixedSizeWidget>(); }

    TypeId typeId() const noexcept override { return typeTag(); }

protected:
    Size measure(Size availableSize) override {
        (void)availableSize;
        return content_;
    }

private:
    Size content_;
};

/// Stacks every child into this widget's own box and reports the largest child,
/// which is enough structure to exercise layout, painting and hit testing.
class StackPanel : public Widget {
public:
    explicit StackPanel(Dispatcher& dispatcher) : Widget(dispatcher) {}

    static TypeId typeTag() noexcept { return typeIdOf<StackPanel>(); }

    TypeId typeId() const noexcept override { return typeTag(); }

    StackPanel& add(Ref<Widget> child) {
        std::vector<Ref<Widget>> next(children().begin(), children().end());
        next.push_back(std::move(child));
        setChildren(std::move(next));
        return *this;
    }

    void removeAll() { setChildren({}); }

protected:
    Size measure(Size availableSize) override {
        Size desired{};
        for (const Ref<Widget>& child : children()) {
            const Size childSize = detail::measureWidget(*child, availableSize);
            desired.width = std::max(desired.width, childSize.width);
            desired.height = std::max(desired.height, childSize.height);
        }
        return desired;
    }

    void arrange(Rect finalRect) override {
        (void)finalRect;
        // Children live in this widget's coordinates, so their slot starts at the
        // local origin whatever the parent's placement is.
        for (const Ref<Widget>& child : children()) {
            detail::arrangeWidget(*child, localBounds());
        }
    }
};

/// Records how often it painted and draws one shape, so paint tests can check
/// both the recording cache and the pixels.
class PaintProbe : public Widget {
public:
    /// Paints a rectangle covering `content` in `brush`.
    PaintProbe(Dispatcher& dispatcher, Size content, Brush brush)
        : Widget(dispatcher),
          content_(content),
          shape_(rectShape(Rect{0.0f, 0.0f, content.width, content.height})),
          brush_(std::move(brush)) {}

    /// Paints a rectangle covering `content` in opaque white.
    PaintProbe(Dispatcher& dispatcher, Size content)
        : PaintProbe(dispatcher, content, SolidBrush{Color{1.0f, 1.0f, 1.0f, 1.0f}}) {}

    /// Paints `shape` in `brush`; the desired size follows the shape's bounds.
    PaintProbe(Dispatcher& dispatcher, Shape shape, Brush brush)
        : Widget(dispatcher),
          content_{shape.bounds().width, shape.bounds().height},
          shape_(std::move(shape)),
          brush_(std::move(brush)) {}

    static TypeId typeTag() noexcept { return typeIdOf<PaintProbe>(); }

    TypeId typeId() const noexcept override { return typeTag(); }

    int paintCalls = 0;

    PaintProbe& box(Shape shape, Brush brush) {
        shape_ = std::move(shape);
        brush_ = std::move(brush);
        invalidatePaint();
        return *this;
    }

protected:
    Size measure(Size availableSize) override {
        (void)availableSize;
        return content_;
    }

    void paint(PaintContext& context) override {
        ++paintCalls;
        context.drawShape(shape_, brush_);
    }

private:
    Size content_;
    Shape shape_;
    Brush brush_;
};

/// Arranges `root` over a box of `size` at the origin, which most cases use as
/// the window.
inline void arrangeOver(Widget& root, Size size) {
    detail::arrangeWidget(root, Rect{0.0f, 0.0f, size.width, size.height});
}

} // namespace jewel::test
