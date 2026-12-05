#pragma once

/// @file
/// @brief 开关控件 `ToggleSwitch`：状态、切换回调与属性标识。

// MSVC 未启用 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/graphics/shape.hpp>
#include <jewel/ui/control.hpp>
#include <jewel/ui/input.hpp>
#include <jewel/ui/command.hpp>
#include <jewel/ui/property_key.hpp>

#include <functional>
#include <memory>
#include <type_traits>

namespace jewel {

/// @brief 开关控件（设计 05 §7.1）。
///
/// 由一条轨道与一个滑块组成；滑块在两个端点之间移动，暂时没有动画（动效令牌
/// 会被读取，但动画系统在 M5 落地）。点击轨道切换状态，控件获得焦点时按空格
/// 同样切换。
///
/// @par 生命周期
/// 由 `Ref<T>` 持有；切换回调在控件存活期间有效。
/// @par 线程安全
/// 仅限 UI 线程。
class JEWEL_API ToggleSwitch : public Control {
public:
    /// @brief 状态切换回调类型。
    ///
    /// 每次通过输入改变状态后以新值调用。
    using ToggleHandler = std::function<void(bool)>;

    /// @brief 构造关闭状态的开关。
    ToggleSwitch() noexcept = default;

    /// @brief 在指定调度器上构造关闭状态的开关。
    /// @param[in] dispatcher 绑定到 UI 线程的调度器。
    explicit ToggleSwitch(Dispatcher& dispatcher);

    /// @brief 该类型的运行时标识。
    /// @return `ToggleSwitch` 的 `TypeId`。
    static TypeId typeTag() noexcept { return typeIdOf<ToggleSwitch>(); }

    /// @brief 实例的运行时类型标识。
    /// @return 恒为 `typeTag()`。
    TypeId typeId() const noexcept override { return typeTag(); }

    /// @brief 设置开关状态但不调用切换回调。
    ///
    /// 与绑定属性的写入语义一致，用于程序化同步。
    /// @param value 新状态；`true` 为开。
    /// @return 自身引用，便于链式调用。
    ToggleSwitch& checked(bool value);

    /// @brief 当前开关状态。
    /// @return 开启时为 `true`；默认关闭。
    bool isChecked() const noexcept { return checked_; }

    /// @brief 程序化切换。
    ///
    /// 翻转状态并调用切换回调。
    void toggle();

    /// @brief 设置状态切换回调。
    /// @param handler 切换后调用的处理器；传空函数清除回调。
    /// @return 自身引用，便于链式调用。
    ToggleSwitch& onToggled(ToggleHandler handler);

private:
    void writeChecked(bool value);

public:
    // 属性标识（设计 05 §3.4）。
    /// @brief 属性标识：开关状态。
    ///
    /// 写入该键只触发重绘，不调用切换回调。
    /// @param Checked 名称实参 `"ToggleSwitch.Checked"` 的末段，仅参与标识比较。
    /// @param Paint 失效实参，写入后触发重绘。
    /// @return 以 `"ToggleSwitch.Checked"` 为名的属性标识。
    static inline const PropertyKey<bool> CheckedKey =
        detail::makeProperty<bool,
                             ToggleSwitch,
                             &ToggleSwitch::writeChecked,
                             &ToggleSwitch::isChecked>("ToggleSwitch.Checked",
                                                       Invalidation::Paint);

protected:
    Size measure(Size availableSize) override;
    void paint(PaintContext& context) override;
    void onPointerEvent(PointerEventArgs& args) override;
    void onKeyEvent(KeyEventArgs& args) override;
    void collectProperties(std::vector<PropertyEntry>& properties) const override;
    void applyCommand(const Command& command) override;
    std::shared_ptr<const detail::ElementPayload> snapshotPayload() const override;
    void applyElement(const detail::ElementPayload& payload) override;
    /// @brief 轨道形状：命中范围与圆角一致。
    /// @return 开关轨道的形状。
    Shape surfaceGeometry() const override { return trackShape(); }

private:
    Shape trackShape() const;
    Shape knobShape() const;

    ToggleHandler toggled_;
    bool checked_ = false;
};

} // namespace jewel
