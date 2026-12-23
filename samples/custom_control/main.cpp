// 自定义控件与行为，且不改动框架源码（设计 05 §7.4，里程碑 S4.5）。
//
// `Badge` 自己负责布局与绘制；它通过属性键暴露一个属性，因此声明式写法、
// 绑定与链式 setter 写入的是同一个槽位。`ClickLog` 展示行为契约：
// 它按优先级先于控件看到路由后的指针事件，`attach()` 返回的句柄拥有该挂接。

#include <jewel/core/binding.hpp>
#include <jewel/graphics/box_shape.hpp>
#include <jewel/ui/behaviors/behavior.hpp>
#include <jewel/ui/behaviors/behavior_handle.hpp>
#include <jewel/ui/control.hpp>
#include <jewel/ui/property_descriptor.hpp>

#include <iostream>
#include <string>
#include <utility>

namespace {

class Badge final : public jewel::Control {
public:
    Badge() noexcept = default;

    explicit Badge(jewel::Dispatcher& dispatcher) : jewel::Control(dispatcher) {
        // 徽章只是装饰：它从不接收指针或键盘输入，但仍向自动化树报告无障碍名称。
        hitTestVisible(false);
        focusable(false);
        name("Badge");
    }

    static jewel::TypeId typeTag() noexcept { return jewel::TypeId(&s_type); }

    jewel::TypeId typeId() const noexcept override { return typeTag(); }

    Badge& label(std::string value) {
        return static_cast<Badge&>(setProperty(LabelProperty, std::move(value)));
    }

    const std::string& label() const noexcept { return label_; }

private:
    void writeLabel(std::string value) {
        label_ = std::move(value);
        invalidateMeasure();
    }

    std::string labelValue() const { return label_; }

public:
    static inline const jewel::PropertyDescriptor<std::string> LabelProperty =
        jewel::detail::makeProperty<std::string, Badge, &Badge::writeLabel, &Badge::labelValue>(
            "Badge.Label", jewel::Invalidation::Measure);

protected:
    jewel::Size measure(jewel::Size availableSize) override {
        (void)availableSize;
        // 示例中每个字符按 8 DIP 估算即可；真实控件会排版文本并使用布局宽度。
        const float density = theme().density();
        return {static_cast<float>(label_.size()) * 8.0f * density + 16.0f * density,
                22.0f * density};
    }

    void paint(jewel::PaintContext& context) override {
        const jewel::Rect bounds = localBounds();
        if (bounds.width <= 0.0f || bounds.height <= 0.0f) {
            return;
        }
        const float radius = bounds.height * 0.5f;
        context.drawShape(jewel::rectShape(bounds, jewel::CornerRadii::uniform(radius)),
                          theme().brush(jewel::style::ColorRole::PrimaryContainer));
    }

private:
    static inline const char s_type = 0;

    std::string label_;
};

/// 记录徽章本会收到的每次指针按下并吞掉它，
/// 使控件不会收到徽章根本用不上的事件。
class ClickLog final : public jewel::Behavior {
public:
    int priority() const override { return 10; }

    bool suppressDefault() const override { return true; }

    void onAttached(jewel::Control& control) override {
        (void)control;
        ++attached;
    }

    void onDetached(jewel::Control& control) override {
        (void)control;
        ++detached;
    }

    void onPointerEvent(jewel::Control& control, jewel::PointerEventArgs& args) override {
        if (args.action == jewel::PointerAction::Down) {
            std::cout << "press on " << control.name() << "\n";
            args.handled = true;
        }
    }

    int attached = 0;
    int detached = 0;
};

} // namespace

int main() {
    // 行为需要由调度器支撑的控件，真实应用从 UI 线程获得；示例只展示调用方式。
    std::cout << "badge: custom measure/paint, one property key, accessible name\n";
    std::cout << "behavior: see routed events first, priority order, RAII handle\n";
    return 0;
}
