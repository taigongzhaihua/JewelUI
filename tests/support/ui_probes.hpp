#pragma once

// UI 与黄金图像测试共用的最小控件。
//
// 放在这里是为了避免每个测试文件重复实现同一个探针：此前的副本已经出现偏差，
// 一个按父级坐标排布子级，另一个按自身坐标排布。

#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/ui/paint_context.hpp>
#include <jewel/ui/widget.hpp>

#include <algorithm>
#include <utility>
#include <vector>

namespace jewel::test {

// 固定内容尺寸的叶子控件，布局算术因此可以精确断言。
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

// 把每个子级叠放进本控件自身的盒子，并上报最大的子级；这点结构足以覆盖
// 布局、绘制与命中测试。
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
        // 子级位于本控件的坐标系中，因此无论父级如何放置，它们的槽位都从本地原点开始。
        for (const Ref<Widget>& child : children()) {
            detail::arrangeWidget(*child, localBounds());
        }
    }
};

// 记录绘制次数并画出一个形状，绘制测试因此既能检查录制缓存，也能检查像素。
class PaintProbe : public Widget {
public:
    // 用 `brush` 画一个覆盖 `content` 的矩形。
    PaintProbe(Dispatcher& dispatcher, Size content, Brush brush)
        : Widget(dispatcher),
          content_(content),
          shape_(rectShape(Rect{0.0f, 0.0f, content.width, content.height})),
          brush_(std::move(brush)) {}

    // 用不透明白色画一个覆盖 `content` 的矩形。
    PaintProbe(Dispatcher& dispatcher, Size content)
        : PaintProbe(dispatcher, content, SolidBrush{Color{1.0f, 1.0f, 1.0f, 1.0f}}) {}

    // 用 `brush` 绘制 `shape`；期望尺寸取形状的包围盒。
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

// 把 `root` 排布在原点处 `size` 大小的盒子上；多数用例把它当作窗口。
inline void arrangeOver(Widget& root, Size size) {
    detail::arrangeWidget(root, Rect{0.0f, 0.0f, size.width, size.height});
}

} // namespace jewel::test
