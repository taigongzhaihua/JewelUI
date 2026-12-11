#pragma once

/// @file
/// @brief 复选框 `CheckBox`：勾选状态、标签文本、切换回调与属性标识。

// MSVC 未启用 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/graphics/shape.hpp>
#include <jewel/style/control_visual.hpp>
#include <jewel/text/text_layout.hpp>
#include <jewel/ui/command.hpp>
#include <jewel/ui/control.hpp>
#include <jewel/ui/input.hpp>
#include <jewel/ui/property_key.hpp>
#include <jewel/ui/visual_states.hpp>

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <type_traits>
#include <vector>

namespace jewel {

/// @brief 复选框（设计 05 §7.1）。
///
/// 一行"方框 + 标签"的输入控件：点击整行切换，控件获得焦点时按空格或回车同样切换。
/// 长什么样由当前设计语言包决定，控件只说"现在是悬停/按下/聚焦，勾到哪一档"。
///
/// @par 焦点
/// 与 `Button` 一样，指针按下**不**取得焦点（`focusOnPress` 只留给输入型控件）：焦点由 Tab
/// 与程序化 `focus()` 给出，因此用鼠标点一下不会点亮焦点环。要验证空格切换，先 Tab 过来。
///
/// @par 三种勾选状态
/// `Unchecked` → `Checked` → 三态打开时 `Indeterminate`，再点回到 `Unchecked`（与 WPF 的
/// 循环一致）。`Indeterminate` 只能由程序设置：它表示"底下那组值不一致"，用户点一下
/// 应当把它变成确定值，而不是点出第三种状态。
///
/// @par 状态与过渡
/// 外观有三组并行状态：`CommonState`（普通 / 悬停 / 按下）、`FocusState` 与
/// `CheckStates`（未选 / 已选 / 不确定）。控件在输入到达时主动 `goToState()`，状态一变就
/// 把快照交给外观实现，怎么动、动多久都由实现决定（设计 08 §5.9）。三组状态各自独立，
/// 可以同时成立，过渡互不打断。
///
/// 方框多大、对勾怎么画、标签用什么字体与颜色，全归设计包；控件只缓存标签的排版。
///
/// @par 生命周期
/// 由 `Ref<T>` 持有；切换回调在控件存活期间有效。
/// @par 线程安全
/// 仅限 UI 线程。
class JEWEL_API CheckBox : public Control {
public:
    /// @brief 主状态组：同一时刻只有一个是当前状态。
    enum class CommonState : std::uint8_t {
        Normal,      ///< 指针不在复选框上，也没有按下。
        PointerOver, ///< 指针悬停在复选框上。
        Pressed,     ///< 指针主键在复选框上按下且尚未释放。
    };

    /// @brief 焦点状态组：与其它两组并行。
    enum class FocusState : std::uint8_t {
        Unfocused, ///< 没有键盘焦点。
        Focused,   ///< 持有键盘焦点。
    };

    /// @brief 勾选状态组：与其它两组并行。
    enum class CheckState : std::uint8_t {
        Unchecked,     ///< 未勾选。
        Checked,       ///< 已勾选。
        Indeterminate, ///< 不确定：底下那组值不一致，只能由程序设置。
    };

    /// @brief 切换回调类型。
    ///
    /// 每次通过输入改变状态后以新状态调用。
    using ToggleHandler = std::function<void(CheckState)>;

    /// @brief 构造未勾选、两态的复选框。
    CheckBox() noexcept = default;

    /// @brief 用标签文本构造未勾选的复选框。
    /// @param[in] text 标签文本。
    explicit CheckBox(std::string text);

    /// @brief 在指定调度器上构造未勾选的复选框。
    /// @param[in] dispatcher 绑定到 UI 线程的调度器。
    explicit CheckBox(Dispatcher& dispatcher);

    /// @brief 销毁复选框。
    ~CheckBox() override;

    /// @brief 该类型的运行时标识。
    /// @return `CheckBox` 的 `TypeId`。
    static TypeId typeTag() noexcept { return typeIdOf<CheckBox>(); }

    /// @brief 实例的运行时类型标识。
    /// @return 恒为 `typeTag()`。
    TypeId typeId() const noexcept override { return typeTag(); }
    JEWEL_INSTANCE_FACTORY(CheckBox)

    /// @brief 设置标签文本。
    /// @param value 文本；空字符串表示只有方框。
    /// @return 自身引用，便于链式调用。
    CheckBox& text(std::string value);

    /// @brief 标签文本。
    /// @return 文本的引用。
    const std::string& text() const noexcept { return text_; }

    /// @brief 设置是否允许三态。
    ///
    /// 打开后点击的循环是未选 → 已选 → 不确定 → 未选；关闭时不确定态仍可由程序设置，
    /// 但用户点一下会把它变成确定值。
    /// @param value `true` 表示允许三态。
    /// @return 自身引用，便于链式调用。
    CheckBox& isThreeState(bool value);

    /// @brief 是否允许三态。
    /// @return 允许三态时为 `true`；默认 `false`。
    bool isThreeState() const noexcept { return threeState_; }

    /// @brief 设置勾选状态但不调用切换回调。
    ///
    /// 与绑定属性的写入语义一致，用于程序化同步（也包括设置不确定态）。
    /// @param value 新状态。
    /// @return 自身引用，便于链式调用。
    CheckBox& checkState(CheckState value);

    /// @brief 当前勾选状态。
    /// @return 状态；默认未勾选。
    CheckState checkState() const noexcept { return state_; }

    /// @brief 是否已勾选。
    /// @return 状态为 `Checked` 时为 `true`；不确定态不算勾选。
    bool isChecked() const noexcept { return state_ == CheckState::Checked; }

    /// @brief 程序化切换。
    ///
    /// 按当前三态设置走一圈，并调用切换回调。
    void toggle();

    /// @brief 设置状态切换回调。
    /// @param handler 切换后调用的处理器；传空函数清除回调。
    /// @return 自身引用，便于链式调用。
    CheckBox& onToggled(ToggleHandler handler);

    /// @brief 当前主状态。
    /// @return 组内当前状态；用于模板分支与诊断。
    CommonState commonState() const { return states_.currentState<CommonState>(); }

    /// @brief 当前焦点状态。
    /// @return 组内当前状态；与其它两组并行成立。
    FocusState focusState() const { return states_.currentState<FocusState>(); }

    /// @brief 当前勾选状态组里的状态。
    /// @return 与 `checkState()` 同值，供状态组诊断使用。
    CheckState stateGroup() const { return states_.currentState<CheckState>(); }

private:
    void writeText(std::string value);
    void writeThreeState(bool value);
    void writeCheckState(CheckState value);
    // 属性键的读取函数只能按值返回，公开 getter 返回引用。
    std::string textValue() const { return text_; }

public:
    // 属性标识（设计 05 §3.4）。
    /// @brief 属性标识：标签文本。
    ///
    /// 写入该键会触发重新测量。
    /// @param Text 名称实参 `"CheckBox.Text"` 的末段，仅参与标识比较。
    /// @param Measure 失效实参，写入后触发重新测量。
    /// @return 以 `"CheckBox.Text"` 为名的属性标识。
    static inline const PropertyKey<std::string> TextKey =
        detail::makeProperty<std::string,
                             CheckBox,
                             &CheckBox::writeText,
                             &CheckBox::textValue>("CheckBox.Text", Invalidation::Measure);

    /// @brief 属性标识：勾选状态。
    ///
    /// 写入该键只触发重绘，不调用切换回调。
    /// @param CheckState 名称实参 `"CheckBox.CheckState"` 的末段，仅参与标识比较。
    /// @param Paint 失效实参，写入后触发重绘。
    /// @return 以 `"CheckBox.CheckState"` 为名的属性标识。
    static inline const PropertyKey<CheckState> CheckStateKey =
        detail::makeProperty<CheckState,
                             CheckBox,
                             &CheckBox::writeCheckState,
                             &CheckBox::checkState>("CheckBox.CheckState", Invalidation::Paint);

    /// @brief 属性标识：是否允许三态。
    ///
    /// 写入该键只影响之后的点击循环，不触发测量或重绘。
    /// @param IsThreeState 名称实参 `"CheckBox.IsThreeState"` 的末段，仅参与标识比较。
    /// @param Paint 失效实参：开关本身不改布局。
    /// @return 以 `"CheckBox.IsThreeState"` 为名的属性标识。
    static inline const PropertyKey<bool> IsThreeStateKey =
        detail::makeProperty<bool,
                             CheckBox,
                             &CheckBox::writeThreeState,
                             &CheckBox::isThreeState>("CheckBox.IsThreeState",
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
    /// @brief 命中区域：整行可点，因此就是外观实现给出的那份形状。
    /// @return 外观实现给的命中形状。
    Shape surfaceGeometry() const override { return visual_->surface(view()); }

private:
    // 交给外观实现的输入快照。
    style::CheckBoxView view() const;
    // 建立三组状态的组声明；成员初始化调用，所有构造路径都覆盖。
    VisualStateManager buildStates();
    // 标签排版：宽度、文本或样式变了才重排。
    void updateLayout(float availableWidth);

    ToggleHandler toggled_;
    std::string text_;
    CheckState state_ = CheckState::Unchecked;
    bool threeState_ = false;
    // 标签的排版缓存：控件用它测量，也把它交给外观实现落笔。
    TextLayout layout_;
    float layoutWidth_ = -1.0f;
    // 外观实现（绘制、度量、动画）由当前设计语言包提供，编译期选定；控件只转发状态。
    std::unique_ptr<style::CheckBoxVisual> visual_ =
        style::createCheckBoxVisual(visualHost());
    VisualStateManager states_ = buildStates();
};

} // namespace jewel
