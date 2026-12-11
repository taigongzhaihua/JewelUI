#pragma once

/// @file
/// @brief 滑杆 `Slider`：取值范围、拖拽与键盘步进、值变化回调与属性标识。

// MSVC 未启用 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/graphics/shape.hpp>
#include <jewel/style/control_visual.hpp>
#include <jewel/ui/command.hpp>
#include <jewel/ui/control.hpp>
#include <jewel/ui/input.hpp>
#include <jewel/ui/property_key.hpp>
#include <jewel/ui/visual_states.hpp>

#include <cstdint>
#include <functional>
#include <memory>
#include <type_traits>
#include <vector>

namespace jewel {

/// @brief 滑杆（设计 05 §7.1）。
///
/// 在 `minimum()`..`maximum()` 之间挑一个值的输入控件：在轨道上按下就把值挪到指针那里，
/// 按住拖动 1:1 跟随；指针给出的是什么就是什么，不做取整（`step()` 只管键盘）。
///
/// @par 键盘
/// 左/下减 `step()`，右/上加 `step()`；PageDown/PageUp 减/加 `largeStep()`；Home/End 到
/// 两端。每次改变都会调用 `onValueChanged()`。
///
/// @par 取值
/// 写入一律夹进范围；范围长度是 0 时拇指停在起点（没有"完成百分之几"可言）。
/// 程序化写入（属性键、`value()`）**不**回调，与其它控件一致：回调代表"用户动了它"。
///
/// @par 焦点
/// 与 `Button`、`CheckBox` 一样，指针按下**不**取得焦点（`focusOnPress` 只留给输入型
/// 控件），焦点由 Tab 与程序化 `focus()` 给出。
///
/// @par 状态与过渡
/// 外观有两组并行状态：`CommonState`（普通 / 悬停 / 按下，拖拽期间也算按下）与
/// `FocusState`。值本身不做过渡——拇指必须严格跟着指针。
///
/// @par 生命周期
/// 由 `Ref<T>` 持有；值变化回调在控件存活期间有效。
/// @par 线程安全
/// 仅限 UI 线程。
class JEWEL_API Slider : public Control {
public:
    /// @brief 主状态组：同一时刻只有一个是当前状态。
    enum class CommonState : std::uint8_t {
        Normal,      ///< 指针不在滑杆上，也没有按下。
        PointerOver, ///< 指针悬停在滑杆上。
        Pressed,     ///< 指针主键按在滑杆上（或正拖着拇指）。
    };

    /// @brief 焦点状态组：与主状态组并行。
    enum class FocusState : std::uint8_t {
        Unfocused, ///< 没有键盘焦点。
        Focused,   ///< 持有键盘焦点。
    };

    /// @brief 值变化回调类型。
    ///
    /// 只在用户操作（拖拽、点击、键盘）把值改成别的数之后调用。
    using ValueHandler = std::function<void(float)>;

    /// @brief 构造范围 0..100、取值 0 的滑杆。
    Slider();

    /// @brief 在指定调度器上构造范围 0..100、取值 0 的滑杆。
    /// @param[in] dispatcher 绑定到 UI 线程的调度器。
    explicit Slider(Dispatcher& dispatcher);

    /// @brief 销毁滑杆。
    ~Slider() override;

    /// @brief 该类型的运行时标识。
    /// @return `Slider` 的 `TypeId`。
    static TypeId typeTag() noexcept { return typeIdOf<Slider>(); }

    /// @brief 实例的运行时类型标识。
    /// @return 恒为 `typeTag()`。
    TypeId typeId() const noexcept override { return typeTag(); }
    JEWEL_INSTANCE_FACTORY(Slider)

    /// @brief 设置范围下界。
    /// @param value 下界；大于当前 `maximum()` 时把 `maximum()` 一并抬起。
    /// @return 自身引用，便于链式调用。
    Slider& minimum(float value);

    /// @brief 范围下界。
    /// @return 下界；默认 0。
    float minimum() const noexcept { return minimum_; }

    /// @brief 设置范围上界。
    /// @param value 上界；小于当前 `minimum()` 时按 `minimum()` 算。
    /// @return 自身引用，便于链式调用。
    Slider& maximum(float value);

    /// @brief 范围上界。
    /// @return 上界；默认 100。
    float maximum() const noexcept { return maximum_; }

    /// @brief 设置当前取值，自动夹进范围且不回调。
    /// @param value 取值。
    /// @return 自身引用，便于链式调用。
    Slider& value(float value);

    /// @brief 当前取值。
    /// @return 夹进范围之后的取值；默认 0。
    float value() const noexcept { return value_; }

    /// @brief 设置键盘方向键的步长。
    /// @param value 步长；负值与非有限值按 0 处理（此时方向键不再改变取值）。
    /// @return 自身引用，便于链式调用。
    Slider& step(float value);

    /// @brief 键盘方向键的步长。
    /// @return 步长；默认 1。
    float step() const noexcept { return step_; }

    /// @brief 设置 PageUp/PageDown 的步长。
    /// @param value 步长；负值与非有限值按 0 处理。
    /// @return 自身引用，便于链式调用。
    Slider& largeStep(float value);

    /// @brief PageUp/PageDown 的步长。
    /// @return 步长；默认 10。
    float largeStep() const noexcept { return largeStep_; }

    /// @brief 已完成比例。
    /// @return 0..1；`maximum() <= minimum()` 时为 0。
    float progress() const noexcept;

    /// @brief 设置值变化回调。
    /// @param handler 用户改变取值后调用的处理器；传空函数清除回调。
    /// @return 自身引用，便于链式调用。
    Slider& onValueChanged(ValueHandler handler);

    /// @brief 当前主状态。
    /// @return 组内当前状态；用于模板分支与诊断。
    CommonState commonState() const { return states_.currentState<CommonState>(); }

    /// @brief 当前焦点状态。
    /// @return 与主状态组并行成立。
    FocusState focusState() const { return states_.currentState<FocusState>(); }

private:
    void writeMinimum(float value);
    void writeMaximum(float value);
    void writeValue(float value);
    void writeStep(float value);
    void writeLargeStep(float value);
    // 范围变化后把取值夹回去；范围永远不倒挂。
    void clampValue();
    // 用户操作改值：走属性通道夹取，真的变了才回调。
    void setFromInput(float value);
    // 指针位置 -> 取值。拇指中心沿轨道走完整个行程。
    void setFromPointer(float positionX);
    style::SliderView view() const;
    // 建立两组状态的组声明；成员初始化调用，所有构造路径都覆盖。
    VisualStateManager buildStates();

    ValueHandler changed_;
    float minimum_ = 0.0f;
    float maximum_ = 100.0f;
    float value_ = 0.0f;
    float step_ = 1.0f;
    float largeStep_ = 10.0f;
    // 交互状态：按下到抬起之间，指针移到哪里值就跟到哪里。
    bool dragging_ = false;
    // 外观实现（绘制、度量、几何）由当前设计语言包提供，编译期选定；控件只转发状态。
    std::unique_ptr<style::SliderVisual> visual_ = style::createSliderVisual(visualHost());
    VisualStateManager states_ = buildStates();

public:
    // 属性标识（设计 05 §3.4）。
    /// @brief 属性标识：范围下界。
    ///
    /// 写入该键只触发重绘（轨道厚度固定，不改布局）。
    /// @param Minimum 名称实参 `"Slider.Minimum"` 的末段，仅参与标识比较。
    /// @param Paint 失效实参，写入后触发重绘。
    /// @return 以 `"Slider.Minimum"` 为名的属性标识。
    static inline const PropertyKey<float> MinimumKey =
        detail::makeProperty<float,
                             Slider,
                             &Slider::writeMinimum,
                             &Slider::minimum>("Slider.Minimum", Invalidation::Paint);

    /// @brief 属性标识：范围上界。
    ///
    /// 写入该键只触发重绘。
    /// @param Maximum 名称实参 `"Slider.Maximum"` 的末段，仅参与标识比较。
    /// @param Paint 失效实参，写入后触发重绘。
    /// @return 以 `"Slider.Maximum"` 为名的属性标识。
    static inline const PropertyKey<float> MaximumKey =
        detail::makeProperty<float,
                             Slider,
                             &Slider::writeMaximum,
                             &Slider::maximum>("Slider.Maximum", Invalidation::Paint);

    /// @brief 属性标识：当前取值。
    ///
    /// 写入该键只触发重绘，不调用值变化回调。
    /// @param Value 名称实参 `"Slider.Value"` 的末段，仅参与标识比较。
    /// @param Paint 失效实参，写入后触发重绘。
    /// @return 以 `"Slider.Value"` 为名的属性标识。
    static inline const PropertyKey<float> ValueKey =
        detail::makeProperty<float, Slider, &Slider::writeValue, &Slider::value>(
            "Slider.Value", Invalidation::Paint);

    /// @brief 属性标识：方向键步长。
    ///
    /// 写入该键只影响之后的键盘操作，不触发测量或重绘。
    /// @param Step 名称实参 `"Slider.Step"` 的末段，仅参与标识比较。
    /// @param Paint 失效实参：步长本身不改外观。
    /// @return 以 `"Slider.Step"` 为名的属性标识。
    static inline const PropertyKey<float> StepKey =
        detail::makeProperty<float, Slider, &Slider::writeStep, &Slider::step>(
            "Slider.Step", Invalidation::Paint);

    /// @brief 属性标识：翻页键步长。
    ///
    /// 写入该键只影响之后的键盘操作，不触发测量或重绘。
    /// @param LargeStep 名称实参 `"Slider.LargeStep"` 的末段，仅参与标识比较。
    /// @param Paint 失效实参：步长本身不改外观。
    /// @return 以 `"Slider.LargeStep"` 为名的属性标识。
    static inline const PropertyKey<float> LargeStepKey =
        detail::makeProperty<float, Slider, &Slider::writeLargeStep, &Slider::largeStep>(
            "Slider.LargeStep", Invalidation::Paint);

protected:
    Size measure(Size availableSize) override;
    void paint(PaintContext& context) override;
    void onPointerEvent(PointerEventArgs& args) override;
    void onKeyEvent(KeyEventArgs& args) override;
    void onFocusChanged(FocusEventArgs& args) override;
    void collectProperties(std::vector<PropertyEntry>& properties) const override;
    void applyCommand(const Command& command) override;
    std::shared_ptr<const detail::ElementPayload> snapshotPayload() const override;
    void applyElement(const detail::ElementPayload& payload) override;
    /// @brief 命中区域：整行可点，因此就是控件边界。
    /// @return 控件本地坐标下的矩形。
    Shape surfaceGeometry() const override;
};

} // namespace jewel
