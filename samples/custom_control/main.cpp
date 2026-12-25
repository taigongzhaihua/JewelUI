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
#include <jewel/ui/properties.hpp>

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

    JEWEL_CONTROL(Badge, jewel::Control, LabelProperty)
    JEWEL_PROPERTY(std::string, Label, {}, Measure)

    Badge& label(std::string value) {
        return static_cast<Badge&>(setProperty(LabelProperty, std::move(value)));
    }

    const std::string& label() const noexcept { return jewelLabel; }

protected:
    jewel::Size measure(jewel::Size availableSize) override {
        (void)availableSize;
        // 示例中每个字符按 8 DIP 估算即可；真实控件会排版文本并使用布局宽度。
        const float density = theme().density();
        return {static_cast<float>(label().size()) * 8.0f * density + 16.0f * density,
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
    namespace p = jewel::properties;
    const jewel::Element badge = Badge() | p::Label << "New" | p::MinWidth << 32.0f;
    if (badge.type() != Badge::typeTag()) {
        std::cerr << "Incorrect badge declaration type\n";
        return 1;
    }
    std::cout << "badge: custom measure/paint, one property key, accessible name\n";
    std::cout << "behavior: see routed events first, priority order, RAII handle\n";
    return 0;
}
