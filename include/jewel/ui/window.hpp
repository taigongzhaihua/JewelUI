#pragma once

/// @file
/// @brief 原生窗口与呈现，以及作为控件树根参与布局的 `Window`。

// MSVC 未启用 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/animation/scheduler.hpp>
#include <jewel/core/task.hpp>
#include <jewel/ui/content_control.hpp>
#include <jewel/ui/controls/dialog_action.hpp>
#include <jewel/ui/controls/snackbar_result.hpp>
#include <jewel/ui/element.hpp>
#include <jewel/ui/window_options.hpp>

#include <any>
#include <chrono>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

namespace jewel {

/// @brief 前向声明应用类型。
class Application;

/// @brief 前向声明对话框控件；窗口内对话框用 `Ref<Dialog>` 交给窗口持有。
class Dialog;

/// @brief 前向声明消息条控件；窗口内消息条用 `Ref<Snackbar>` 交给窗口持有。
class Snackbar;

/// @brief 前向声明消息条服务；服务接管窗口的消息条队列。
class SnackbarService;

/// @brief 前向声明提示条配置；窗口的展示接口只按引用接收。
struct TooltipOptions;

/// @brief 前向声明控件类型；提示条挂在锚点控件上。
class Widget;

/// @brief 前向声明内部访问入口；提示条服务经它调用窗口的展示与叫醒方法。
namespace detail {
/// @brief 提示条服务与窗口之间的内部友元访问入口。
class TooltipAccess;
/// @brief 调度器任务执行后为脏窗口补帧的内部入口。
void presentDirtyWindows();
} // namespace detail

/// @brief 窗口当前状态（普通、最小化或最大化）。
enum class WindowState : std::uint8_t {
    Normal,    ///< 普通状态：既未最小化也未最大化。
    Minimized, ///< 已最小化到任务栏。
    Maximized  ///< 已最大化。
};

/// @brief 模态对话框窗口的结果（设计 05 §12.1）。
///
/// `Window::showDialogAsync()` 返回的 `Task<DialogOutcome>` 以它收尾：`result` 是窗口
/// 关闭时给出的结果，`data` 留给调用方约定的业务数据。
struct DialogOutcome {
    DialogResult result = DialogResult::None; ///< 对话框给出的结果。
    std::any data;                            ///< 可选的业务数据；框架不解释它。
};

/// @brief 原生窗口加呈现，同时是控件树中的一个控件。
///
/// `Window` 是自身控件树的根：它是 `ContentControl`，因此拥有视觉属性、参与布局与
/// 命中测试，并在显示后把内容（元素或现成控件）承载为唯一子节点。构造只记录配置；
/// `show()` 才创建原生窗口、表面与交换链，挂载内容并开始呈现。
///
/// `isVisible()` 报告原生窗口是否可见；控件层的可见性由继承来的
/// `Widget::visibility()`（`Visible`/`Hidden`/`Collapsed`）控制，它只影响窗口内容。
///
/// @par 生命周期
/// 由 `Ref<Window>` 或调用方持有。关闭后无法再次显示；在消息派发期间关闭时，
/// 原生资源延后到本次派发返回后释放。
/// @par 线程安全
/// 仅限 UI 线程。
class JEWEL_API Window : public ContentControl {
public:
    /// @brief 记录窗口配置。
    ///
    /// 需要调用线程上存在调度器，因此必须在 `Application::run()` 内构造
    /// （通常是 `onStart()`）。
    /// @param[in] options 窗口配置。
    explicit Window(WindowOptions options = {});

    /// @brief 以显式调度器记录窗口配置，供自建 UI 循环的宿主使用。
    /// @param[in] options 窗口配置。
    /// @param[in] dispatcher 承载窗口的调度器。
    Window(WindowOptions options, Dispatcher& dispatcher);

    /// @brief 销毁窗口并释放原生资源。
    ~Window() override;

    /// @brief 禁止复制：窗口独占原生与 GPU 资源。
    Window(const Window&) = delete;

    /// @brief 禁止复制赋值：窗口独占原生与 GPU 资源。
    Window& operator=(const Window&) = delete;

    /// @brief 创建并呈现窗口。
    ///
    /// 以配置的尺寸打开；对已可见的窗口再次调用只是重新显示。
    /// @return 自身引用，便于链式调用。
    /// @throws jewel::Error 窗口已关闭、应用未运行或平台、渲染器创建资源失败时。
    Window& show();

    /// @brief 创建原生窗口、挂载内容并铺好第一帧，但先不显示。
    ///
    /// 浮层靠它在"上屏之前"知道内容有多大（`WindowOptions::sizeToContent`）、把窗口摆到
    /// 锚点旁边，再由 `show()` 只负责让它出现。因此不会先闪一下在错误的位置上。
    /// 已经准备好的窗口再次调用无操作。
    /// @return 自身引用，便于链式调用。
    /// @throws jewel::Error 窗口已关闭、应用未运行或平台、渲染器创建资源失败时。
    Window& prepare();

    /// @brief 以模态方式显示这个窗口作为对话框（设计 05 §12.1）。
    ///
    /// 这个窗口照常显示，同时把它交给模态对话语义：`owner`（空则使用当前活动窗口）
    /// 被禁用输入（`EnableWindow`），这个窗口成为它的拥有窗口——待在它上面、随它最小化、
    /// 不进任务栏。等待期间 UI 线程不阻塞，其他窗口照常运行；只有所有者被挡住。
    ///
    /// 返回的 `Task<DialogOutcome>` 在对话框结束时完成：`close(result)`、用户关掉这个
    /// 窗口（`Esc` 或标题栏关闭都算 `DialogResult::Cancel`）、所有者被关闭（同样是
    /// `Cancel`）都会完成它。完成时所有者恢复启用。
    ///
    /// @param[in] owner 模态的所有者窗口；空表示当前活动窗口（没有活动窗口时不模态）。
    /// @return 等待结束的协程任务；必须比它的每个挂起点活得更久。
    /// @throws jewel::Error 这个窗口已经关闭，或已经以 `showDialogAsync()` 打开时。
    Task<DialogOutcome> showDialogAsync(const Window* owner = nullptr);

    /// @brief 隐藏窗口，但保留原生窗口与 GPU 资源。
    void hide();

    /// @brief 销毁原生窗口及其 GPU 资源。
    ///
    /// 已关闭的窗口无法再次显示。这个窗口正以 `showDialogAsync()` 打开时，未决的
    /// 对话框任务以 `result` 完成并恢复所有者的输入。
    /// @param[in] result 对话框结果；普通窗口关闭时无意义。
    void close(DialogResult result = DialogResult::None);

    /// @brief 原生窗口是否在屏幕上。
    /// @return 已显示且未关闭时为 `true`。
    bool isVisible() const;

    /// @brief 窗口是否已关闭。
    /// @return 进入关闭状态时为 `true`，不保证原生资源已全部释放。
    bool isClosed() const;

    /// @brief 窗口是否为活动窗口。
    /// @return 拥有输入焦点时为 `true`。
    bool isActive() const;

    /// @brief 这个窗口是不是别的窗口的浮层。
    ///
    /// 浮层指 `WindowOptions::owner` 非空的窗口（菜单、提示条、对话框）。它的内容因此知道
    /// 自己"活下去的理由"只是那一小会儿：菜单选完一项就该连窗口一起消失，而同样一份菜单
    /// 挂在普通窗口里时不能这么干。
    /// @return 归属窗口非空时为 `true`。
    bool isOverlay() const noexcept;

    /// @brief 打开某个控件上挂着的点击浮层。
    ///
    /// 默认手势（控件被激活）走的就是这条；加速器一类可以自己调。同一个控件连续调用两次
    /// 是开-关-开。浮层不抢激活（宿主窗口的标题栏与用户手里的焦点都不动），键盘由本窗口
    /// 转交给它：菜单开着的时候方向键、`Enter`、`Esc` 与首字跳行都归菜单，底下的控件
    /// 这一段时间收不到键盘。
    /// @param host 宿主控件，必须有 `flyout()` 内容。
    void showFlyout(Widget& host);

    /// @brief 打开某个控件上挂着的上下文菜单，锚点是控件右下角。
    /// @param host 宿主控件，必须有 `contextMenu()` 内容。
    void showContextMenu(Widget& host);

    /// @brief 收起这个窗口打开的浮层（点击菜单与右键菜单共用一个）。
    void hideFlyout();

    /// @brief 在这个窗口上打开某个控件里的一级子菜单。
    ///
    /// 子菜单是**当前窗口**的浮层，因此菜单浮层里再开子菜单就形成一条链：这些浮层都不
    /// 抢激活，父菜单不会因为"焦点被自己的子菜单拿走"而消失，整条链会随根浮层一起收起。
    /// 锚点通常是一行菜单项，浮层摆在它的右侧。
    /// @param host 子菜单的宿主控件（通常是那个 `Menu`）。
    /// @param content 子菜单内容。
    /// @param anchor 锚点矩形，本窗口客户区坐标，单位 DIP。
    void showSubmenu(Widget& host, const Ref<Widget>& content, Rect anchor);

    /// @brief 收起这个窗口打开的子菜单，但不动这个窗口自己。
    void hideSubmenu();

    /// @brief 这个窗口开着的下一级菜单是否还在屏幕上。
    ///
    /// 子菜单可以自己消失（`Esc` 关掉当前这一级），宿主因此需要问一句"还开着吗"，而不是
    /// 假定自己上次打开的那一级仍在屏幕上。
    /// @return 子菜单显示中时为 `true`。
    bool isSubmenuOpen() const noexcept;

    /// @brief 在窗口内打开模态对话框（窗口内 overlay）。
    ///
    /// 对话框挂在窗口的最上层、铺满整个客户区：遮罩挡住了指针，底下的内容点不到；
    /// 键盘焦点交给对话框，`Tab` 只在它的动作按钮之间循环。关闭（`closeDialog()`、
    /// 对话框自己的 `close()`、`Esc` 或点遮罩）之后焦点还给打开前的控件。已经有一个
    /// 对话框开着时，旧对话框以 `DialogResult::None` 结束并被替换。窗口尚未显示时也能
    /// 调用，对话框随窗口一起出现。
    /// @param[in] dialog 对话框控件；空引用无操作。
    /// @throws jewel::Error 向已关闭的窗口传入非空对话框时。
    void presentDialog(Ref<Dialog> dialog);

    /// @brief 关闭当前打开的对话框，把焦点还给打开前的控件。
    ///
    /// 对话框以 `result` 结束并收到关闭回调（只回调一次）。没有对话框开着时无操作。
    /// @param[in] result 结束结果；默认是 `DialogResult::None`。
    void closeDialog(DialogResult result = DialogResult::None);

    /// @brief 这个窗口是否开着对话框。
    /// @return 有对话框打开时为 `true`。
    bool isDialogOpen() const noexcept;

    /// @brief 当前打开的对话框。
    /// @return 对话框控件；没有打开时为空，不持有所有权。
    Dialog* currentDialog() const noexcept;

    /// @brief 在窗口内显示一条消息条（非模态浮层）。
    ///
    /// 消息条挂在窗口最上层、位于对话框之下：只有容器本体吃指针，不遮罩内容也不抢
    /// 焦点；宿主窗口按它的 `duration()` 自动收起（0 表示一直保留，超时以
    /// `SnackbarResult::TimedOut` 结束）。已经有一条消息条时，旧的以
    /// `SnackbarResult::Replaced` 结束并被替换。窗口尚未显示时也能调用，消息条随窗口
    /// 一起出现。需要排队、存留策略与结果通知时优先用 `SnackbarService`
    /// （`Application::snackbarService()`），这条接口仍是底层逃生口。
    /// @param[in] snackbar 消息条控件；空引用无操作。
    /// @throws jewel::Error 向已关闭的窗口传入非空消息条时。
    void showSnackbar(Ref<Snackbar> snackbar);

    /// @brief 收起当前消息条。
    ///
    /// 消息条播放收起过渡后从窗口摘除，并以 `result` 结束、调用关闭回调（只回调一次）。
    /// 没有消息条时无操作。
    /// @param[in] result 结束结果；默认是 `SnackbarResult::Dismissed`。
    void dismissSnackbar(SnackbarResult result = SnackbarResult::Dismissed);

    /// @brief 这个窗口是否显示着消息条。
    ///
    /// 由 `SnackbarService` 管理的消息条同样经由这一层展示，因此这里同时反映它。
    /// @return 有消息条且尚未开始收起时为 `true`。
    bool isSnackbarOpen() const noexcept;

    /// @brief 当前挂着的消息条（可能正在播放收起过渡）。
    /// @return 消息条控件；没有时为空，不持有所有权。
    Snackbar* currentSnackbar() const noexcept;

    /// @brief 构造时记录的配置。
    ///
    /// 只读：模式、归属窗口、显示时是否激活这些只有原生窗口创建那一刻才用得上，
    /// 运行期改动会与既有原生窗口冲突。
    /// @return 配置的引用；窗口存活期间有效。
    const WindowOptions& options() const noexcept;

    /// @brief 设置窗口标题。
    ///
    /// 走 `TitleProperty`，因此可以从元素取值、绑定或观察；窗口尚未显示时只记录，`show()`
    /// 时应用。
    /// @param[in] value 新标题。
    /// @return 自身引用，便于链式调用。
    Window& title(std::string value);

    /// @brief 当前窗口标题。
    /// @return 标题的引用。
    const std::string& title() const;

    /// @brief 调整客户区尺寸。
    ///
    /// 走 `ClientSizeProperty`，因此可以绑定；窗口已显示时同步调用平台并重新布局。
    /// @param[in] width 客户区宽度，单位 DIP。
    /// @param[in] height 客户区高度，单位 DIP。
    /// @return 自身引用，便于链式调用。
    Window& resize(float width, float height);

    /// @brief 客户区宽度。
    /// @return 宽度，单位 DIP。
    float width() const;

    /// @brief 客户区高度。
    /// @return 高度，单位 DIP。
    float height() const;

    /// @brief 把客户区左上角移到屏幕上的位置。
    ///
    /// 越界会被夹紧到落点所在显示器的工作区内，因此调用方不必自己处理多显示器与任务栏。
    /// 窗口尚未创建时只记录，`show()`/`prepare()` 时应用。
    /// @param[in] value 屏幕坐标，单位 DIP。
    /// @return 自身引用，便于链式调用。
    Window& position(Point value);

    /// @brief 客户区左上角的屏幕位置。
    /// @return 屏幕坐标，单位 DIP；窗口尚未创建时返回配置值或原点。
    Point position() const;

    /// @brief 窗口所在显示器的工作区。
    ///
    /// 浮层摆放用它判断"摆哪儿不会跑到屏幕外面"。
    /// @return 工作区矩形，屏幕坐标，单位 DIP；没有原生窗口时返回空矩形。
    Rect workArea() const;

    /// @brief 开始拖动窗口
    ///
    /// 自绘标题栏在指针按下时调用它，行为与拖动系统标题栏一致（相当于 WPF 的
    /// `Window.DragMove()`）：窗口跟随指针直到按键松开，缩放与吸附也照常生效。
    /// 无边框窗口因此不需要自己换算位移。
    ///
    /// 只应在指针按下之后、窗口显示期间调用；指针没有按下时调用没有任何效果。
    void drag();

    /// @brief 最小化窗口。
    ///
    /// 窗口尚未显示时只记录状态，显示时应用。已经关闭时无操作。
    void minimize();

    /// @brief 最大化窗口。
    ///
    /// 窗口尚未显示时只记录状态，显示时应用。已经关闭时无操作。
    void maximize();

    /// @brief 还原窗口。
    ///
    /// 从最小化或最大化恢复到普通状态；窗口尚未显示时只记录状态。已经关闭时无操作。
    void restore();

    /// @brief 在最大化与还原之间切换。
    ///
    /// 普通或最小化状态调用会最大化；已经最大化时还原。自绘标题栏的双击与最大化
    /// 按钮走这条路径。
    void toggleMaximize();

    /// @brief 当前窗口状态。
    /// @return 窗口状态；尚未显示时返回最近一次记录的状态。
    WindowState state() const noexcept;

    /// @brief 窗口是否已最大化。
    /// @return 最大化时为 `true`。
    bool isMaximized() const noexcept;

    /// @brief 窗口是否已最小化。
    /// @return 最小化时为 `true`。
    bool isMinimized() const noexcept;

    /// @brief 在屏幕位置弹出窗口的系统菜单。
    ///
    /// 自绘标题栏右键标题区时调用：还原、移动、大小、最小化、最大化、关闭等条目
    /// 由系统提供并执行。窗口尚未创建或已关闭时无操作。
    /// @param[in] screenPosition 屏幕坐标，单位 DIP。
    void showSystemMenu(Point screenPosition);

    /// @brief 是否存在尚未完成的布局
    ///
    /// 窗口尺寸变化、内容挂载都会把布局标记为待做，帧循环随后补上。它既是诊断信息
    /// （骨架屏、压测脚本），也是异步布局管线的入口条件（布局完成前后端只重放上一帧）。
    /// @return 有待做的布局时为 `true`。
    bool layoutPending() const;

    /// @brief 当前系统支持哪些窗口外观能力
    ///
    /// 圆角、系统背景材质、边框颜色与深色标题栏都依赖系统版本；不支持的设置在
    /// 设置时被忽略，调用方可以先用它判断再决定 UI 上是否露出对应选项。
    /// @return 能力集合；窗口尚未显示时按当前系统探测（与具体窗口无关）。
    WindowCapabilities capabilities() const;

    /// @brief 设置窗口圆角偏好
    /// @param[in] preference 圆角偏好；系统不支持时忽略。
    void setCornerPreference(WindowCornerPreference preference);

    /// @brief 设置系统背景材质
    ///
    /// 材质由系统画在客户区下方，窗口内容需要透明才能看到它（`Window` 默认会画主题
    /// 表面色，用材质时应当把窗口自身的背景设为透明）。
    /// @param[in] backdrop 背景材质；系统不支持时忽略。
    void setBackdrop(WindowBackdrop backdrop);

    /// @brief 设置系统边框颜色
    ///
    /// 这是 DWM 画的窗口外框，与控件自己的 `Control::borderBrush()` 是两回事。
    /// @param[in] color 颜色；空表示恢复系统默认。
    void setBorderColor(std::optional<Color> color);

    /// @brief 设置系统标题栏是否用深色
    /// @param[in] dark 是否为深色；无边框窗口没有标题栏，因此没有效果。
    void setDarkTitleBar(bool dark);

    /// @brief 窗口的类型标识。
    /// @return `Window` 的类型标识。
    TypeId typeId() const noexcept override;

    /// @brief 本窗口的动画调度器。
    ///
    /// 窗口是控件树的根，因此也是整棵树唯一的动画时钟：每产出一帧就把真实时间差交给它
    /// 推进一次。控件通过 `Widget::animationScheduler()` 沿父链拿到它，不需要自己持有时钟。
    /// @return 调度器；窗口存活期间始终有效。
    anim::AnimationScheduler* animationScheduler() override;

    /// @brief 把输入法候选窗的锚点（客户区坐标，DIP）交给平台窗口。
    ///
    /// 控件通过 `Widget::reportImeCaret()` 沿父链把光标矩形送到这里；窗口再换算成
    /// 屏幕像素告诉系统。
    /// @param[in] rect 客户区坐标系中的光标矩形；空表示没有光标。
    void reportImeCaret(Rect rect) override;

private:
    friend class Snackbar;
    friend class SnackbarService;
    friend class detail::TooltipAccess;
    friend void detail::presentDirtyWindows();

    // 消息条收起过渡归零后由控件回调：把已经结束的消息条从窗口摘除。
    // `snackbar` 必须正是当前挂着的那一条；其它指针无操作。
    void detachSnackbarNow(Snackbar* snackbar);

    // 消息条服务的内部接线：绑定/解绑、帧循环里的存留计时推进与延时叫醒。
    void bindSnackbarService(SnackbarService* service);
    void tickSnackbarService();
    void closeSnackbarService();
    void requestSnackbarFrame(std::chrono::milliseconds delay);
    std::optional<std::chrono::milliseconds> snackbarWakeDelay() const;

    // 提示条服务的内部接线：展示/收起提示条浮层，并把下一个计时截止并入叫醒。
    void showTooltipPresentation(const Widget& anchor, const TooltipOptions& options);
    void hideTooltipPresentation();
    void scheduleTooltipWake();

    // 键依赖的原始写入/读取函数。`Impl` 只在这里完整，因此只能在此声明。
    void writeTitle(std::string value);
    void writeClientSize(Size value);
    std::string titleValue() const;
    Size clientSizeValue() const;

public:
    // 窗口自身的属性（设计 05 §12.1）：视觉与控件属性继承自 `ContentControl`，这里只
    // 补宿主状态。`show`/`hide`/`close` 会失败或改变生命周期，因此留作方法而不是属性。

    /// @brief 属性标识：窗口标题。
    ///
    /// 只写原生标题栏，不参与布局与绘制，所以失效通道是 `Invalidation::None`。
    /// @param Title 名称实参 `"Window.Title"` 的末段，仅参与标识比较。
    /// @param None 失效实参，写入不影响布局与绘制。
    /// @return 以 `"Window.Title"` 为名的属性标识。
    static inline const PropertyDescriptor<std::string> TitleProperty =
        detail::makeProperty<std::string, Window, &Window::writeTitle, &Window::titleValue>(
            "Window.Title", Invalidation::None);

    /// @brief 属性标识：客户区尺寸。
    ///
    /// 写入是"请求"：窗口已显示时会调用平台并重新布局。平台按最小尺寸或 DPI 取整
    /// 调整后的真实尺寸会写回这个属性，因此观察者与双向绑定拿到的是实际值。
    /// @param ClientSize 名称实参 `"Window.ClientSize"` 的末段，仅参与标识比较。
    /// @param Measure 失效实参，写入后重新测量。
    /// @return 以 `"Window.ClientSize"` 为名的属性标识。
    static inline const PropertyDescriptor<Size> ClientSizeProperty =
        detail::makeProperty<Size, Window, &Window::writeClientSize, &Window::clientSizeValue>(
            "Window.ClientSize", Invalidation::Measure);

protected:
    /// @brief 内容变化后立即挂载。
    ///
    /// 窗口一旦拥有表面就马上挂载内容，无需等待下一趟协调。
    void onContentChanged() override;

    /// @brief 把宿主属性并入属性表（诊断与快照都读它）。
    /// @param[in,out] properties 属性表，取值追加到末尾。
    void collectProperties(std::vector<PropertyEntry>& properties) const override;

private:
    class Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace jewel
