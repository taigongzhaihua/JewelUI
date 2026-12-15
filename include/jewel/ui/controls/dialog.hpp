#pragma once

/// @file
/// @brief 对话框 `Dialog`：窗口内的模态卡片，带遮罩、标题、正文与动作按钮。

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
#include <jewel/ui/controls/dialog_action.hpp>
#include <jewel/ui/input.hpp>
#include <jewel/ui/property_key.hpp>

#include <cstddef>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace jewel {

/// @brief 对话框控件（设计 05 §7.1）：铺满窗口的遮罩 + 居中的卡片。
///
/// 外观——遮罩、卡片容器、阴影、标题与正文的排版、动作按钮——全归设计包
/// （`DialogVisual`），控件只持有标题、正文、动作列表与当前交互状态。
///
/// @par 模态
/// 对话框由 `Window::presentDialog()` 挂在窗口的最上层：它铺满整个客户区，命中测试因此
/// 落在它身上，底下的内容收不到指针；窗口把键盘焦点交给它，`Tab` 只在动作按钮之间
/// 循环，不会跑到下面的控件上。关闭之后窗口把焦点还给打开前的控件。
///
/// @par 交互
/// 点动作按钮、`Enter`/空格激活键盘高亮的动作、`Esc` 与点遮罩都经由 `close()` 结束
/// 对话框，并把结果（`DialogResult`）交给 `onClosed()`，只回调一次。`Esc` 与点遮罩的
/// 结果固定是 `DialogResult::Cancel`，可以用 `dismissOnEscape()` / `dismissOnScrim()`
/// 关掉。
///
/// @par 生命周期
/// 由 `Ref<T>` 持有；关闭回调在控件存活期间有效。
/// @par 线程安全
/// 仅限 UI 线程。
class JEWEL_API Dialog : public Control {
public:
    /// @brief 关闭回调类型：参数是对话框结束时的结果。
    using ClosedHandler = std::function<void(DialogResult)>;

    /// @brief "没有动作"的取值。
    static constexpr std::size_t kNoAction = style::DialogView::kNoAction;

    /// @brief 构造空对话框：没有标题、正文与动作，尚未结束。
    Dialog();

    /// @brief 在指定调度器上构造空对话框。
    /// @param[in] dispatcher 绑定到 UI 线程的调度器。
    explicit Dialog(Dispatcher& dispatcher);

    /// @brief 该类型的运行时标识。
    /// @return `Dialog` 的 `TypeId`。
    static TypeId typeTag() noexcept { return typeIdOf<Dialog>(); }

    /// @brief 实例的运行时类型标识。
    /// @return 恒为 `typeTag()`。
    TypeId typeId() const noexcept override { return typeTag(); }
    JEWEL_INSTANCE_FACTORY(Dialog)

    /// @brief 设置标题。
    /// @param[in] value 标题文字，UTF-8 编码；空字符串表示不画标题。
    /// @return 自身引用，便于链式调用。
    Dialog& title(std::string value);

    /// @brief 当前标题。
    /// @return 标题文字；未设置时为空。
    const std::string& title() const noexcept { return title_; }

    /// @brief 设置正文。
    /// @param[in] value 正文文字，UTF-8 编码；空字符串表示不画正文。
    /// @return 自身引用，便于链式调用。
    Dialog& message(std::string value);

    /// @brief 当前正文。
    /// @return 正文文字；未设置时为空。
    const std::string& message() const noexcept { return message_; }

    /// @brief 设置动作按钮。
    ///
    /// 顺序即从左到右的排列顺序；高亮与按下下标随之清空（旧下标可能已经指到别处）。
    /// @param[in] value 动作列表。
    /// @return 自身引用，便于链式调用。
    Dialog& actions(std::vector<DialogAction> value);

    /// @brief 当前动作按钮。
    /// @return 动作列表的引用。
    const std::vector<DialogAction>& actions() const noexcept { return actions_; }

    /// @brief 设置点击遮罩是否以 `DialogResult::Cancel` 关闭对话框。
    /// @param[in] value 为真时点遮罩关闭；默认关闭。
    /// @return 自身引用，便于链式调用。
    Dialog& dismissOnScrim(bool value);

    /// @brief 点击遮罩是否关闭对话框。
    /// @return 会关闭时为 `true`。
    bool dismissOnScrim() const noexcept { return dismissOnScrim_; }

    /// @brief 设置 `Esc` 是否以 `DialogResult::Cancel` 关闭对话框。
    /// @param[in] value 为真时 `Esc` 关闭；默认关闭。
    /// @return 自身引用，便于链式调用。
    Dialog& dismissOnEscape(bool value);

    /// @brief `Esc` 是否关闭对话框。
    /// @return 会关闭时为 `true`。
    bool dismissOnEscape() const noexcept { return dismissOnEscape_; }

    /// @brief 设置关闭回调。
    /// @param[in] handler 结束之后调用的处理器；传空函数清除回调。
    /// @return 自身引用，便于链式调用。
    Dialog& onClosed(ClosedHandler handler);

    /// @brief 结束对话框时的结果。
    /// @return 结果；尚未结束时为 `DialogResult::None`。
    DialogResult result() const noexcept { return result_; }

    /// @brief 对话框是否已经结束。
    /// @return 已经结束（关闭回调已调用或正在调用）时为 `true`。
    bool isClosed() const noexcept { return closed_; }

    /// @brief 结束对话框。
    ///
    /// 挂在窗口上时由窗口把它从对话框层摘下来、把焦点还给打开前的控件，再走本地结束；
    /// 不挂在窗口上时直接结束。关闭回调只调用一次，之后再调没有任何效果。
    /// @param[in] result 结束结果。
    void close(DialogResult result = DialogResult::None);

    /// @brief 当前键盘高亮的动作下标。
    /// @return 动作下标；没有高亮时为 `kNoAction`。
    std::size_t activeAction() const noexcept { return active_; }

    /// @brief 当前指针悬停的动作下标。
    /// @return 动作下标；没有悬停时为 `kNoAction`。
    std::size_t hoveredAction() const noexcept { return hovered_; }

private:
    void writeTitle(std::string value);
    void writeMessage(std::string value);
    void writeActions(std::vector<DialogAction> value);
    std::string titleValue() const { return title_; }
    std::string messageValue() const { return message_; }
    std::vector<DialogAction> actionsValue() const { return actions_; }

public:
    // 属性标识（设计 05 §3.4）。

    /// @brief 属性标识：标题文字。
    ///
    /// 写入该键会触发重新测量——标题参与卡片的宽度与高度。
    /// @param Title 名称实参 `"Dialog.Title"` 的末段，仅参与标识比较。
    /// @param Measure 失效实参，写入后触发重新测量。
    /// @return 以 `"Dialog.Title"` 为名的属性标识。
    static inline const PropertyKey<std::string> TitleKey =
        detail::makeProperty<std::string, Dialog, &Dialog::writeTitle, &Dialog::titleValue>(
            "Dialog.Title", Invalidation::Measure);

    /// @brief 属性标识：正文文字。
    ///
    /// 写入该键会触发重新测量——正文参与卡片的宽度与高度。
    /// @param Message 名称实参 `"Dialog.Message"` 的末段，仅参与标识比较。
    /// @param Measure 失效实参，写入后触发重新测量。
    /// @return 以 `"Dialog.Message"` 为名的属性标识。
    static inline const PropertyKey<std::string> MessageKey =
        detail::makeProperty<std::string, Dialog, &Dialog::writeMessage,
                             &Dialog::messageValue>("Dialog.Message", Invalidation::Measure);

    /// @brief 属性标识：动作按钮。
    ///
    /// 写入该键会触发重新测量——动作按钮参与卡片的宽度与高度。
    /// @param Actions 名称实参 `"Dialog.Actions"` 的末段，仅参与标识比较。
    /// @param Measure 失效实参，写入后触发重新测量。
    /// @return 以 `"Dialog.Actions"` 为名的属性标识。
    static inline const PropertyKey<std::vector<DialogAction>> ActionsKey =
        detail::makeProperty<std::vector<DialogAction>, Dialog, &Dialog::writeActions,
                             &Dialog::actionsValue>("Dialog.Actions", Invalidation::Measure);

protected:
    /// @brief 让外观实现给出卡片的期望尺寸。
    /// @param[in] availableSize 可用尺寸，单位 DIP。
    /// @return 期望尺寸，单位 DIP。
    Size measure(Size availableSize) override;

    /// @brief 绘制对话框：遮罩与卡片都由外观实现负责。
    /// @param[in,out] context 绘制上下文。
    void paint(PaintContext& context) override;

    /// @brief 指针：悬停换高亮，按下与抬起激活动作，点遮罩可关闭。
    /// @param[in,out] args 指针事件。
    void onPointerEvent(PointerEventArgs& args) override;

    /// @brief 键盘：`Tab` 在动作间循环，`Enter`/空格激活，`Esc` 取消。
    /// @param[in,out] args 按键事件。
    void onKeyEvent(KeyEventArgs& args) override;

    /// @brief 焦点变化时重画（键盘高亮只在持有焦点时显示）。
    /// @param[in,out] args 焦点事件。
    void onFocusChanged(FocusEventArgs& args) override;

    /// @brief 收集本类声明的属性（设计 05 §3.4）。
    /// @param[out] properties 追加属性的列表。
    void collectProperties(std::vector<PropertyEntry>& properties) const override;

    /// @brief 声明式命令：对话框关闭时执行。
    /// @param[in] command 命令。
    void applyCommand(const Command& command) override;

    /// @brief 把关闭回调带进元素载荷。
    /// @return 载荷；每次调用新建一份。
    std::shared_ptr<const detail::ElementPayload> snapshotPayload() const override;

    /// @brief 从元素载荷恢复关闭回调。
    /// @param[in] payload 载荷。
    void applyElement(const detail::ElementPayload& payload) override;

private:
    // 交给外观实现的输入快照；每次需要时按当前状态现做。
    style::DialogView view() const;
    // 指针位置命中的动作下标（不在任何动作上时为 `kNoAction`）。
    std::size_t actionAt(Point point) const;
    // 指针位置是否落在卡片外面（遮罩上）。
    bool onScrim(Point point) const;
    // 更新悬停下标：变了才通知外观并重画。
    void setHovered(std::size_t index);
    // 把当前状态交给外观实现（过渡由它按差异起）。
    void syncVisual();
    // 激活第 `index` 个动作：可用才以它的结果结束对话框。
    void activate(std::size_t index);
    // 把键盘高亮挪到下一个/上一个可用动作，到头回绕。
    void moveActive(int step);
    // 本地结束：记下结果并回调一次。
    void complete(DialogResult result);

    std::string title_;
    std::string message_;
    std::vector<DialogAction> actions_;
    std::size_t hovered_ = kNoAction;
    std::size_t pressed_ = kNoAction;
    std::size_t active_ = kNoAction;
    bool pressedScrim_ = false;
    bool dismissOnScrim_ = true;
    bool dismissOnEscape_ = true;
    DialogResult result_ = DialogResult::None;
    bool closed_ = false;
    ClosedHandler closedHandler_;
    // 外观实现（绘制、度量、动画）由当前设计语言包提供，编译期选定；控件只转发状态。
    std::unique_ptr<style::DialogVisual> visual_ = style::createDialogVisual(visualHost());
};

} // namespace jewel
