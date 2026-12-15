#pragma once

/// @file
/// @brief 分裂按钮 `SplitButton`：主动作按钮 + 带下拉菜单的箭头段。

// MSVC 未启用 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/style/control_visual.hpp>
#include <jewel/ui/controls/button.hpp>

#include <memory>
#include <string>

namespace jewel {

/// @brief 分裂按钮（设计 05 §7.1.13）：主段执行动作，下拉段展开菜单。
///
/// 一条控件里有两段：左侧主段与 `Button` 完全一样——`text()` 给标签、`onClick()` 或
/// `Command` 给动作、`variant()` 给样式名；右侧下拉段只负责展开 `flyout()` 声明的浮层
/// （通常是一份 `Menu`），自己不带动作。段是设计包按同一套令牌画出来的，不是子控件。
///
/// @par 指针
/// 按下与松开必须落在**同一段**才算数：主段按下、在箭头段松开不触发主动作，也不展开
/// 菜单；反之亦然（与系统分裂按钮一致）。悬停、按下各按段计算，2 DIP 缝隙里的点归下拉段。
///
/// @par 键盘与焦点
/// 整只控件只有一个焦点停靠点。`Enter` / `Space` 触发主动作；`Alt+↓`、`F4` 与 `↓`
/// 展开下拉菜单（与下拉选择框同一组手势）。菜单展开后键盘由菜单接管，`Esc` 收起。
///
/// @par 浮层
/// 下拉内容走 `Widget::flyout()`（随元素快照一起走）；再次打开同一个宿主是收起，由窗口
/// 统一处理。控件可用且挂了浮层时，`onDropDownActivated()` 默认调用 `showFlyout()`。
///
/// @par 属性键
/// 继承 `Button` 的 `TextKey` 与 `VariantKey`：文本与样式名的语义、失效通道与按钮相同。
/// 没有自己的新属性键，也没有新的回调类型。
///
/// @par 生命周期
/// 由 `Ref<T>` 持有；点击回调在控件存活期间有效。
/// @par 线程安全
/// 仅限 UI 线程。
class JEWEL_API SplitButton : public Button {
public:
    /// @brief 构造空分裂按钮（主段没有标签）。
    SplitButton() noexcept = default;

    /// @brief 以主段标签构造分裂按钮。
    /// @param text 主段标签文本，按 UTF-8 保存。
    explicit SplitButton(std::string text);

    /// @brief 在指定调度器上构造空分裂按钮。
    /// @param[in] dispatcher 绑定到 UI 线程的调度器。
    explicit SplitButton(Dispatcher& dispatcher);

    /// @brief 该类型的运行时标识。
    /// @return `SplitButton` 的 `TypeId`。
    static TypeId typeTag() noexcept { return typeIdOf<SplitButton>(); }

    /// @brief 实例的运行时类型标识。
    /// @return 恒为 `typeTag()`。
    TypeId typeId() const noexcept override { return typeTag(); }
    JEWEL_INSTANCE_FACTORY(SplitButton)

    /// @brief 触发一次主段点击，效果与完成一次主段按压相同。
    ///
    /// 键盘的 `Enter` / `Space` 与程序化调用都汇聚到这里；下拉段的展开不走这里，
    /// 而是走 `onDropDownActivated()`。
    void performClick() override;

    /// @brief 下拉菜单当前是否展开。
    /// @return 浮层正开在自己身上时为 `true`。
    bool isOpen() const noexcept { return open_; }

protected:
    Size measure(Size availableSize) override;
    void paint(PaintContext& context) override;
    void onPointerEvent(PointerEventArgs& args) override;
    void onKeyEvent(KeyEventArgs& args) override;
    /// @brief 命中区域：整只控件的外轮廓（含两段之间的缝隙）。
    /// @return 外观实现给的容器形状。
    Shape surfaceGeometry() const override { return visual_->surface(view()); }
    void visualStateChanged() override;
    void visualPressed(Point position) override;
    void visualReleased() override;
    /// @brief 主段激活的统一出口。
    ///
    /// 与普通按钮不同，分裂按钮的主段激活**不**打开浮层：下拉是箭头段的语义。
    void onActivated() override;
    /// @brief 此刻要打开的下拉浮层。
    ///
    /// 默认返回 `flyout()` 属性；禁用或没有挂浮层时返回空。
    Ref<Widget> flyoutForOpening() override;
    /// @brief 浮层展开或收起时更新展开态。
    void onFlyoutChanged(bool open) override;
    /// @brief 用户要求展开下拉菜单（箭头段点击、`Alt+↓`、`F4`、`↓`）的统一出口。
    ///
    /// 默认在控件可用且此刻有浮层时调用 `showFlyout()`。
    virtual void onDropDownActivated();

private:
    style::SplitButtonView view() const;
    void setHoveredSegment(int segment);
    void setPressedSegment(int segment);

    int hoveredSegment_ = style::SplitButtonView::kNoSegment;
    int pressedSegment_ = style::SplitButtonView::kNoSegment;
    // 指针松开时这一次抬起应该算到哪一段上（只在 `performClick()` 读取一次）。
    int pointerClick_ = style::SplitButtonView::kNoSegment;
    bool pointerRelease_ = false;
    bool open_ = false;
    // 外观实现（绘制、度量、动画）由当前设计语言包提供，编译期选定；控件只转发状态。
    std::unique_ptr<style::SplitButtonVisual> visual_ =
        style::createSplitButtonVisual(visualHost());
};

} // namespace jewel
