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
#include <jewel/graphics/color.hpp>
#include <jewel/graphics/shape.hpp>
#include <jewel/ui/control.hpp>
#include <jewel/ui/input.hpp>
#include <jewel/ui/command.hpp>
#include <jewel/ui/property_key.hpp>
#include <jewel/ui/visual_states.hpp>

#include <cstdint>
#include <functional>
#include <memory>
#include <type_traits>

namespace jewel {

/// @brief 开关控件（设计 05 §7.1）。
///
/// 由一条轨道与一个滑块组成：点击轨道切换状态，控件获得焦点时按空格同样切换。
///
/// @par 状态与过渡
/// 外观有三组并行状态：`CommonState`（普通 / 悬停 / 按下）、`FocusState` 与
/// `CheckState`（关 / 开）。控件在输入到达时主动 `goToState()`，进入动作把四个**锚定变量**
/// （悬停 / 按下 / 焦点 / 选中进度）动到目标值，绘制时全部由这四个值算出来：
///
/// - 控件本体 60×48：轨道 52×32 居中，四周留出的余量正好放下 40 DIP 的状态层圆，命中区域
///   因此也是 MD3 的 48 DIP 触摸目标；
/// - 滑块直径：未选中 16 DIP、选中 24 DIP，按下两种状态都放大到 28 DIP（以静止圆心为锚）；
/// - 滑块颜色：未选中 `Outline`、选中 `OnPrimary`，交互中换成 `OnSurfaceVariant` /
///   `PrimaryContainer`（MD3 的 *-hover/focus/pressed-handle-color）；
/// - 状态层：滑块下面 40 DIP 的圆，颜色按选中取 `OnSurface`/`Primary`，强度取悬停 8%、
///   焦点 12%、按下 12% 中的最大者（三者不叠加）；
/// - 轨道：只在选中进度上混色（`SurfaceContainerHighest` ↔ `Primary`），交互时不变；未选中
///   的 2 DIP 描边随选中淡出。
///
/// 因此状态可以同时成立，过渡可以互相打断而不会打架。
///
/// @par 生命周期
/// 由 `Ref<T>` 持有；切换回调在控件存活期间有效。
/// @par 线程安全
/// 仅限 UI 线程。
class JEWEL_API ToggleSwitch : public Control {
public:
    /// @brief 主状态组：同一时刻只有一个是当前状态。
    enum class CommonState : std::uint8_t {
        Normal,      ///< 指针不在开关上，也没有按下。
        PointerOver, ///< 指针悬停在开关上。
        Pressed,     ///< 指针主键在开关上按下且尚未释放。
    };

    /// @brief 焦点状态组：与其它两组并行。
    enum class FocusState : std::uint8_t {
        Unfocused, ///< 没有键盘焦点。
        Focused,   ///< 持有键盘焦点。
    };

    /// @brief 勾选状态组：与其它两组并行。
    enum class CheckState : std::uint8_t {
        Off, ///< 关：轨道在左侧、浅色表面 + 描边。
        On,  ///< 开：滑块移到右侧、轨道用主色。
    };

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

    /// @brief 当前主状态。
    /// @return 组内当前状态；用于模板分支与诊断。
    CommonState commonState() const { return states_.currentState<CommonState>(); }

    /// @brief 当前焦点状态。
    /// @return 组内当前状态；与其它两组并行成立。
    FocusState focusState() const { return states_.currentState<FocusState>(); }

    /// @brief 当前勾选状态。
    /// @return 组内当前状态；与其它两组并行成立。
    CheckState checkState() const { return states_.currentState<CheckState>(); }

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
    void onFocusChanged(FocusEventArgs& args) override;
    void collectProperties(std::vector<PropertyEntry>& properties) const override;
    void applyCommand(const Command& command) override;
    std::shared_ptr<const detail::ElementPayload> snapshotPayload() const override;
    void applyElement(const detail::ElementPayload& payload) override;
    /// @brief 命中区域是 48 DIP 的触摸目标（控件边界），不是只有 32 DIP 高的轨道。
    /// @return 控件边界矩形。
    Shape surfaceGeometry() const override;

private:
    // 轨道矩形（控件本地坐标）：控件本体 = 轨道 + 每边 `kHaloMargin` + 上下给状态层留的余量。
    Rect trackRect() const;
    Shape trackShape() const;
    Shape knobShape() const;
    // 滑块的静止圆心与当前直径；状态层圆与滑块都以这个圆心为中心。
    float knobCenterX() const;
    float knobSize() const;
    // 建立三组状态与各自的进入动作；成员初始化调用，所有构造路径都覆盖。
    VisualStateManager buildStates();
    void applyCommonState(CommonState state);
    void applyFocusState(FocusState state);
    void applyCheckState(CheckState state);
    // 轨道与滑块的当前颜色：由选中进度在两端角色之间插值。
    Color trackColor() const;
    Color knobColor() const;
    // 状态层（滑块下面的圆）的强度。
    float stateLayerOpacity() const;

    ToggleHandler toggled_;
    bool checked_ = false;
    VisualStateManager states_ = buildStates();
    // 过渡进度：不是属性，只被 `paint()` 与 `knobShape()` 读。
    anim::AnimatedValue<float> hover_ = animatedValue(0.0f);
    anim::AnimatedValue<float> press_ = animatedValue(0.0f);
    anim::AnimatedValue<float> focus_ = animatedValue(0.0f);
    anim::AnimatedValue<float> on_ = animatedValue(0.0f);
    // 焦点环的脉冲进度：与 `focus_` 分开，因为环只做"出现"、失焦直接消失（与按钮一致）。
    anim::AnimatedValue<float> focusRing_ = animatedValue(0.0f);
};

} // namespace jewel
