#pragma once

/// @file
/// @brief 单选按钮 `RadioButton`：组内互斥的选中状态、标签文本、选中回调与属性标识。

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

/// @brief 单选按钮（设计 05 §7.1）。
///
/// 一行"圆圈 + 标签"的输入控件：点一下选中，控件获得焦点时按空格或回车同样选中。
/// 同一组里最多有一个选中，选中一个就把组内其它的清掉——但**用户点已选中的那个不会
/// 取消**，单选按钮没有"空选"这个交互结果（WPF 与 MD3 一致）。
///
/// @par 分组
/// 组由控件自己算，不需要额外的组对象（与 WPF 的 `GroupName` 一致）：
/// - `groupName()` 为空：同一个父控件下的所有无名单选按钮是一组，嵌套容器各自成组。
/// - `groupName()` 非空：从控件树根开始找同名的那一组，可以跨容器。
///
/// @par 键盘
/// 空格/回车选中自己；上/左与下/右把选中往后/往前挪一格（到头回绕），并把焦点一起带走。
///
/// @par 焦点
/// 与 `Button` 一样，指针按下**不**取得焦点（`focusOnPress` 只留给输入型控件）：焦点由 Tab
/// 与程序化 `focus()` 给出，因此用鼠标点一下不会点亮焦点环。方向键之所以能用，靠的是 Tab
/// 给的焦点——点完仍想用方向键，先 Tab 进这一组。
///
/// @par 状态与过渡
/// 外观有三组并行状态：`CommonState`（普通 / 悬停 / 按下）、`FocusState` 与
/// `CheckStates`（未选 / 已选）。控件在输入到达时主动 `goToState()`，状态一变就把快照交给
/// 外观实现，怎么动、动多久由实现决定（设计 08 §5.9）。
///
/// 圆圈多大、圆点怎么收放、标签用什么字体与颜色，全归设计包；控件只缓存标签的排版。
///
/// @par 生命周期
/// 由 `Ref<T>` 持有；选中回调在控件存活期间有效。
/// @par 线程安全
/// 仅限 UI 线程。
class JEWEL_API RadioButton : public Control {
public:
    /// @brief 主状态组：同一时刻只有一个是当前状态。
    enum class CommonState : std::uint8_t {
        Normal,      ///< 指针不在单选按钮上，也没有按下。
        PointerOver, ///< 指针悬停在单选按钮上。
        Pressed,     ///< 指针主键在单选按钮上按下且尚未释放。
    };

    /// @brief 焦点状态组：与其它两组并行。
    enum class FocusState : std::uint8_t {
        Unfocused, ///< 没有键盘焦点。
        Focused,   ///< 持有键盘焦点。
    };

    /// @brief 选中状态组：与其它两组并行。
    enum class CheckState : std::uint8_t {
        Unchecked, ///< 未选中。
        Checked,   ///< 已选中：同组里唯一。
    };

    /// @brief 选中回调类型。
    ///
    /// 只在"这一项变成选中"之后调用：取消选中、以及程序化写入 `false` 都不回调。
    using CheckedHandler = std::function<void()>;

    /// @brief 构造未选中、按父容器分组的单选按钮。
    RadioButton() noexcept = default;

    /// @brief 用标签文本构造未选中的单选按钮。
    /// @param[in] text 标签文本。
    explicit RadioButton(std::string text);

    /// @brief 在指定调度器上构造未选中的单选按钮。
    /// @param[in] dispatcher 绑定到 UI 线程的调度器。
    explicit RadioButton(Dispatcher& dispatcher);

    /// @brief 销毁单选按钮。
    ~RadioButton() override;

    /// @brief 该类型的运行时标识。
    /// @return `RadioButton` 的 `TypeId`。
    static TypeId typeTag() noexcept { return typeIdOf<RadioButton>(); }

    /// @brief 实例的运行时类型标识。
    /// @return 恒为 `typeTag()`。
    TypeId typeId() const noexcept override { return typeTag(); }
    JEWEL_INSTANCE_FACTORY(RadioButton)

    /// @brief 设置标签文本。
    /// @param value 文本；空字符串表示只有圆圈。
    /// @return 自身引用，便于链式调用。
    RadioButton& text(std::string value);

    /// @brief 标签文本。
    /// @return 文本的引用。
    const std::string& text() const noexcept { return text_; }

    /// @brief 设置分组名。
    ///
    /// 空字符串表示按父容器分组；非空表示与控件树中同名的那一组互斥，可以跨容器。
    /// 分组在选中时按当前的树结构算，因此移动控件或改名都会立即生效。
    /// @param value 分组名。
    /// @return 自身引用，便于链式调用。
    RadioButton& groupName(std::string value);

    /// @brief 分组名。
    /// @return 分组名；空字符串表示按父容器分组。
    const std::string& groupName() const noexcept { return groupName_; }

    /// @brief 设置选中状态但不调用选中回调。
    ///
    /// 写入 `true` 会像用户点击一样清掉同组其它项；写入 `false` 只是取消自己。
    /// 与绑定属性的写入语义一致，用于程序化同步。
    /// @param value 是否选中。
    /// @return 自身引用，便于链式调用。
    RadioButton& checked(bool value);

    /// @brief 是否选中。
    /// @return 选中时为 `true`；默认未选中。
    bool isChecked() const noexcept { return state_ == CheckState::Checked; }

    /// @brief 程序化选中。
    ///
    /// 与点击一致：清掉同组其它项并调用选中回调；已经选中时什么也不做（不会取消）。
    void select();

    /// @brief 设置选中回调。
    /// @param handler 变为选中后调用的处理器；传空函数清除回调。
    /// @return 自身引用，便于链式调用。
    RadioButton& onChecked(CheckedHandler handler);

    /// @brief 当前主状态。
    /// @return 组内当前状态；用于模板分支与诊断。
    CommonState commonState() const { return states_.currentState<CommonState>(); }

    /// @brief 当前焦点状态。
    /// @return 组内当前状态；与其它两组并行成立。
    FocusState focusState() const { return states_.currentState<FocusState>(); }

    /// @brief 当前选中状态组里的状态。
    /// @return 与 `isChecked()` 同值，供状态组诊断使用。
    CheckState stateGroup() const { return states_.currentState<CheckState>(); }

private:
    void writeText(std::string value);
    void writeGroupName(std::string value);
    void writeChecked(bool value);
    // 属性键的读取函数只能按值返回，公开 getter 返回引用。
    std::string textValue() const { return text_; }
    std::string groupNameValue() const { return groupName_; }

public:
    // 属性标识（设计 05 §3.4）。
    /// @brief 属性标识：标签文本。
    ///
    /// 写入该键会触发重新测量。
    /// @param Text 名称实参 `"RadioButton.Text"` 的末段，仅参与标识比较。
    /// @param Measure 失效实参，写入后触发重新测量。
    /// @return 以 `"RadioButton.Text"` 为名的属性标识。
    static inline const PropertyKey<std::string> TextKey =
        detail::makeProperty<std::string,
                             RadioButton,
                             &RadioButton::writeText,
                             &RadioButton::textValue>("RadioButton.Text",
                                                      Invalidation::Measure);

    /// @brief 属性标识：分组名。
    ///
    /// 写入该键只影响之后按组互斥的范围，不触发测量或重绘。
    /// @param GroupName 名称实参 `"RadioButton.GroupName"` 的末段，仅参与标识比较。
    /// @param Paint 失效实参：改名本身不改布局。
    /// @return 以 `"RadioButton.GroupName"` 为名的属性标识。
    static inline const PropertyKey<std::string> GroupNameKey =
        detail::makeProperty<std::string,
                             RadioButton,
                             &RadioButton::writeGroupName,
                             &RadioButton::groupNameValue>("RadioButton.GroupName",
                                                           Invalidation::Paint);

    /// @brief 属性标识：是否选中。
    ///
    /// 写入该键只触发重绘，不调用选中回调。
    /// @param IsChecked 名称实参 `"RadioButton.IsChecked"` 的末段，仅参与标识比较。
    /// @param Paint 失效实参，写入后触发重绘。
    /// @return 以 `"RadioButton.IsChecked"` 为名的属性标识。
    static inline const PropertyKey<bool> IsCheckedKey =
        detail::makeProperty<bool,
                             RadioButton,
                             &RadioButton::writeChecked,
                             &RadioButton::isChecked>("RadioButton.IsChecked",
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
    style::RadioButtonView view() const;
    // 建立三组状态的组声明；成员初始化调用，所有构造路径都覆盖。
    VisualStateManager buildStates();
    // 标签排版：宽度、文本或样式变了才重排。
    void updateLayout(float availableWidth);
    // 与自己在同一组里的所有单选按钮，按树中的先后顺序（也是方向键的顺序）。
    std::vector<RadioButton*> group() const;
    // 清掉同组里除自己以外的选中。
    void uncheckGroup();
    // 方向键：选中并聚焦组内前/后一项，到头回绕。
    void moveSelection(int step);

    CheckedHandler checked_;
    std::string text_;
    std::string groupName_;
    CheckState state_ = CheckState::Unchecked;
    // 标签的排版缓存：控件用它测量，也把它交给外观实现落笔。
    TextLayout layout_;
    float layoutWidth_ = -1.0f;
    // 外观实现（绘制、度量、动画）由当前设计语言包提供，编译期选定；控件只转发状态。
    std::unique_ptr<style::RadioButtonVisual> visual_ =
        style::createRadioButtonVisual(visualHost());
    VisualStateManager states_ = buildStates();
};

} // namespace jewel
