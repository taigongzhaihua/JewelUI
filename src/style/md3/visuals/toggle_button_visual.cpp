#include <jewel/style/control_visual.hpp>

#include <memory>
#include <optional>
#include <string_view>

namespace jewel::style::md3 {
namespace {

// 切换按钮的两种外观就是按钮已有的两种样式名：未选中描边、选中色调。名字由本包在
// `button_visual.cpp` 里解释，这里只负责挑，不负责画。
constexpr std::string_view kUncheckedVariant = "outlined";
constexpr std::string_view kCheckedVariant = "tonal";

// 把切换按钮的快照翻成按钮的快照：两份视图只差一个 `checked`，勾选在这里变成样式名，
// 其余字段逐个照搬。
ButtonView buttonViewOf(const ToggleButtonView& view) noexcept {
    return ButtonView{
        .theme = view.theme,
        .text = view.text,
        .bounds = view.bounds,
        .contentBounds = view.contentBounds,
        .dpiScale = view.dpiScale,
        .variant = view.checked ? kCheckedVariant : kUncheckedVariant,
        .enabled = view.enabled,
        .hovered = view.hovered,
        .pressed = view.pressed,
        .focused = view.focused,
    };
}

// MD3 的切换按钮：它自己**不画**任何东西，全部转发给包自己的按钮外观——容器、轮廓、
// 标签色、悬停/焦点状态层、按下的水波纹与圆角形变、焦点环、禁用 alpha 因此只有一份实现，
// 不可能再与按钮漂移。
//
// 勾选状态换成按钮的样式名：未选中 `"outlined"`（透明容器 + 1 DIP `outline` 轮廓 +
// `primary` 标签），选中 `"tonal"`（`secondary-container` 容器 + `on-secondary-container`
// 标签，无轮廓）。这正是 MD3 切换按钮的两套令牌，而两者在按钮实现里已经存在。
//
// 为什么不保留调用方显式写的 `variant()`：MD3 只定义了一套切换按钮外观，"选中"本身就
// 必须换一套令牌；若沿用调用方的样式名，未选中与选中会画成同一个容器，切换按钮看起来
// 就像坏了（点一下什么都不变）。因此这里一律按 `checked` 选样式名，调用方的样式名不参与；
// 但显式 `background()`/`border()`/`foreground()` 仍然照常覆盖令牌（那是 `VisualHost`
// 的合并规则），逐项微调依旧可用。
class Md3ToggleButtonVisual final : public ToggleButtonVisual {
public:
    explicit Md3ToggleButtonVisual(VisualHost& host) : button_(createButtonVisual(host)) {}

    Size measure(const ToggleButtonView& view,
                 Size available,
                 std::optional<Size> content) override;
    Shape surface(const ToggleButtonView& view) const override;
    void stateChanged(const ToggleButtonView& view) override;
    void paint(PaintContext& context, const ToggleButtonView& view) override;
    void pressed(const ToggleButtonView& view, Point position) override;
    void released(const ToggleButtonView& view) override;

private:
    // 真正的实现：悬停/按下/焦点的动画状态、水波纹与形变都在它自己身上。
    std::unique_ptr<ButtonVisual> button_;
};

Size Md3ToggleButtonVisual::measure(const ToggleButtonView& view,
                                    Size available,
                                    std::optional<Size> content) {
    return button_->measure(buttonViewOf(view), available, content);
}

Shape Md3ToggleButtonVisual::surface(const ToggleButtonView& view) const {
    return button_->surface(buttonViewOf(view));
}

void Md3ToggleButtonVisual::stateChanged(const ToggleButtonView& view) {
    // 勾选变化也会走到这里：对它来说只是样式名换了，按钮实现按快照差异比较，因此
    // 悬停/按下/焦点没变时是一次幂等的空调用。
    button_->stateChanged(buttonViewOf(view));
}

void Md3ToggleButtonVisual::paint(PaintContext& context, const ToggleButtonView& view) {
    button_->paint(context, buttonViewOf(view));
}

void Md3ToggleButtonVisual::pressed(const ToggleButtonView& view, Point position) {
    // 水波纹从按压点长出来——那一点只有控件知道，转发才不会丢。
    button_->pressed(buttonViewOf(view), position);
}

void Md3ToggleButtonVisual::released(const ToggleButtonView& view) {
    button_->released(buttonViewOf(view));
}

} // namespace

} // namespace jewel::style::md3

namespace jewel::style {

std::unique_ptr<ToggleButtonVisual> createToggleButtonVisual(VisualHost& host) {
    return std::make_unique<md3::Md3ToggleButtonVisual>(host);
}

} // namespace jewel::style
