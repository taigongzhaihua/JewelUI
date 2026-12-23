#pragma once

/// @file
/// @brief 范围滑杆 `RangeSlider`：在范围里选一段区间，两个拇指与键盘步进。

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
#include <jewel/ui/property_descriptor.hpp>

#include <cstdint>
#include <functional>
#include <memory>
#include <vector>

namespace jewel {

/// @brief 范围滑杆（设计 05 §7.1.14）。
///
/// 与 `Slider` 同一套手感，只是有两个拇指：下界 `low()` 与上界 `high()` 在
/// `minimum()`..`maximum()` 之间夹出一段区间，始终满足 `low <= high`。在轨道上按下
/// 就把**较近的那个拇指**挪到指针那里并开始拖拽，按住拖动 1:1 跟随；指针给出的是
/// 什么就是什么，不做取整（`step()` 只管键盘）。两个拇指重合时，按在中心左侧拖下界、
/// 右侧拖上界。
///
/// @par 键盘与焦点
/// 整只控件只有一个焦点停靠点，内部分"活动拇指"（`activeThumb()`）：指针操作哪个
/// 拇指，哪个就成为活动拇指；键盘只改活动拇指。左/下减 `step()`，右/上加 `step()`，
/// PageDown/PageUp 减/加 `largeStep()`，Home/End 到范围两端。活动拇指碰到另一个拇指
/// 就停下，不推着对方走。`Tab` 从下界走向上界、再按才把焦点交给下一个控件；
/// `Shift+Tab` 反向，因此两个拇指都能用键盘走到。
///
/// @par 取值
/// 写入一律夹进范围并保持 `low <= high`：把下界写过上界按下界上界夹住，把上界写过
/// 下界按下界下界夹住。程序化写入（属性键、`low()`、`high()`）**不**回调，回调代表
/// "用户动了它"；一次用户操作最多回调一次，参数是操作之后的两个值。
///
/// @par 焦点取得
/// 与 `Slider` 一样，指针按下**不**取得焦点（`focusOnPress` 只留给输入型控件）。
///
/// @par 外观
/// 轨道、选中的一段、两个拇指、状态层与焦点环都归设计包（`RangeSliderVisual`）；
/// 控件只决定两个比例、指针在哪只拇指上、按着哪只、活动拇指是哪只。
///
/// @par 生命周期
/// 由 `Ref<T>` 持有；值变化回调在控件存活期间有效。
/// @par 线程安全
/// 仅限 UI 线程。
class JEWEL_API RangeSlider : public Control {
public:
    /// @brief 拇指：下界或上界。
    enum class Thumb : std::uint8_t {
        Low,  ///< 下界拇指（`low()`）。
        High, ///< 上界拇指（`high()`）。
    };

    /// @brief 值变化回调类型。
    ///
    /// 只在用户操作（拖拽、点击、键盘）真的改变了任一取值之后调用；参数是操作之后的
    /// `(low, high)`。
    using ValueHandler = std::function<void(float low, float high)>;

    /// @brief 构造范围 0..100、取值为整段 [0, 100] 的范围滑杆。
    RangeSlider();

    /// @brief 在指定调度器上构造范围 0..100、取值为整段 [0, 100] 的范围滑杆。
    /// @param[in] dispatcher 绑定到 UI 线程的调度器。
    explicit RangeSlider(Dispatcher& dispatcher);

    /// @brief 销毁范围滑杆。
    ~RangeSlider() override;

    /// @brief 该类型的运行时标识。
    /// @return `RangeSlider` 的 `TypeId`。
    static TypeId typeTag() noexcept { return typeIdOf<RangeSlider>(); }

    /// @brief 实例的运行时类型标识。
    /// @return 恒为 `typeTag()`。
    TypeId typeId() const noexcept override { return typeTag(); }
    JEWEL_INSTANCE_FACTORY(RangeSlider)

    /// @brief 设置范围下界。
    /// @param value 下界；大于当前 `maximum()` 时把 `maximum()` 一并抬起。
    /// @return 自身引用，便于链式调用。
    RangeSlider& minimum(float value);

    /// @brief 范围下界。
    /// @return 下界；默认 0。
    float minimum() const noexcept { return minimum_; }

    /// @brief 设置范围上界。
    /// @param value 上界；小于当前 `minimum()` 时按 `minimum()` 算。
    /// @return 自身引用，便于链式调用。
    RangeSlider& maximum(float value);

    /// @brief 范围上界。
    /// @return 上界；默认 100。
    float maximum() const noexcept { return maximum_; }

    /// @brief 设置下界取值，夹进 `[minimum(), high()]` 且不回调。
    /// @param value 下界取值。
    /// @return 自身引用，便于链式调用。
    RangeSlider& low(float value);

    /// @brief 下界取值。
    /// @return 下界取值；默认 0。
    float low() const noexcept { return low_; }

    /// @brief 设置上界取值，夹进 `[low(), maximum()]` 且不回调。
    /// @param value 上界取值。
    /// @return 自身引用，便于链式调用。
    RangeSlider& high(float value);

    /// @brief 上界取值。
    /// @return 上界取值；默认 100。
    float high() const noexcept { return high_; }

    /// @brief 设置键盘方向键的步长。
    /// @param value 步长；负值与非有限值按 0 处理（此时方向键不再改变取值）。
    /// @return 自身引用，便于链式调用。
    RangeSlider& step(float value);

    /// @brief 键盘方向键的步长。
    /// @return 步长；默认 1。
    float step() const noexcept { return step_; }

    /// @brief 设置 PageUp/PageDown 的步长。
    /// @param value 步长；负值与非有限值按 0 处理。
    /// @return 自身引用，便于链式调用。
    RangeSlider& largeStep(float value);

    /// @brief PageUp/PageDown 的步长。
    /// @return 步长；默认 10。
    float largeStep() const noexcept { return largeStep_; }

    /// @brief 下界的归一化比例。
    /// @return 0..1；`maximum() <= minimum()` 时为 0。
    float lowProgress() const noexcept;

    /// @brief 上界的归一化比例。
    /// @return 0..1；`maximum() <= minimum()` 时为 0。
    float highProgress() const noexcept;

    /// @brief 设置值变化回调。
    /// @param handler 用户改变取值后调用的处理器；传空函数清除回调。
    /// @return 自身引用，便于链式调用。
    RangeSlider& onValueChanged(ValueHandler handler);

    /// @brief 设置当前活动拇指（不回调）。
    /// @param value 要激活的拇指。
    /// @return 自身引用，便于链式调用。
    RangeSlider& activeThumb(Thumb value);

    /// @brief 当前活动拇指。
    /// @return 键盘操作与焦点环作用的拇指；初始为下界。
    Thumb activeThumb() const noexcept { return activeThumb_; }

private:
    void writeMinimum(float value);
    void writeMaximum(float value);
    void writeLow(float value);
    void writeHigh(float value);
    void writeStep(float value);
    void writeLargeStep(float value);
    // 范围变化后把两个取值夹回去，并保持 low <= high。
    void normalizeValues();
    // 用户操作改某个拇指：走属性通道夹取，真的变了才回调。
    void setFromInput(Thumb thumb, float value);
    // 指针位置 -> 某个拇指的取值。拇指中心沿轨道走完整个行程。
    void setFromPointer(Thumb thumb, float positionX);
    // 键盘步进：只动活动拇指，碰到另一个拇指就停下。
    void stepActive(float delta);
    // 指针悬停 / 按下落在哪个拇指：变了才重绘并通知外观实现。
    void setInteraction(int hovered, int pressed);
    // 本地坐标离哪个拇指更近（重合时按中心左右分上下界）。
    int thumbAt(const style::RangeSliderGeometry& geometry, Point position) const noexcept;
    float valueAtX(const style::RangeSliderGeometry& geometry, float x) const noexcept;
    style::RangeSliderView view() const;

    ValueHandler changed_;
    float minimum_ = 0.0f;
    float maximum_ = 100.0f;
    float low_ = 0.0f;
    float high_ = 100.0f;
    float step_ = 1.0f;
    float largeStep_ = 10.0f;
    Thumb activeThumb_ = Thumb::Low;
    // 与 `RangeSliderView` 同一套下标：0 下界、1 上界、-1 无。
    int hoveredThumb_ = -1;
    int pressedThumb_ = -1;
    int draggingThumb_ = -1;
    // 外观实现（绘制、度量、几何）由当前设计语言包提供，编译期选定；控件只转发状态。
    detail::VisualSlot<style::createRangeSliderVisual> visual_{visualHost()};

public:
    // 属性标识（设计 05 §3.4）。
    /// @brief 属性标识：范围下界。
    ///
    /// 写入该键只触发重绘（轨道厚度固定，不改布局）。
    /// @param Minimum 名称实参 `"RangeSlider.Minimum"` 的末段，仅参与标识比较。
    /// @param Paint 失效实参，写入后触发重绘。
    /// @return 以 `"RangeSlider.Minimum"` 为名的属性标识。
    static inline const PropertyDescriptor<float> MinimumProperty =
        detail::makeProperty<float,
                             RangeSlider,
                             &RangeSlider::writeMinimum,
                             &RangeSlider::minimum>("RangeSlider.Minimum",
                                                    Invalidation::Paint);

    /// @brief 属性标识：范围上界。
    ///
    /// 写入该键只触发重绘。
    /// @param Maximum 名称实参 `"RangeSlider.Maximum"` 的末段，仅参与标识比较。
    /// @param Paint 失效实参，写入后触发重绘。
    /// @return 以 `"RangeSlider.Maximum"` 为名的属性标识。
    static inline const PropertyDescriptor<float> MaximumProperty =
        detail::makeProperty<float,
                             RangeSlider,
                             &RangeSlider::writeMaximum,
                             &RangeSlider::maximum>("RangeSlider.Maximum",
                                                    Invalidation::Paint);

    /// @brief 属性标识：下界取值。
    ///
    /// 写入该键只触发重绘，不调用值变化回调。
    /// @param Low 名称实参 `"RangeSlider.Low"` 的末段，仅参与标识比较。
    /// @param Paint 失效实参，写入后触发重绘。
    /// @return 以 `"RangeSlider.Low"` 为名的属性标识。
    static inline const PropertyDescriptor<float> LowProperty =
        detail::makeProperty<float, RangeSlider, &RangeSlider::writeLow, &RangeSlider::low>(
            "RangeSlider.Low", Invalidation::Paint);

    /// @brief 属性标识：上界取值。
    ///
    /// 写入该键只触发重绘，不调用值变化回调。
    /// @param High 名称实参 `"RangeSlider.High"` 的末段，仅参与标识比较。
    /// @param Paint 失效实参，写入后触发重绘。
    /// @return 以 `"RangeSlider.High"` 为名的属性标识。
    static inline const PropertyDescriptor<float> HighProperty =
        detail::makeProperty<float, RangeSlider, &RangeSlider::writeHigh, &RangeSlider::high>(
            "RangeSlider.High", Invalidation::Paint);

    /// @brief 属性标识：方向键步长。
    ///
    /// 写入该键只影响之后的键盘操作，不改变数值本身。
    /// @param Step 名称实参 `"RangeSlider.Step"` 的末段，仅参与标识比较。
    /// @param Paint 失效实参：步长本身不改外观。
    /// @return 以 `"RangeSlider.Step"` 为名的属性标识。
    static inline const PropertyDescriptor<float> StepProperty =
        detail::makeProperty<float, RangeSlider, &RangeSlider::writeStep, &RangeSlider::step>(
            "RangeSlider.Step", Invalidation::Paint);

    /// @brief 属性标识：翻页键步长。
    ///
    /// 写入该键只影响之后的键盘操作，不改变数值本身。
    /// @param LargeStep 名称实参 `"RangeSlider.LargeStep"` 的末段，仅参与标识比较。
    /// @param Paint 失效实参：步长本身不改外观。
    /// @return 以 `"RangeSlider.LargeStep"` 为名的属性标识。
    static inline const PropertyDescriptor<float> LargeStepProperty = detail::makeProperty<
        float, RangeSlider, &RangeSlider::writeLargeStep, &RangeSlider::largeStep>(
        "RangeSlider.LargeStep", Invalidation::Paint);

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
