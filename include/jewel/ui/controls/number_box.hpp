#pragma once

/// @file
/// @brief 数字输入框 `NumberBox`：文本编辑 + 上下步进按钮。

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
#include <jewel/ui/controls/text_box.hpp>
#include <jewel/ui/input.hpp>
#include <jewel/ui/property_descriptor.hpp>

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace jewel {

/// @brief 数字输入框（设计 05 §7.1.15）。
///
/// 一个只收数字的单行文本框，右侧带一列上下步进按钮。文本编辑（光标、选区、撤销、
/// 剪贴板、输入法、默认右键菜单）全部交给内部子文本框，因此与 `TextBox` 同一套手感；
/// 本控件只负责**数值**：解析、夹取、格式化、步进与回调。
///
/// @par 取值与提交
/// `value()` 是唯一的事实来源，总是在 `minimum()`..`maximum()` 里（范围永不倒挂）。
/// 键入期间不改值：按 `Enter`、失焦或调用 `commit()` 时才把文本解析成数字——合法就夹进
/// 范围并格式化回文本，非法就退回当前值（不回调）。用户键入与粘贴只能产生数字的合法前缀
/// （数字、正负号、小数点，以及开启千分位后的逗号），非数字字符不会进入文本。程序化写入
/// `value()` 只改值与文本，**不**回调；`onValueChanged(double)` 只在用户操作（步进按钮、
/// 键盘步进、提交文本）真的改变了取值之后调用。
///
/// @par 千分位
/// 默认关闭；`thousandsSeparator(true)` 后程序化写入、提交与步进都按三位分组显示整数部分
/// （如 `1,234,567.5`），输入与粘贴也接受其中的逗号。格式化只影响显示文本，`value()` 始终
/// 是原始数值。
///
/// @par 键盘
/// 焦点落在内部文本框上（整只控件只有一个焦点停靠点）。上/下方向键按 `step()` 步进，
/// PageUp/PageDown 按 `largeStep()` 步进，`Enter` 提交文本，`Esc` 丢弃未提交的文本；
/// 其余按键与编辑操作都归文本框。
///
/// @par 步进按钮
/// 右侧步进列是包按自己的令牌画出来的（`NumberBoxVisual`），不是子控件：上半是加、
/// 下半是减，在同一个按钮上按下并松开才步进一次（按住不连发）。点击步进按钮会让文本框
/// 失去焦点，因此未提交的文本先被提交，再步进。
///
/// @par 禁用
/// `enabled(false)` 会同步禁用内部文本框并吞掉指针/键盘事件；指针与键盘都不再响应。
///
/// @par 生命周期
/// 由 `Ref<T>` 持有；值变化回调在控件存活期间有效。
/// @par 线程安全
/// 仅限 UI 线程。
class JEWEL_API NumberBox : public Control {
public:
    /// @brief 值变化回调类型。
    ///
    /// 只在用户操作真的改变了取值之后调用；参数是新的取值。
    using ValueHandler = std::function<void(double)>;

    /// @brief 构造取值 0、无上下界的数字输入框。
    NumberBox();

    /// @brief 以初始取值构造数字输入框。
    /// @param value 初始取值。
    explicit NumberBox(double value);

    /// @brief 在指定调度器上构造数字输入框。
    /// @param[in] dispatcher 绑定到 UI 线程的调度器。
    explicit NumberBox(Dispatcher& dispatcher);

    /// @brief 销毁数字输入框。
    ~NumberBox() override;

    /// @brief 该类型的运行时标识。
    /// @return `NumberBox` 的 `TypeId`。
    static TypeId typeTag() noexcept { return typeIdOf<NumberBox>(); }

    /// @brief 实例的运行时类型标识。
    /// @return 恒为 `typeTag()`。
    TypeId typeId() const noexcept override { return typeTag(); }
    JEWEL_INSTANCE_FACTORY(NumberBox)

    /// @brief 设置当前取值，夹进范围、格式化文本且不回调。
    /// @param value 取值。
    /// @return 自身引用，便于链式调用。
    NumberBox& value(double value);

    /// @brief 当前取值。
    /// @return 夹进范围之后的取值；默认 0。
    double value() const noexcept { return value_; }

    /// @brief 设置范围下界。
    /// @param value 下界；大于当前 `maximum()` 时把 `maximum()` 一并抬起。
    /// @return 自身引用，便于链式调用。
    NumberBox& minimum(double value);

    /// @brief 范围下界。
    /// @return 下界；默认是 double 能表示的最小有限值（相当于不设下界）。
    double minimum() const noexcept { return minimum_; }

    /// @brief 设置范围上界。
    /// @param value 上界；小于当前 `minimum()` 时按 `minimum()` 算。
    /// @return 自身引用，便于链式调用。
    NumberBox& maximum(double value);

    /// @brief 范围上界。
    /// @return 上界；默认是 double 能表示的最大有限值（相当于不设上界）。
    double maximum() const noexcept { return maximum_; }

    /// @brief 设置上/下方向键与步进按钮的步长。
    /// @param value 步长；负值与非有限值按 0 处理（此时步进不再改变取值）。
    /// @return 自身引用，便于链式调用。
    NumberBox& step(double value);

    /// @brief 方向键与步进按钮的步长。
    /// @return 步长；默认 1。
    double step() const noexcept { return step_; }

    /// @brief 设置 PageUp/PageDown 的步长。
    /// @param value 步长；负值与非有限值按 0 处理。
    /// @return 自身引用，便于链式调用。
    NumberBox& largeStep(double value);

    /// @brief PageUp/PageDown 的步长。
    /// @return 步长；默认 10。
    double largeStep() const noexcept { return largeStep_; }

    /// @brief 设置空文本时显示的占位文本（转发给内部文本框）。
    /// @param value 占位文本；空串表示不显示。
    /// @return 自身引用，便于链式调用。
    NumberBox& placeholder(std::string value);

    /// @brief 当前占位文本。
    /// @return 占位文本；默认空。
    const std::string& placeholder() const noexcept { return placeholder_; }

    /// @brief 设置外观样式名（与 `TextBox` 同一套词表）。
    /// @param value 样式名；空字符串表示用设计包的默认样式。
    /// @return 自身引用，便于链式调用。
    NumberBox& variant(std::string value);

    /// @brief 当前外观样式名。
    /// @return 样式名；默认空。
    const std::string& variant() const noexcept { return variant_; }

    /// @brief 设置是否自动显示千分位分组。
    /// @param value `true` 时整数部分每三位用逗号分组。
    /// @return 自身引用，便于链式调用。
    NumberBox& thousandsSeparator(bool value);

    /// @brief 是否自动显示千分位分组。
    /// @return 开启时为 `true`；默认关闭。
    bool thousandsSeparator() const noexcept { return thousandsSeparator_; }

    /// @brief 内部文本框里此刻的原始文本（可能尚未提交成取值）。
    /// @return 文本框文本的引用。
    const std::string& text() const noexcept;

    /// @brief 提交当前文本：与按 `Enter` 或失焦相同。
    ///
    /// 合法文本会夹进范围并格式化回文本，取值真的变了才调用 `onValueChanged()`；
    /// 非法文本退回当前取值。
    void commit();

    /// @brief 设置值变化回调。
    /// @param handler 用户改变取值后调用的处理器；传空函数清除回调。
    /// @return 自身引用，便于链式调用。
    NumberBox& onValueChanged(ValueHandler handler);

private:
    void initField(Dispatcher* dispatcher);
    void writeValue(double value);
    void writeMinimum(double value);
    void writeMaximum(double value);
    void writeStep(double value);
    void writeLargeStep(double value);
    void writePlaceholder(std::string value);
    void writeVariant(std::string value);
    void writeThousandsSeparator(bool value);
    // 范围变化后把取值夹回去；取值变了就同步文本。
    void clampValue();
    // 用户操作改值：走属性通道夹取，真的变了才回调。
    void setFromInput(double value);
    // 按步长步进一次：先把文本里合法的输入作为起点，再加步长并夹取。
    void stepBy(double delta);
    // 把文本提交成取值（含回调与退回非法输入）。
    void commitText();
    // 用当前取值重写内部文本框的文本（最短往返表示）。
    void showValue();
    void setSpinState(int hovered, int pressed);
    style::NumberBoxView view() const;
    // 属性键的读取函数必须按值返回（见 `makeProperty` 契约）。
    std::string placeholderValue() const { return placeholder_; }
    std::string variantValue() const { return variant_; }
    bool thousandsSeparatorValue() const noexcept { return thousandsSeparator_; }

    ValueHandler changed_;
    // 文本编辑交给内部文本框；整只控件只有一个焦点停靠点（落在子文本框上）。
    Ref<TextBox> field_;
    double minimum_ = -1.7976931348623157e308;
    double maximum_ = 1.7976931348623157e308;
    double value_ = 0.0;
    double step_ = 1.0;
    double largeStep_ = 10.0;
    std::string placeholder_;
    std::string variant_;
    bool thousandsSeparator_ = false;
    // 步进列上的指针状态：0 上、1 下、-1 无（与 `NumberBoxView` 同一套下标）。
    int hoveredSpin_ = -1;
    int pressedSpin_ = -1;
    // 外观实现（步进列）由当前设计语言包提供，编译期选定；控件只转发状态。
    detail::VisualSlot<style::createNumberBoxVisual> visual_{visualHost()};

public:
    // 属性标识（设计 05 §3.4）。
    /// @brief 属性标识：当前取值。
    ///
    /// 写入该键夹进范围、格式化文本且不回调；`Element` 值与 `Binding` 都经由它写入。
    /// @param Value 名称实参 `"NumberBox.Value"` 的末段，仅参与标识比较。
    /// @param Paint 失效实参，写入后触发重绘。
    /// @return 以 `"NumberBox.Value"` 为名的属性标识。
    static inline const PropertyDescriptor<double> ValueProperty =
        detail::makeProperty<double, NumberBox, &NumberBox::writeValue, &NumberBox::value>(
            "NumberBox.Value", Invalidation::Paint);

    /// @brief 属性标识：范围下界。
    /// @param Minimum 名称实参 `"NumberBox.Minimum"` 的末段，仅参与标识比较。
    /// @param Paint 失效实参，写入后触发重绘。
    /// @return 以 `"NumberBox.Minimum"` 为名的属性标识。
    static inline const PropertyDescriptor<double> MinimumProperty =
        detail::makeProperty<double, NumberBox, &NumberBox::writeMinimum, &NumberBox::minimum>(
            "NumberBox.Minimum", Invalidation::Paint);

    /// @brief 属性标识：范围上界。
    /// @param Maximum 名称实参 `"NumberBox.Maximum"` 的末段，仅参与标识比较。
    /// @param Paint 失效实参，写入后触发重绘。
    /// @return 以 `"NumberBox.Maximum"` 为名的属性标识。
    static inline const PropertyDescriptor<double> MaximumProperty =
        detail::makeProperty<double, NumberBox, &NumberBox::writeMaximum, &NumberBox::maximum>(
            "NumberBox.Maximum", Invalidation::Paint);

    /// @brief 属性标识：方向键步长。
    /// @param Step 名称实参 `"NumberBox.Step"` 的末段，仅参与标识比较。
    /// @param Paint 失效实参：步长本身不改外观。
    /// @return 以 `"NumberBox.Step"` 为名的属性标识。
    static inline const PropertyDescriptor<double> StepProperty =
        detail::makeProperty<double, NumberBox, &NumberBox::writeStep, &NumberBox::step>(
            "NumberBox.Step", Invalidation::Paint);

    /// @brief 属性标识：翻页键步长。
    /// @param LargeStep 名称实参 `"NumberBox.LargeStep"` 的末段，仅参与标识比较。
    /// @param Paint 失效实参：步长本身不改外观。
    /// @return 以 `"NumberBox.LargeStep"` 为名的属性标识。
    static inline const PropertyDescriptor<double> LargeStepProperty = detail::makeProperty<
        double, NumberBox, &NumberBox::writeLargeStep, &NumberBox::largeStep>(
        "NumberBox.LargeStep", Invalidation::Paint);

    /// @brief 属性标识：占位文本。
    /// @param Placeholder 名称实参 `"NumberBox.Placeholder"` 的末段，仅参与标识比较。
    /// @param Paint 失效实参，写入后触发重绘。
    /// @return 以 `"NumberBox.Placeholder"` 为名的属性标识。
    static inline const PropertyDescriptor<std::string> PlaceholderProperty = detail::makeProperty<
        std::string, NumberBox, &NumberBox::writePlaceholder, &NumberBox::placeholderValue>(
        "NumberBox.Placeholder", Invalidation::Paint);

    /// @brief 属性标识：外观样式名。
    /// @param Variant 名称实参 `"NumberBox.Variant"` 的末段，仅参与标识比较。
    /// @param Measure 失效实参，写入后触发重新测量。
    /// @return 以 `"NumberBox.Variant"` 为名的属性标识。
    static inline const PropertyDescriptor<std::string> VariantProperty = detail::makeProperty<
        std::string, NumberBox, &NumberBox::writeVariant, &NumberBox::variantValue>(
        "NumberBox.Variant", Invalidation::Measure);

    /// @brief 属性标识：自动千分位分组。
    /// @param ThousandsSeparator 名称实参 `"NumberBox.ThousandsSeparator"` 的末段，
    /// 仅参与标识比较。
    /// @param Measure 失效实参：分组后显示文本宽度会变化。
    /// @return 以 `"NumberBox.ThousandsSeparator"` 为名的属性标识。
    static inline const PropertyDescriptor<bool> ThousandsSeparatorProperty =
        detail::makeProperty<bool, NumberBox, &NumberBox::writeThousandsSeparator,
                             &NumberBox::thousandsSeparatorValue>(
            "NumberBox.ThousandsSeparator", Invalidation::Measure);

protected:
    Size measure(Size availableSize) override;
    void arrange(Rect finalRect) override;
    void paint(PaintContext& context) override;
    void onPointerEvent(PointerEventArgs& args) override;
    void onKeyEvent(KeyEventArgs& args) override;
    void onFocusChanged(FocusEventArgs& args) override;
    void onEnabledChanged(bool enabled) override;
    void collectProperties(std::vector<PropertyEntry>& properties) const override;
    void applyCommand(const Command& command) override;
    std::shared_ptr<const detail::ElementPayload> snapshotPayload() const override;
    void applyElement(const detail::ElementPayload& payload) override;
    /// @brief 命中区域：整只控件（文本框与步进列都算）。
    /// @return 控件本地坐标下的矩形。
    Shape surfaceGeometry() const override;
};

} // namespace jewel
