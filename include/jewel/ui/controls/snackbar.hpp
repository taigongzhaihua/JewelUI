#pragma once

/// @file
/// @brief 消息条 `Snackbar`：窗口底部的简短消息，可带动作按钮与关闭按钮。

// MSVC 未启用 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/style/control_visual.hpp>
#include <jewel/ui/command.hpp>
#include <jewel/ui/control.hpp>
#include <jewel/ui/controls/snackbar_result.hpp>
#include <jewel/ui/input.hpp>
#include <jewel/ui/property_descriptor.hpp>

#include <chrono>
#include <cstddef>
#include <functional>
#include <memory>
#include <string>

namespace jewel {

/// @brief 消息条控件（设计 05 §7.1）：贴在窗口底部的短暂提示。
///
/// 外观——容器、阴影、消息文字、动作按钮与关闭按钮——全归设计包
/// （`SnackbarVisual`），控件只持有文字、动作标签、关闭按钮开关与定时收起状态。
///
/// @par 宿主
/// 作为整窗浮层由 `Window::showSnackbar()` 挂到窗口最上层：它不抢焦点、不遮罩内容，
/// 只有容器本体吃指针；消息按 `duration()` 自动收起（0 表示一直保留）。也可以作为
/// 普通控件放进布局，由宿主决定位置与收起时机。
///
/// @par 交互
/// 动作按钮与关闭按钮共用一套指针/键盘语义：悬停/按下高亮、按下抬起同一目标才算点击；
/// 动作按钮可用时激活会以 `SnackbarResult::Action` 结束，关闭按钮与 `Esc` 以
/// `SnackbarResult::Dismissed` 结束；宿主窗口超时、替换与关闭分别以 `TimedOut`、`Replaced`、
/// `Cancelled` 结束。结束回调只调用一次。
///
/// @par 生命周期
/// 由 `Ref<T>` 持有；关闭回调在控件存活期间有效。
/// @par 线程安全
/// 仅限 UI 线程。
class JEWEL_API Snackbar : public Control {
public:
    /// @brief 关闭回调类型：参数是结束时的结果。
    using ClosedHandler = std::function<void(SnackbarResult)>;

    /// @brief "没有目标"的取值。
    static constexpr std::size_t kNoAction = style::SnackbarView::kNoAction;

    /// @brief 构造空消息条。
    Snackbar();

    /// @brief 以消息文字构造消息条。
    /// @param[in] text 消息文字，UTF-8 编码。
    explicit Snackbar(std::string text);

    /// @brief 在指定调度器上构造空消息条。
    /// @param[in] dispatcher 绑定到 UI 线程的调度器。
    explicit Snackbar(Dispatcher& dispatcher);

    /// @brief 该类型的运行时标识。
    /// @return `Snackbar` 的 `TypeId`。
    static TypeId typeTag() noexcept { return typeIdOf<Snackbar>(); }

    /// @brief 实例的运行时类型标识。
    /// @return 恒为 `typeTag()`。
    TypeId typeId() const noexcept override { return typeTag(); }
    JEWEL_INSTANCE_FACTORY(Snackbar)

    /// @brief 设置消息文字。
    /// @param[in] value 消息文字，UTF-8 编码；空字符串表示不画消息。
    /// @return 自身引用，便于链式调用。
    Snackbar& text(std::string value);

    /// @brief 当前消息文字。
    /// @return 消息文字的引用；未设置时为空。
    const std::string& text() const noexcept { return text_; }

    /// @brief 设置动作按钮文字。
    /// @param[in] value 动作按钮文字，UTF-8 编码；空字符串表示没有动作按钮。
    /// @return 自身引用，便于链式调用。
    Snackbar& action(std::string value);

    /// @brief 当前动作按钮文字。
    /// @return 动作文字的引用；没有动作时为空。
    const std::string& action() const noexcept { return action_; }

    /// @brief 设置是否显示关闭图标按钮。
    /// @param[in] value 为真时在右端显示关闭按钮；默认不显示。
    /// @return 自身引用，便于链式调用。
    Snackbar& closeIcon(bool value);

    /// @brief 是否显示关闭图标按钮。
    /// @return 显示时为 `true`。
    bool closeIcon() const noexcept { return closeIcon_; }

    /// @brief 设置自动收起时长。
    ///
    /// 时长从宿主展示它的那一刻起算；`std::chrono::milliseconds::zero()` 表示不自动
    /// 收起，必须由动作按钮、关闭按钮、`Esc` 或 `close()` 结束。负值按 0 处理。
    /// @param[in] value 自动收起时长。
    /// @return 自身引用，便于链式调用。
    Snackbar& duration(std::chrono::milliseconds value);

    /// @brief 当前自动收起时长。
    /// @return 自动收起时长；0 表示一直保留。
    std::chrono::milliseconds duration() const noexcept { return duration_; }

    /// @brief 设置 `Esc` 是否以 `SnackbarResult::Dismissed` 结束消息条。
    /// @param[in] value 为真时 `Esc` 关闭；默认关闭。
    /// @return 自身引用，便于链式调用。
    Snackbar& dismissOnEscape(bool value);

    /// @brief `Esc` 是否关闭消息条。
    /// @return 会关闭时为 `true`。
    bool dismissOnEscape() const noexcept { return dismissOnEscape_; }

    /// @brief 设置关闭回调。
    /// @param[in] handler 结束之后调用的处理器；传空函数清除回调。
    /// @return 自身引用，便于链式调用。
    Snackbar& onClosed(ClosedHandler handler);

    /// @brief 结束时的结果。
    /// @return 结果；尚未结束时为 `SnackbarResult::None`。
    SnackbarResult result() const noexcept { return result_; }

    /// @brief 消息条是否已经结束。
    /// @return 已经结束（关闭回调已调用或正在调用）时为 `true`。
    bool isClosed() const noexcept { return closed_; }

    /// @brief 是否正在播放收起过渡。
    /// @return 正在收起时为 `true`。
    bool isClosing() const noexcept { return closing_; }

    /// @brief 结束消息条。
    ///
    /// 挂在窗口上时由窗口播放收起过渡、摘除并回调；不挂在窗口上时直接结束。关闭回调
    /// 只调用一次，之后再调没有任何效果。
    /// @param[in] result 结束结果。
    void close(SnackbarResult result = SnackbarResult::Dismissed);

    /// @brief 当前键盘高亮的目标下标。
    /// @return `SnackbarView::kAction` / `kClose`；没有高亮时为 `kNoAction`。
    std::size_t activeTarget() const noexcept { return active_; }

    /// @brief 当前指针悬停的目标下标。
    /// @return `SnackbarView::kAction` / `kClose`；没有悬停时为 `kNoAction`。
    std::size_t hoveredTarget() const noexcept { return hovered_; }

private:
    void initialize();
    std::string textValue() const { return text_; }
    std::string actionValue() const { return action_; }
    bool closeIconValue() const { return closeIcon_; }
    std::chrono::milliseconds durationValue() const { return duration_; }
    void writeText(std::string value);
    void writeAction(std::string value);
    void writeCloseIcon(bool value);
    void writeDuration(std::chrono::milliseconds value);

public:
    // 属性标识（设计 05 §3.4）。

    /// @brief 属性标识：消息文字。
    ///
    /// 写入该键会触发重新测量——消息参与容器的宽高。
    /// @param Text 名称实参 `"Snackbar.Text"` 的末段，仅参与标识比较。
    /// @param Measure 失效实参，写入后触发重新测量。
    /// @return 以 `"Snackbar.Text"` 为名的属性标识。
    static inline const PropertyDescriptor<std::string> TextProperty =
        detail::makeProperty<std::string, Snackbar, &Snackbar::writeText,
                             &Snackbar::textValue>("Snackbar.Text", Invalidation::Measure);

    /// @brief 属性标识：动作按钮文字。
    ///
    /// 写入该键会触发重新测量——动作按钮参与容器的宽高。
    /// @param Action 名称实参 `"Snackbar.Action"` 的末段，仅参与标识比较。
    /// @param Measure 失效实参，写入后触发重新测量。
    /// @return 以 `"Snackbar.Action"` 为名的属性标识。
    static inline const PropertyDescriptor<std::string> ActionProperty =
        detail::makeProperty<std::string, Snackbar, &Snackbar::writeAction,
                             &Snackbar::actionValue>("Snackbar.Action", Invalidation::Measure);

    /// @brief 属性标识：是否显示关闭图标按钮。
    ///
    /// 写入该键会触发重新测量——关闭按钮参与容器的宽高。
    /// @param CloseIcon 名称实参 `"Snackbar.CloseIcon"` 的末段，仅参与标识比较。
    /// @param Measure 失效实参，写入后触发重新测量。
    /// @return 以 `"Snackbar.CloseIcon"` 为名的属性标识。
    static inline const PropertyDescriptor<bool> CloseIconProperty =
        detail::makeProperty<bool, Snackbar, &Snackbar::writeCloseIcon,
                             &Snackbar::closeIconValue>("Snackbar.CloseIcon",
                                                        Invalidation::Measure);

    /// @brief 属性标识：自动收起时长。
    ///
    /// 时长由宿主窗口读取，不影响控件自身的绘制与尺寸。
    /// @param Duration 名称实参 `"Snackbar.Duration"` 的末段，仅参与标识比较。
    /// @param None 失效实参，写入后不触发视觉失效。
    /// @return 以 `"Snackbar.Duration"` 为名的属性标识。
    static inline const PropertyDescriptor<std::chrono::milliseconds> DurationProperty =
        detail::makeProperty<std::chrono::milliseconds, Snackbar, &Snackbar::writeDuration,
                             &Snackbar::durationValue>("Snackbar.Duration", Invalidation::None);

protected:
    /// @brief 让外观实现给出容器的期望尺寸。
    /// @param[in] availableSize 可用尺寸，单位 DIP。
    /// @return 期望尺寸，单位 DIP。
    Size measure(Size availableSize) override;

    /// @brief 绘制消息条：容器、阴影、文字与按钮都由外观实现负责。
    /// @param[in,out] context 绘制上下文。
    void paint(PaintContext& context) override;

    /// @brief 命中几何：只有容器本体吃指针，容器外的点击落到底下内容。
    /// @return 容器轮廓形状。
    Shape surfaceGeometry() const override;

    /// @brief 指针：悬停换高亮，按下与抬起激活目标。
    /// @param[in,out] args 指针事件。
    void onPointerEvent(PointerEventArgs& args) override;

    /// @brief 键盘：方向键切换目标，`Enter`/空格激活，`Esc` 关闭。
    /// @param[in,out] args 按键事件。
    void onKeyEvent(KeyEventArgs& args) override;

    /// @brief 焦点变化时重画（键盘高亮只在持有焦点时显示）。
    /// @param[in,out] args 焦点事件。
    void onFocusChanged(FocusEventArgs& args) override;

    /// @brief 收集本类声明的属性（设计 05 §3.4）。
    /// @param[out] properties 追加属性的列表。
    void collectProperties(std::vector<PropertyEntry>& properties) const override;

    /// @brief 声明式命令：消息条结束时执行。
    /// @param[in] command 命令。
    void applyCommand(const Command& command) override;

    /// @brief 把关闭回调带进元素载荷。
    /// @return 载荷；每次调用新建一份。
    std::shared_ptr<const detail::ElementPayload> snapshotPayload() const override;

    /// @brief 从元素载荷恢复关闭回调。
    /// @param[in] payload 载荷。
    void applyElement(const detail::ElementPayload& payload) override;

private:
    friend class Window;
    friend class SnackbarService;

    // 出现进度：服务据此把驻留计时放在出现过渡完成之后才开始。
    float revealProgress() const noexcept { return reveal_.get(); }

    // 交给外观实现的输入快照；每次需要时按当前状态现做。
    style::SnackbarView view() const;
    // 指针位置命中的目标下标（不在任何目标上时为 `kNoAction`）。
    std::size_t targetAt(Point point) const;
    // 更新悬停目标：变了才通知外观并重画。
    void setHovered(std::size_t target);
    // 把当前状态交给外观实现（过渡由它按差异起）。
    void syncVisual();
    // 激活第 `target` 个目标。
    void activate(std::size_t target);
    // 把键盘高亮挪到下一个/上一个可用目标，到头回绕。
    void moveActive(int step);
    // 本地结束：记下结果并回调一次。
    void complete(SnackbarResult result);
    // 外观过渡：宿主展示时从 0 走到 1（`withAnimation` 为假时直接落值）。
    void beginShow(bool withAnimation);
    // 外观过渡：宿主收起时从 1 走到 0，归零后完成并通知宿主摘除。
    void beginClose(SnackbarResult result);
    // 收起过渡归零后的收尾（由锚定变量回调触发）。
    void finishClosing();

    std::string text_;
    std::string action_;
    bool closeIcon_ = false;
    std::chrono::milliseconds duration_{4000};
    bool dismissOnEscape_ = true;
    std::size_t hovered_ = kNoAction;
    std::size_t pressed_ = kNoAction;
    std::size_t active_ = kNoAction;
    SnackbarResult result_ = SnackbarResult::None;
    SnackbarResult pendingResult_ = SnackbarResult::None;
    bool closing_ = false;
    bool closed_ = false;
    ClosedHandler closedHandler_;
    // 出现进度：宿主展示时 0→1，收起时 1→0；绘制与命中都读它。
    anim::AnimatedValue<float> reveal_ = animatedValue(1.0f);
    // 外观实现（绘制、度量、动画）由当前设计语言包提供，编译期选定；控件只转发状态。
    detail::VisualSlot<style::createSnackbarVisual> visual_{visualHost()};
};

} // namespace jewel
