// MD3 的按钮外观实现。
//
// 迁移进行中：本文件目前只提供工厂，把"控件外观由包实现"这条链路接通（CMake 用
// `-DJEWEL_DESIGN=md3` 选中本目标）。下一步把 `Button` 的绘制与动画整段搬到这里，
// 使按钮的外观与外观行为完全由设计包拥有。

#include <jewel/style/control_visual.hpp>

namespace jewel::style {

namespace {

class Md3ButtonVisual final : public ButtonVisual {
public:
    Size measure(const ButtonView& view, Size available) override {
        (void)view;
        (void)available;
        return Size{};
    }

    void paint(PaintContext& context, const ButtonView& view, VisualHost& host) override {
        (void)context;
        (void)view;
        (void)host;
    }
};

} // namespace

std::unique_ptr<ButtonVisual> createButtonVisual() {
    return std::make_unique<Md3ButtonVisual>();
}

} // namespace jewel::style
