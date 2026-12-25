#pragma once

/// @file
/// @brief 可展开容器 `Expander`：标题行 + 可折叠内容区。

// MSVC 未启用 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/animation/animated_value.hpp>
#include <jewel/animation/animation_handle.hpp>
#include <jewel/core/export.hpp>
#include <jewel/style/control_visual.hpp>
#include <jewel/ui/command.hpp>
#include <jewel/ui/control.hpp>
#include <jewel/ui/element.hpp>
#include <jewel/ui/input.hpp>
#include <jewel/ui/property_descriptor.hpp>

#include <cstdint>
#include <functional>
#include <memory>
#include <string>

namespace jewel {

/// @brief 内容展开方向。
enum class ExpanderExpandDirection : std::uint8_t {
    Down = 0, ///< 标题在上、内容向下展开（默认）。
    Up = 1,   ///< 标题在下、内容向上展开。
};

/// @brief 可展开容器（设计 05 §7.1.25）：一行可点击的标题 + 可折叠的内容区。
///
/// 标题栏与内容区是同一个控件的两部分：`header()` 是标题文字（由外观实现按主题字号
/// 排版），`content()` 是任意元素，挂载在内部页面承载件里。收起只折叠内容宿主，
/// 不会卸载内容——滚动位置、输入焦点与页内状态在再次展开时仍在。
///
/// @par 展开与回调
/// `isExpanded(bool)` 是程序化写入：只改状态与动画，不回调（与 `ToggleButton::checked()`
/// 同一语义）。用户操作（点击标题栏、空格/回车、`toggle()`）改变状态后调用
/// `onExpandedChanged(bool)`，参数是新状态。展开与收起按设计包动效平滑过渡：标题与
/// 内容高度连续变化，内容在控件边界内被裁剪。
///
/// @par 方向
/// `expandDirection()` 选择内容向下（默认）或向上展开。向上时标题贴着控件底边，
/// 内容从标题上方展开。
///
/// @par 输入
/// 控件可获焦；指针点击标题栏、空格与回车切换展开状态。内容区的子控件保持自己的
/// 命中与键盘语义，点击内容不会误触发标题栏。禁用时标题与内容都不响应输入。
///
/// @par 生命周期
/// 由 `Ref<T>` 持有；标题、内容与展开回调在控件存活期间有效。
/// @par 线程安全
/// 仅限 UI 线程。
class JEWEL_API Expander : public Control {
public:
    /// @brief 展开状态变化回调：参数是新的展开状态。
    using ExpandedHandler = std::function<void(bool)>;

    /// @brief 构造空的收起状态的展开器。
    Expander();

    /// @brief 以标题构造收起状态的展开器。
    /// @param[in] header 标题文字，UTF-8 编码。
    explicit Expander(std::string header);

    /// @brief 以标题与内容构造收起状态的展开器。
    /// @param[in] header 标题文字，UTF-8 编码。
    /// @param[in] content 内容根元素。
    Expander(std::string header, Element content);

    /// @brief 在指定调度器上构造展开器。
    /// @param[in] dispatcher 绑定到 UI 线程的调度器。
    explicit Expander(Dispatcher& dispatcher);

    /// @brief 销毁展开器。
    ~Expander() override;

    /// @brief 该类型的运行时标识。
    /// @return `Expander` 的 `TypeId`。
    static TypeId typeTag() noexcept { return typeIdOf<Expander>(); }

    /// @brief 实例的运行时类型标识。
    /// @return 恒为 `typeTag()`。
    TypeId typeId() const noexcept override { return typeTag(); }
    JEWEL_INSTANCE_FACTORY(Expander)

    /// @brief 设置标题文字。
    /// @param[in] value 标题文字；空字符串表示不画标题。
    /// @return 自身引用，便于链式调用。
    Expander& header(std::string value);

    /// @brief 当前标题文字。
    /// @return 标题文字的引用。
    const std::string& header() const noexcept { return header_; }

    /// @brief 设置内容元素。
    /// @param[in] value 内容根元素；空元素表示没有内容。
    /// @return 自身引用，便于链式调用。
    Expander& content(Element value);

    /// @brief 当前内容元素。
    /// @return 内容元素的引用。
    const Element& content() const noexcept { return content_; }

    /// @brief 设置展开状态（程序化写入，不回调）。
    /// @param[in] value `true` 表示展开。
    /// @return 自身引用，便于链式调用。
    Expander& isExpanded(bool value);

    /// @brief 当前是否展开。
    /// @return 展开时为 `true`；默认收起。
    bool isExpanded() const noexcept { return expanded_; }

    /// @brief 设置内容展开方向。
    /// @param[in] value 展开方向；默认 `Down`。
    /// @return 自身引用，便于链式调用。
    Expander& expandDirection(ExpanderExpandDirection value);

    /// @brief 当前展开方向。
    /// @return 展开方向。
    ExpanderExpandDirection expandDirection() const noexcept { return expandDirection_; }

    /// @brief 程序化切换展开状态并调用回调。
    ///
    /// 与用户点击标题栏等价（`ToggleButton::toggle()` 同一语义）；`isExpanded()` 不回调。
    void toggle();

    /// @brief 设置展开状态变化回调。
    /// @param[in] handler 状态因用户操作改变后调用的处理器；传空函数清除回调。
    /// @return 自身引用，便于链式调用。
    Expander& onExpandedChanged(ExpandedHandler handler);

    /// @brief 当前展开状态变化回调。
    /// @return 处理器引用。
    const ExpandedHandler& expandedChanged() const noexcept { return expandedChanged_; }

private:
    void writeHeader(std::string value);
    void writeContent(Element value);
    void writeExpanded(bool value);
    void writeExpandDirection(ExpanderExpandDirection value);

    std::string headerValue() const { return header_; }
    Element contentValue() const { return content_; }
    bool expandedValue() const noexcept { return expanded_; }
    ExpanderExpandDirection expandDirectionValue() const noexcept { return expandDirection_; }

public:
    /// @brief 属性标识：标题文字。
    static inline const PropertyDescriptor<std::string> HeaderProperty =
        detail::makeProperty<std::string, Expander, &Expander::writeHeader,
                             &Expander::headerValue>("Expander.Header",
                                                     Invalidation::Measure);

    /// @brief 属性标识：内容元素。
    static inline const PropertyDescriptor<Element> ContentProperty =
        detail::makeProperty<Element, Expander, &Expander::writeContent,
                             &Expander::contentValue>("Expander.Content",
                                                      Invalidation::Measure);

    /// @brief 属性标识：是否展开。
    static inline const PropertyDescriptor<bool> IsExpandedProperty =
        detail::makeProperty<bool, Expander, &Expander::writeExpanded,
                             &Expander::expandedValue>("Expander.IsExpanded",
                                                       Invalidation::Measure);

    /// @brief 属性标识：展开方向。
    static inline const PropertyDescriptor<ExpanderExpandDirection> ExpandDirectionProperty =
        detail::makeProperty<ExpanderExpandDirection, Expander,
                             &Expander::writeExpandDirection,
                             &Expander::expandDirectionValue>(
            "Expander.ExpandDirection", Invalidation::Measure);

protected:
    /// @brief 测量标题与内容，给出展开器期望尺寸。
    /// @param[in] availableSize 可用尺寸，单位 DIP。
    /// @return 期望尺寸，单位 DIP。
    Size measure(Size availableSize) override;

    /// @brief 把标题表面、内容宿主摆进内容盒。
    /// @param[in] finalRect 最终矩形，单位 DIP。
    void arrange(Rect finalRect) override;

    /// @brief 指针：标题栏悬停、按下与切换。
    /// @param[in,out] args 指针事件参数。
    void onPointerEvent(PointerEventArgs& args) override;

    /// @brief 键盘：空格与回车切换展开状态。
    /// @param[in,out] args 键盘事件参数。
    void onKeyEvent(KeyEventArgs& args) override;

    /// @brief 焦点变化时刷新外观。
    /// @param[in,out] args 焦点事件参数。
    void onFocusChanged(FocusEventArgs& args) override;

    /// @brief 禁用时清掉悬停与按下状态。
    /// @param[in] enabled 是否可用。
    void onEnabledChanged(bool enabled) override;

    /// @brief 模板实例化后取回表面绘制件与内容宿主。
    void onApplyTemplate() override;

    /// @brief 默认模板：表面绘制件 + 内容宿主。
    /// @return 控件模板。
    ControlTemplate buildDefaultTemplate() const override;

    /// @brief 收集本类声明的属性（设计 05 §3.4）。
    /// @param[out] properties 追加属性的列表。
    void collectProperties(std::vector<PropertyEntry>& properties) const override;

    /// @brief 把声明式命令接到用户切换上。
    /// @param[in] command 命令。
    void applyCommand(const Command& command) override;

    /// @brief 让展开回调随元素快照往返。
    /// @return 声明式载荷。
    std::shared_ptr<const detail::ElementPayload> snapshotPayload() const override;

    /// @brief 接收元素快照里的展开回调。
    /// @param[in] payload 声明式载荷。
    void applyElement(const detail::ElementPayload& payload) override;

    /// @brief 命中区域：容器的圆角轮廓。
    /// @return 容器形状。
    Shape surfaceGeometry() const override {
        style::ExpanderView snapshot = view();
        snapshot.bounds = contentSlot();
        return visual_->surface(snapshot);
    }

private:
    class Impl;

    void init();
    // 用户作用于标题栏：切换状态并调用回调。
    void toggleFromUser();
    // 启动或打断展开进度动画。
    void animateReveal();
    // 展开进度变化：同步内容宿主激活状态并重新布局。
    void onRevealChanged();
    // 把内容元素对到页面承载件槽位上（不立即挂载）。
    void syncContentSlot();
    // 展开时激活内容槽、收起时折叠内容槽（保活但清焦点）。
    void syncContentActivation();
    // 状态变化后通知外观实现并让表面重画。
    void refreshVisual();
    // 标题栏在本控件本地坐标中的矩形。
    Rect headerRect() const;
    // 交给外观实现的输入快照。
    style::ExpanderView view() const;
    // 外观绘制在模板里的 Surface 子控件上；锚定变量变化时必须同时让它失效。
    anim::AnimatedValue<float> createAnimatedValue(float initial) override;

    std::string header_;
    Element content_;
    bool expanded_ = false;
    ExpanderExpandDirection expandDirection_ = ExpanderExpandDirection::Down;
    bool hovered_ = false;
    bool pressed_ = false;
    ExpandedHandler expandedChanged_;
    detail::VisualSlot<style::createExpanderVisual> visual_{visualHost()};
    std::unique_ptr<Impl> impl_;
    // 展开进度：0 收起、1 完全展开；驱动高度、裁剪与箭头旋转。
    anim::AnimatedValue<float> reveal_{0.0f};
    anim::AnimationHandle revealAnimation_;
    float headerExtent_ = 0.0f;
    float contentHeight_ = 0.0f;
};

} // namespace jewel
