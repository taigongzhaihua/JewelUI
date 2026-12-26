#include <jewel/core/dispatcher.hpp>
#include <jewel/core/frame_clock.hpp>
#include <jewel/style/color_role.hpp>
#include <jewel/style/theme.hpp>
#include <jewel/ui/application.hpp>
#include <jewel/ui/controls/dialog.hpp>
#include <jewel/ui/controls/snackbar.hpp>
#include <jewel/ui/controls/tooltip.hpp>
#include <jewel/ui/layout.hpp>
#include <jewel/ui/popup.hpp>
#include <jewel/ui/snackbar_service.hpp>
#include <jewel/ui/tooltip_service.hpp>
#include <jewel/ui/window.hpp>

#include <algorithm>
#include <chrono>
#include <coroutine>
#include <functional>
#include <limits>
#include <optional>
#include <platform/api/platform.hpp>
#include <utility>
#include <vector>
#include "ui/internal.hpp"
#include "ui/layout_data.hpp"
#include "ui/reconciler.hpp"
#include "ui/render_service.hpp"
#include "ui/scene_builder.hpp"
#include "ui/tooltip_internal.hpp"
#include "ui/widget_internal.hpp"
#include "ui/property_snapshot.hpp"

namespace jewel {

namespace {

// 客户区尺寸是设备像素；渲染器按设备像素处理，窗口不会报告零尺寸。
std::uint32_t toPixels(float dip, float scale) {
    const int pixels = platform::dipToPixels(dip, scale);
    return pixels <= 0 ? 0U : static_cast<std::uint32_t>(pixels);
}

// 拖动窗口边框期间两次重排之间的最小间隔，单位毫秒。
//
// 一帧布局加重建场景约 7–15 ms；节流让消息泵有足够时间处理新的 WM_SIZE，窗口因此跟手，
// 内容仍然连续跟随。这不是刷新率：界面的逐帧节拍由呈现本身决定。
constexpr double kLiveRelayoutMs = 15.0;

// 无界约束：按内容定尺寸时用它表示"这一轴不限"。
constexpr float kUnbounded = std::numeric_limits<float>::infinity();

void invalidateSubtreePaint(Widget& widget) {
    for (const Ref<Widget>& child : widget.children()) {
        if (child != nullptr) {
            child->invalidatePaint();
            invalidateSubtreePaint(*child);
        }
    }
}

void invalidateSubtreeLayout(Widget& widget) {
    for (const Ref<Widget>& child : widget.children()) {
        if (child != nullptr) {
            child->invalidateMeasure();
            invalidateSubtreeLayout(*child);
        }
    }
}

// 附着菜单因失焦收起后多久之内的宿主激活算"同一下点击"。点击宿主时菜单先失焦收起、
// 控件随后才被激活，两者相隔只有几毫秒；用户隔一会儿再点则远超这个窗口。
constexpr std::chrono::milliseconds kMenuDismissGrace{300};

// 动画期间的自救节拍：动画写值会让控件树变脏，脏标记本身就足以驱动下一帧；这里额外排
// 一次定时器，为的是"这段动画一个值都没改动"（两端取值相同、或只剩完成回调）时的推进与
// 收尾。同一个标识重复排程只会把截止时间往后推，不会堆积。
constexpr std::uint32_t kAnimationTickMs = 16;

// 单帧最多推进多少动画时间：泵空闲一段时间后的第一个时间差可以很大，直接吃掉会把过渡
// 从起点拽到终点。
const anim::Duration kMaxAnimationStep = std::chrono::milliseconds(32);

// 窗口外观枚举与平台枚举一一对应，转换集中在这里。
platform::WindowMode toPlatform(WindowMode mode) {
    switch (mode) {
    case WindowMode::Normal:
        return platform::WindowMode::Normal;
    case WindowMode::TitleBarless:
        return platform::WindowMode::TitleBarless;
    case WindowMode::Borderless:
        return platform::WindowMode::Borderless;
    case WindowMode::Popup:
        return platform::WindowMode::Popup;
    case WindowMode::ToolWindow:
        return platform::WindowMode::ToolWindow;
    }
    return platform::WindowMode::Normal;
}

platform::WindowCornerPreference toPlatform(WindowCornerPreference preference) {
    switch (preference) {
    case WindowCornerPreference::Default:
        return platform::WindowCornerPreference::Default;
    case WindowCornerPreference::Square:
        return platform::WindowCornerPreference::Square;
    case WindowCornerPreference::Round:
        return platform::WindowCornerPreference::Round;
    case WindowCornerPreference::Small:
        return platform::WindowCornerPreference::Small;
    }
    return platform::WindowCornerPreference::Default;
}

platform::WindowBackdrop toPlatform(WindowBackdrop backdrop) {
    switch (backdrop) {
    case WindowBackdrop::None:
        return platform::WindowBackdrop::None;
    case WindowBackdrop::Mica:
        return platform::WindowBackdrop::Mica;
    case WindowBackdrop::Acrylic:
        return platform::WindowBackdrop::Acrylic;
    case WindowBackdrop::Tabbed:
        return platform::WindowBackdrop::Tabbed;
    }
    return platform::WindowBackdrop::None;
}

WindowCapabilities fromPlatform(const platform::WindowCapabilities& capabilities) {
    WindowCapabilities result;
    result.cornerPreference = capabilities.cornerPreference;
    result.backdrop = capabilities.backdrop;
    result.borderColor = capabilities.borderColor;
    result.darkTitleBar = capabilities.darkTitleBar;
    return result;
}

// 指针形状与平台枚举一一对应；颜色、大小与动画由系统指针方案决定，因此只换形状。
platform::CursorShape toPlatform(CursorShape shape) {
    switch (shape) {
    case CursorShape::IBeam:
        return platform::CursorShape::IBeam;
    case CursorShape::Hand:
        return platform::CursorShape::Hand;
    case CursorShape::Crosshair:
        return platform::CursorShape::Crosshair;
    case CursorShape::ResizeHorizontal:
        return platform::CursorShape::ResizeHorizontal;
    case CursorShape::ResizeVertical:
        return platform::CursorShape::ResizeVertical;
    case CursorShape::NotAllowed:
        return platform::CursorShape::NotAllowed;
    case CursorShape::Arrow:
    case CursorShape::Default:
        break;
    }
    return platform::CursorShape::Arrow;
}

// DWM 需要 sRGB 的 8 位颜色，而 `Color` 的通道是线性空间。
std::uint32_t argbOf(const Color& color) {
    const auto channel = [](float value) {
        const float srgb = srgbFromLinear(value);
        return static_cast<std::uint32_t>((std::clamp)(srgb, 0.0f, 1.0f) * 255.0f + 0.5f);
    };
    return (channel(color.a) << 24) | (channel(color.r) << 16) | (channel(color.g) << 8) |
           channel(color.b);
}

// 消息派发嵌套深度：`Events` 的每个回调进入一层；深度大于 0 说明当前调用栈上有原生
// 窗口的消息处理，此时不能销毁窗口的原生对象（它还在栈上）。
int g_messageDispatchDepth = 0;
// 不能待在消息处理栈上的收尾动作（关窗口、完成模态对话框任务），由平台消息循环在
// 每条消息派发返回之后执行。
std::vector<std::function<void()>> g_deferredUiTasks;

// 窗口的弱引用：先拿一份强引用句柄再交出弱引用。
WeakRef<Window> weakWindow(Window* window) {
    if (window == nullptr) {
        return {};
    }
    window->addRef();
    const Ref<Window> keep(window);
    return WeakRef<Window>(keep);
}

// 模态对话框的完成信号：`showDialogAsync()` 的协程挂在这里，窗口结束时被唤醒。
class DialogSignal {
public:
    // 准备一次新的等待：清掉上一次的结果与等待者。
    void reset() {
        ready_ = false;
        outcome_ = DialogOutcome{};
        waiting_ = {};
    }

    bool await_ready() const noexcept { return ready_; }

    bool await_suspend(std::coroutine_handle<> handle) {
        waiting_ = handle;
        return !ready_;
    }

    DialogOutcome await_resume() { return std::move(outcome_); }

    // 完成并恢复等待方；没有等待方时只记下结果，之后 `co_await` 直接取走。
    void complete(DialogOutcome outcome) {
        if (ready_) {
            return;
        }
        outcome_ = std::move(outcome);
        ready_ = true;
        if (const std::coroutine_handle<> handle = std::exchange(waiting_, {});
            handle != nullptr) {
            handle.resume();
        }
    }

private:
    bool ready_ = false;
    DialogOutcome outcome_{};
    std::coroutine_handle<> waiting_{};
};

// 进入/离开一层消息派发；`Events` 的每个回调在开头放一个。
struct DispatchScope {
    DispatchScope() noexcept { ++g_messageDispatchDepth; }
    ~DispatchScope() { --g_messageDispatchDepth; }
    DispatchScope(const DispatchScope&) = delete;
    DispatchScope& operator=(const DispatchScope&) = delete;
};

// `showDialogAsync()` 的协程体：挂在完成信号上，醒来就把结果交回去。
Task<DialogOutcome> waitForDialogOutcome(DialogSignal& signal) {
    DialogOutcome outcome = co_await signal;
    co_return outcome;
}

} // namespace

namespace detail {

int messageDispatchDepth() noexcept { return g_messageDispatchDepth; }

void beginMessageDispatch() noexcept { ++g_messageDispatchDepth; }

void endMessageDispatch() noexcept { --g_messageDispatchDepth; }

void postUiTask(std::function<void()> task) {
    if (task == nullptr) {
        return;
    }
    if (g_messageDispatchDepth == 0) {
        // 不在消息派发里：没有"还在栈上的原生窗口"要回避，立刻执行。
        task();
        return;
    }
    g_deferredUiTasks.push_back(std::move(task));
}

void runDeferredUiTasks() {
    // 收尾动作可能再排新的收尾（关窗口会顺带关闭它的模态对话框）：本轮取走新排的，
    // 再排的留到下一次消息派发之后。
    const std::vector<std::function<void()>> tasks = std::exchange(g_deferredUiTasks, {});
    for (const std::function<void()>& task : tasks) {
        if (task != nullptr) {
            task();
        }
    }
}

} // namespace detail

class Window::Impl {
public:
    explicit Impl(Window* owner, WindowOptions options)
        : owner_(owner), options_(std::move(options)), router_(*owner) {
        // 动画靠帧循环推进，而帧只在有人请求时才产出：新动画一开始就把下一拍排上，
        // 否则控件已经把偏移写好了，却要等别的输入（悬停变化之类）带来一帧才看得见。
        animations_.onAnimationStarted([this] {
            if (native_ != nullptr) {
                if (!lastAnimationTick_.has_value()) {
                    lastAnimationTick_ = FrameClock::now();
                }
                // 立即产出首帧；之后由渲染线程在每次呈现后回调 `requestFrame()` 按 vsync
                // 驱动，定时器只作为没有异步帧提交时的兜底。
                native_->requestFrame();
            }
        });
        // 悬停与焦点是提示条服务的两个触发入口：路由器知道指针/焦点进了哪个控件，
        // 窗口把变化转交给服务，由服务决定何时弹出。
        router_.onHoverChanged([this](Widget* hovered) { hoverChanged(hovered); });
        router_.focus().onFocusChanged([this](Widget* focused) { focusChanged(focused); });
    }

    // 把平台事件转换为 Window/注册表/渲染器动作。与所属窗口一起位于 UI 线程。
    class Events final : public platform::IInputSink {
    public:
        explicit Events(Impl& owner) : owner_(owner) {}

        void onPointerEvent(const platform::PointerEvent& event) override {
            const DispatchScope dispatch;
            switch (event.action) {
            case PointerAction::Down: {
                // 按下就是"我知道这是什么了"，提示条该让位。
                owner_.dismissTooltip();
                // 菜单开着的时候在它外面按下：整条链收起。这一下仍照常交给控件树——与系统
                // 菜单一样，点别处既关菜单也点到那里去；点回宿主自己时，随后那次激活由
                // `kMenuDismissGrace` 拦下，不会"刚关又开"。
                owner_.dismissAttachedByPointer();
                // 右键先开上下文菜单：开关语义要在路由按下之前判——否则控件先吃下这一下，
                // 菜单的开合会晚一拍。左键不用管，控件"激活"时自己会开点击浮层。
                const bool contextOpened =
                    event.button == PointerButton::Right && owner_.openAttached(event.position);
                owner_.router_.pointerDown(event.position, event.button, event.modifiers);
                if (contextOpened) {
                    // 菜单就出现在指针底下，随后的松手落在浮层上（或者它下面的别处）而不是
                    // 这里：这一次按下按"取消"结束。留着捕获的话，下一次松手落回宿主都会
                    // 被当成一次点击——刚在菜单里选完一项，底下的按钮就被按响、菜单又弹
                    // 了回来。
                    owner_.router_.pointerCancel(event.position, event.modifiers);
                }
                break;
            }
            case PointerAction::Up:
                owner_.router_.pointerUp(event.position, event.button, event.modifiers);
                break;
            case PointerAction::Cancel:
                // 按下被取消了（鼠标捕获被系统收走）：抬起不会再来，控件得把按下态收回去。
                owner_.router_.pointerCancel(event.position, event.modifiers);
                break;
            case PointerAction::Move:
                owner_.router_.pointerMove(event.position, event.modifiers);
                owner_.pointerMoved();
                break;
            case PointerAction::Wheel:
                owner_.dismissTooltip();
                owner_.router_.pointerWheel(event.position, event.wheelDelta, event.modifiers);
                break;
            case PointerAction::Leave:
                // Hover is the router's own business; the platform only says the
                // pointer left the client area.
                owner_.router_.pointerLeave();
                break;
            case PointerAction::Enter:
                return;
            }
            // 悬停/焦点可能换了：消息条的驻留计时在交互期间暂停或恢复。
            owner_.refreshSnackbarService();
            // 悬停控件可能换了，因此指针形状跟着走（平台只认形状，颜色与大小归系统）。
            owner_.updateCursor();
            owner_.present();
        }

        void onKeyEvent(const platform::KeyEvent& event) override {
            const DispatchScope dispatch;
            owner_.dismissTooltip();
            // 菜单浮层不抢激活（抢了宿主窗口的标题栏就变灰、焦点也跑了），键盘因此一直留在
            // 这里：菜单开着的时候按键先给菜单，由链上最里面那一层接（Esc 收这一级、方向
            // 键换行、Enter 选中、左右展开或回上一级）。这一段时间下面的控件树收不到键盘，
            // 与系统菜单一样是模态的。
            if (Window::Impl* menu = owner_.deepestMenuWindow(); menu != nullptr) {
                if (event.action == KeyAction::Down) {
                    const bool handled =
                        menu->router_.keyDown(event.code, event.modifiers, event.repeat);
                    // 内容自己没接 Esc（浮层里挂的不是菜单）：窗口替它收这一级，与
                    // `dismissOnEscape` 对抢激活浮层的规矩一致。
                    if (!handled && event.code == KeyCode::Escape) {
                        menu->hide();
                    }
                } else {
                    menu->router_.keyUp(event.code, event.modifiers);
                }
                menu->present();
                return;
            }
            // 这个窗口正作为模态对话框打开：Esc 以 `Cancel` 结束它。关窗口的动作在消息
            // 派发里会延后执行（见 `Window::Impl::close`），这里只管提出请求。
            if (owner_.modal_ && event.action == KeyAction::Down &&
                event.code == KeyCode::Escape) {
                owner_.owner_->close(DialogResult::Cancel);
                return;
            }
            // 浮层的 Esc 先于内容处理：菜单与对话框的惯例是"Esc = 取消"，内容还没来得及
            // 想清楚，这一下也该先把浮层收起来。
            if (owner_.options_.dismissOnEscape && event.action == KeyAction::Down &&
                event.code == KeyCode::Escape) {
                owner_.hide();
                return;
            }
            if (event.action == KeyAction::Down) {
                // 键盘的"右键"：`Shift+F10` 与菜单键都在焦点控件（或它的祖先）上开
                // 上下文菜单，锚点取控件右下角。
                const bool contextKey =
                    event.code == KeyCode::Menu ||
                    (event.code == KeyCode::F10 &&
                     (static_cast<unsigned>(event.modifiers) &
                      static_cast<unsigned>(Modifier::Shift)) != 0U);
                if (contextKey) {
                    for (Widget* node = owner_.router_.focus().focused(); node != nullptr;
                         node = node->parent()) {
                        // 同右键：沿父链问"此刻要开什么菜单"，菜单可能按当下状态现建。
                        if (Ref<Widget> menu = detail::WidgetAccess::contextMenuForOpening(*node);
                            menu != nullptr) {
                            // 键盘没有指针位置可用：菜单挂在控件左下角，跟系统菜单的行为一致。
                            owner_.presentContextMenu(*node, menu);
                            return;
                        }
                    }
                }
                owner_.router_.keyDown(event.code, event.modifiers, event.repeat);
            } else {
                owner_.router_.keyUp(event.code, event.modifiers);
            }
            owner_.refreshSnackbarService();
            owner_.present();
        }

        void onTextEvent(const platform::TextEvent& event) override {
            const DispatchScope dispatch;
            // 菜单开着的时候敲的字归菜单（按首字跳行）；下面的控件在菜单收起之前不该收到。
            if (Window::Impl* menu = owner_.deepestMenuWindow(); menu != nullptr) {
                if (event.composition) {
                    menu->router_.textComposition(event.text);
                } else {
                    menu->router_.textInput(event.text);
                }
                menu->present();
                return;
            }
            if (event.composition) {
                owner_.router_.textComposition(event.text);
            } else {
                owner_.router_.textInput(event.text);
            }
            owner_.present();
        }

        void onFocusEvent(const platform::FocusEvent& event) override {
            const DispatchScope dispatch;
            if (event.focused) {
                if (owner_.options_.activatesOnShow) {
                    detail::setActiveWindow(owner_.owner_);
                    // 抢过焦点的浮层把初始焦点交给内容根：菜单第一下方向键就得有"当前行"，
                    // 否则用户按半天没反应。普通窗口不做这件事——它的初始焦点归内容自己。
                    if (owner_.options_.owner != nullptr) {
                        if (const Widget* root = detail::contentRoot(*owner_.owner_);
                            root != nullptr) {
                            (void)owner_.router_.focus().focus(*const_cast<Widget*>(root));
                        }
                    }
                }
            } else if (detail::activeWindow() == owner_.owner_) {
                detail::setActiveWindow(nullptr);
                // Losing activation drops hover and capture; focus is logical and
                // survives a window switch.
                owner_.router_.reset();
                // 用户切到了别的窗口：挂在它上面的菜单没有理由留在屏幕上——菜单自己不抢
                // 激活，没人会替它收。
                owner_.hideAttached();
                owner_.dismissTooltip();
            }
            // 抢过焦点的浮层：一失焦就消失。用户点到别处、切到别的应用都算——菜单还留在
            // 屏幕上、焦点却在别处，是最容易让人点错的状态。
            if (!event.focused && owner_.options_.activatesOnShow &&
                owner_.options_.owner != nullptr) {
                // 先告诉宿主"我因为失焦收起了"：那一下点击落在宿主自己身上时，宿主随后的
                // 激活只是把菜单关掉，不该再把菜单打开（否则点两下菜单反而一直开着）。
                owner_.options_.owner->impl_->overlayDismissed(*owner_.owner_);
                owner_.hide();
            }
            owner_.present();
        }

        void onDpiChanged(float) override {
            const DispatchScope dispatch;
            owner_.publishViewport();
        }

        void onResized(Size) override {
            const DispatchScope dispatch;
            owner_.publishViewport();
        }

        void onCloseRequested() override {
            const DispatchScope dispatch;
            owner_.handleCloseRequested();
        }

        void onResizeSession(bool active) override {
            const DispatchScope dispatch;
            // 拖动标题栏或拖边框会把窗口整个挪走，而菜单浮层摆的是屏幕坐标：用户开始摆弄
            // 窗口时先把附着的菜单收掉（菜单不抢激活，没有别人会替它收）。
            if (active) {
                owner_.hideAttached();
            }
            owner_.setResizeSession(active);
        }

        void onFrameTick() override {
            const DispatchScope dispatch;
            owner_.produceFrame();
        }

    private:
        Impl& owner_;
    };

    void show();
    void prepare();
    void hide();
    void close(DialogResult result = DialogResult::None);
    // 立即关闭：销毁原生窗口与资源、完成未决的模态任务。正在消息派发里时由 `close()`
    // 推到派发结束之后调用。
    void closeNow(DialogResult result);
    // 以模态方式显示这个窗口作为对话框（`Window::showDialogAsync()` 的同步前半段）。
    void beginDialog(const Window* owner);
    // 结束本窗口的模态对话框：恢复所有者、完成等待的协程。
    void finishModalDialog(DialogResult result);
    void handleCloseRequested();
    void publishViewport();
    // 从平台同步真实窗口状态；变化时让内容重画（标题栏据此切换最大化/还原图标）。
    void syncState();
    // 设置窗口状态并按需驱动平台。
    void setState(WindowState desired);
    // 让窗口内容（含自绘标题栏）重新绘制 / 重新测量。
    void invalidateContentPaint();
    void invalidateContentLayout();
    // 交互式缩放的开始与结束：拖动期间布局按固定间隔节流，松手时补一次完整布局。
    void setResizeSession(bool active);
    // 产出一帧：先补上被合并的布局，再按脏标记决定要不要提交。
    void produceFrame();
    // 让原生窗口在 `delay` 后叫醒一次（产一帧）；服务用它在存留时间到点时收起消息条。
    void requestFrameAfter(std::chrono::milliseconds delay);
    SnackbarService* snackbarService() const noexcept { return snackbarService_; }
    void setSnackbarService(SnackbarService* service) noexcept { snackbarService_ = service; }
    // 绘制控件树并交给渲染线程。
    //
    // 默认只提交就返回（渲染线程按 vsync 呈现，UI 线程不被阻塞）；`waitForFrame`
    // 为真时等到这一帧被编码并呈现，首帧与内容挂载用它避免闪一下旧画面。
    bool present(bool waitForFrame = false);
    // 把内容挂载为窗口的唯一子控件；只有窗口存在后才有意义，因为此前无法布局。
    void mountContent();
    // 挂载内容并按当前客户区尺寸执行一次同步布局。
    void applyContent();
    // 按内容重新定尺寸；只对 `sizeToContent` 的窗口有效。
    void resizeToContent();
    // 量一遍内容，返回它想要的客户区尺寸。
    Size contentExtent(Rect workArea) const;
    // 按当前客户区尺寸执行一次同步布局。
    void applyLayout();
    // 把悬停控件的指针形状交给平台；形状没变时不做任何事。
    void updateCursor();
    // 悬停控件变了：把新的悬停控件转交给提示条服务。
    void hoverChanged(Widget* hovered);
    // 焦点控件变了：把新的焦点控件转交给提示条服务。
    void focusChanged(Widget* focused);
    // 指针动过：让提示条服务核对悬停触发的提示条是否还该留着。
    void pointerMoved();
    // 显式收起提示条并抑制当前锚点再次弹出。
    void dismissTooltip();
    // 展示/收起提示条浮层；展示由 `TooltipService` 决定时机后调用。
    void showTooltipPresentation(const Widget& anchor, const TooltipOptions& options);
    void hideTooltipPresentation();
    // 提示条服务：由宿主服务表提供，未运行在 `Application` 下时为空。
    TooltipService* tooltipService() const noexcept;
    // 把全部待处理计时（动画兜底节拍、消息条、提示条）中最早的一个交给平台叫醒。
    // `framePending` 为真表示本帧已提交异步呈现，渲染线程会在呈现后请求下一帧。
    void scheduleWake(bool framePending = false);
    // 窗口关闭：通知服务清理状态并释放提示条浮层。
    void closeTooltipService();
    // 打开/收起某个控件上附着的菜单浮层。
    //
    // 三处入口共用一套开合语义：控件被激活（点击、`Enter`、`Space`）开点击浮层；右键
    // 按下按命中点找上下文菜单；`Shift+F10`/菜单键在焦点控件上开上下文菜单。子菜单
    // （`showSubmenu`）走同一个浮层，只是摆在行的右侧、由菜单控件要它开。
    void presentFlyout(Widget& host);
    void presentContextMenu(Widget& host, const Ref<Widget>& menu);
    void presentAttached(Widget& host, const Ref<Widget>& content, Point anchor,
                         PopupPlacement placement = PopupPlacement::Below);
    // 右键按下：按命中点沿父链找上下文菜单，锚点就是指针位置。菜单开着返回 `true`。
    bool openAttached(Point point);
    // 收起这个窗口打开的浮层。
    void hideAttached();
    // 展开/收起一级子菜单（锚点是行矩形，摆在它右侧）。
    void showSubmenu(Widget& host, const Ref<Widget>& content, Rect anchor);
    void hideSubmenu();
    // 浮层因为失焦而收起了：宿主记住时刻，同一次点击里的激活只算"收起"。
    void overlayDismissed(const Window& overlay);
    // 归属自己的浮层窗口自己收起来了（选完一项、`Esc`、失焦）：告诉挂着的宿主。
    void overlayHidden(const Window& overlay);
    // 浮层开合时告诉宿主一声：控件据此反映"展开态"（下拉选择框把箭头翻上去）。
    void notifyFlyoutChanged(const Ref<Widget>& host, bool open);
    // 菜单链上还开着的最里面那一层（没有菜单开着时返回 `nullptr`）：它才是接键盘的那一个
    // 窗口。菜单浮层不抢激活，键盘留在宿主手里，由宿主转交给它。
    Impl* deepestMenuWindow();
    bool isDialogOpen() const noexcept { return dialog_ != nullptr; }
    Dialog* currentDialog() const noexcept { return dialog_.get(); }
    bool isSnackbarOpen() const noexcept {
        return snackbar_ != nullptr && !snackbar_->isClosed() && !snackbar_->isClosing();
    }
    Snackbar* currentSnackbar() const noexcept { return snackbar_.get(); }
    // 显示一条消息条：替换旧的、挂在对话框之下、不抢焦点。
    void showSnackbar(Ref<Snackbar> snackbar);
    // 收起当前消息条（播放收起过渡后摘除并回调）。
    void dismissSnackbar(SnackbarResult result);
    // 收起过渡归零后由 Snackbar 回调：把已经结束的消息条摘下来。
    void detachSnackbarNow(Snackbar* snackbar);
    // 把消息条挂到窗口的子控件里（在对话框之下、内容之上）。
    void attachSnackbarChild(const Ref<Snackbar>& snackbar);
    // 把消息条从窗口的子控件里摘掉。
    void detachSnackbarChild(const Ref<Snackbar>& snackbar);
    // 输入事件改变了悬停/焦点：让消息条服务重新评估存留计时，并在恢复时排一次叫醒。
    void refreshSnackbarService() {
        if (snackbarService_ != nullptr) {
            owner_->tickSnackbarService();
        }
    }
    // 菜单开着的时候在宿主上按下：整条链收起，但把宿主与时刻留着——同一次点击随后触发的
    // 激活得被认成"就是这一下把菜单关掉的"。
    void dismissAttachedByPointer();
    // 把焦点交给菜单的内容根：菜单因此一出现就有"当前行"，按键也有接收者。
    void focusMenuContent();
    // 打开窗口内对话框：替换旧的、挂到最上层、把焦点交给它。
    void presentDialog(Ref<Dialog> dialog);
    // 以 `result` 结束当前对话框：还焦点、摘除、回调、呈现。
    void closeDialog(DialogResult result);
    // 结束当前对话框但不呈现（替换与关闭共用）。
    void finishDialog(DialogResult result);
    // 把对话框挂成窗口的最后一个子控件（最上层）。
    void attachDialogChild(const Ref<Dialog>& dialog);
    // 把对话框从窗口的子控件里摘掉。
    void detachDialogChild(const Ref<Dialog>& dialog);

    Window* owner_ = nullptr;
    WindowOptions options_;
    detail::Reconciler reconciler_;
    // 合成器要用设备共用的字形图集，因此等 `services_` 到手（`prepare()`）才建。
    std::unique_ptr<detail::SceneComposer> composer_;
    // 整棵树唯一的动画时钟：每产出一帧推进一次，动画写值会置脏标记，下一帧因此还会来。
    anim::AnimationScheduler animations_;
    // 上一次推进动画的时刻；首帧之前没有基准，这一帧的时间差按 0 处理。
    std::optional<FrameTimePoint> lastAnimationTick_;
    // 该窗口控件树的输入路由；先于原生窗口创建，使第一帧绘制时已有悬停/捕获/焦点
    // 状态。
    InputRouter router_;
    std::unique_ptr<platform::IWindow> native_;
    std::unique_ptr<Events> events_;
    // 最近一次交给平台的指针形状；相同就不必再打扰平台。
    platform::CursorShape cursorShape_ = platform::CursorShape::Arrow;
    detail::HostServices* services_ = nullptr;
    std::uint64_t surface_ = 0;
    // 逐像素透明的浮层没有交换链，用一块离屏表面 + 分层窗口呈现。
    std::uint64_t layer_ = 0;
    // 最后推送给渲染服务的清除色；服务每次调用都会排队一条命令，因此仅在主题
    // 变化时重新发送。
    std::optional<render::ClearColor> clearColor_;
    // 客户区尺寸变了但还没重排：帧循环把期间的所有变化合成为一次布局。
    bool layoutPending_ = false;
    // 上一次视口为空（窗口被最小化）：恢复时强制重录内容并请求一帧。
    bool viewportEmpty_ = false;
    // 正在拖窗口边框：期间的布局按 `kLiveRelayoutMs` 节流。
    bool liveResize_ = false;
    // 拖动期间上一次真正重排的时刻。
    FrameTimePoint lastLiveLayout_{};
    bool visible_ = false;
    bool closed_ = false;
    // 正在从析构函数关闭：引用计数已为零，关闭流程不得再派发会产生自身临时引用的路由事件。
    bool destroying_ = false;
    // 最近一次同步到的窗口状态；尚未显示时保存最小化/最大化/还原请求。
    WindowState state_ = WindowState::Normal;
    // 提示条浮层：由 `TooltipService` 决定显示内容、时机与位置，窗口只负责展示。
    Ref<Popup> tooltip_;
    // 附在控件上的菜单（点击菜单与右键菜单共用一个浮层）：同一时刻只可能有一个菜单
    // 是开着的，所以只留一份，换内容比重建窗口划算。
    Ref<Popup> menuPopup_;
    // 当前打开菜单的宿主控件：同一个控件再点一次就是"收起"。用弱引用——菜单开着的时候
    // 控件树可能整棵重建，宿主的旧实例就没了。
    WeakRef<Widget> menuHost_;
    // 附着菜单最近一次被指针按下的那一刻收起的时刻（抢焦点的浮层则是因失焦收起的时刻）。
    // 点击宿主时菜单先收起、控件随后才被激活，若不认这一下，菜单会刚关掉又原地打开。
    std::chrono::steady_clock::time_point menuDismissedAt_{};
    // 正在把平台报告的尺寸写进属性：写入器不要回写平台。
    bool applyingPlatformSize_ = false;
    // 窗口内对话框（同一时刻只开一个）：挂在窗口最上层、铺满客户区。窗口持有强引用。
    Ref<Dialog> dialog_;
    // 打开对话框之前的焦点控件：关掉之后还给它。弱引用——它可能已经被重建或销毁。
    WeakRef<Widget> dialogReturnFocus_;
    // 窗口内消息条（同一时刻只显示一条）：非模态，挂在对话框之下；窗口持有强引用。
    Ref<Snackbar> snackbar_;
    // 消息条自动收起的截止时刻；没有限时或尚未显示时为空。
    std::optional<FrameTimePoint> snackbarDue_;
    // 正在管理本窗口消息条队列的服务；由 `SnackbarService::show()` 接管时绑定。
    SnackbarService* snackbarService_ = nullptr;
    // 模态对话框：本窗口正以 `showDialogAsync()` 打开着（在等结果）。
    bool modal_ = false;
    // 等待本窗口关闭的协程信号：`showDialogAsync()` 的协程挂在这里。
    DialogSignal modalSignal_;
    // 被本窗口禁用输入的所有者窗口（弱引用：它可能先被销毁）。
    WeakRef<Window> modalOwner_;
    // 本窗口正被哪个模态对话框禁用着（弱引用）。
    WeakRef<Window> modalDialog_;
};

void Window::Impl::prepare() {
    if (closed_) {
        throw Error{ErrorCode::InvalidHandle, "a closed window cannot be shown again"};
    }
    if (native_ != nullptr) {
        return;
    }

    services_ = detail::hostServices();
    if (services_ == nullptr || services_->platform == nullptr || services_->render == nullptr) {
        throw Error{ErrorCode::Internal, "Window::show() requires a running Application"};
    }
    if (composer_ == nullptr) {
        // 所有窗口共用设备的那一份字形图集：页号与图层号只有一处账本，两个窗口才不会
        // 互相覆盖对方的字。
        composer_ = std::make_unique<detail::SceneComposer>(services_->render->glyphs());
    }

    platform::WindowDesc desc;
    desc.title = options_.title;
    desc.size = {options_.width, options_.height};
    desc.minSize = {options_.minWidth, options_.minHeight};
    desc.mode = toPlatform(options_.mode);
    desc.resizable = options_.resizable;
    desc.centered = options_.centered;
    desc.position = options_.position;
    desc.activatesOnShow = options_.activatesOnShow;
    desc.ignoresPointer = options_.ignoresPointer;
    desc.transparent = options_.transparent;
    if (options_.owner != nullptr && options_.owner->impl_->native_ != nullptr) {
        // 浮层的归属只在创建那一刻交给系统：之后两边各管各的生命周期，由
        // `closeOwnedWindows()` 保证一起结束。
        desc.owner = options_.owner->impl_->native_->nativeHandle();
    } else if (const Ref<Window> owner = modalOwner_.lock();
               owner != nullptr && owner->impl_->native_ != nullptr) {
        // 模态对话框窗口：系统把它当所有者的拥有窗口（待在它上面、随它最小化、不进
        // 任务栏）。它不走 `WindowOptions::owner`——那条路会把窗口归为浮层（失焦即收、
        // 不参与"最后窗口退出"计数）。
        desc.owner = owner->impl_->native_->nativeHandle();
    }

    std::unique_ptr<platform::IWindow> native = services_->platform->createWindow(desc);
    if (!native) {
        throw Error{ErrorCode::Internal, "the platform could not create the window"};
    }
    // 外观项在窗口创建后立刻应用：它们只影响 DWM，不影响这个窗口能不能用。
    WindowCornerPreference corner = options_.corner;
    if (corner == WindowCornerPreference::Default && options_.mode == WindowMode::Popup) {
        // 浮层没有自绘的圆角外壳：形状与投影都由 DWM 提供，因此这里得给它一档具体的
        // 圆角。小圆角与 MD3 给提示条/菜单的 extra-small 形状最接近。
        corner = WindowCornerPreference::Small;
    }
    if (!options_.transparent) {
        // 逐像素透明的浮层不接受 DWM 的 frame 管理：剪影完全由内容决定，系统不该再按
        // 自己的圆角去裁窗口区域。这里显式要"直角"，把圆角也一并交还给内容。
        native->setCornerPreference(toPlatform(corner));
    } else {
        native->setCornerPreference(platform::WindowCornerPreference::Square);
    }
    native->setBackdrop(toPlatform(options_.backdrop));
    native->setDarkTitleBar(options_.darkTitleBar);
    if (options_.borderColor.has_value()) {
        native->setBorderColor(argbOf(*options_.borderColor), true);
    }

    events_ = std::make_unique<Events>(*this);
    native->setInputSink(events_.get());

    // The window is a control now: mark it loaded and give it the monitor's DPI
    // before anything is measured or mounted.
    detail::WidgetAccess::setLoaded(*owner_, true);
    detail::WidgetAccess::setDpiScale(*owner_, native->dpiScale());
    // A window starts from the application theme unless it carries its own.
    if (!owner_->hasThemeOverride()) {
        if (Application* application = Application::currentOrNull(); application != nullptr) {
            owner_->theme(application->theme());
        }
    }
    // 内容先挂上：字号跟着主题与 DPI，按内容定尺寸必须在它们落定之后量。
    mountContent();
    if (options_.sizeToContent) {
        // 浮层按内容定尺寸：提示条不该带一片空白，菜单也不该被裁掉。
        const Rect area = native->display().workArea;
        native->setSize(contentExtent(area));
    }

    const Size client = native->clientSize();
    if (options_.transparent) {
        // 逐像素透明的浮层没有交换链：渲染线程画进离屏目标，把像素读回来交给分层窗口。
        const auto layer = services_->render->createLayer(toPixels(client.width, native->dpiScale()),
                                                          toPixels(client.height, native->dpiScale()),
                                                          native->dpiScale());
        if (!layer) {
            native->close();
            events_.reset();
            throw Error{layer.error().code, layer.error().message};
        }
        layer_ = *layer;
    } else {
        const auto created =
            services_->render->createSurface(*native,
                                             toPixels(client.width, native->dpiScale()),
                                             toPixels(client.height, native->dpiScale()));
        if (!created) {
            native->close();
            events_.reset();
            throw Error{created.error().code, created.error().message};
        }
        surface_ = *created;
    }

    native_ = std::move(native);
    if (state_ == WindowState::Maximized) {
        native_->maximize();
    }
    // 平台可能按 DPI 取整调整了请求尺寸：把真实客户区写进属性，但不回写平台。
    applyingPlatformSize_ = true;
    owner_->setProperty(Window::ClientSizeProperty, native_->clientSize());
    applyingPlatformSize_ = false;
    applyLayout();
}

void Window::Impl::show() {
    if (closed_) {
        throw Error{ErrorCode::InvalidHandle, "a closed window cannot be shown again"};
    }
    // 已经显示过：再 `show()` 只是把它带到前台。
    if (native_ != nullptr && visible_) {
        native_->show();
        if (options_.activatesOnShow) {
            detail::setActiveWindow(owner_);
        }
        return;
    }
    // 第一帧已经在 `prepare()` 里编码好了，因此窗口不会先黑一下。
    prepare();
    // `visible_` 先置位再让原生窗口出现：`ShowWindow()` 会同步派发激活与焦点消息，处理
    // 这些消息的代码（例如宿主判断菜单是否已经开着）看到的状态必须已经是"开着的"。
    visible_ = true;
    native_->show();
    if (state_ == WindowState::Minimized) {
        native_->minimize();
    }
    detail::registerWindow(*owner_);
    if (options_.activatesOnShow) {
        // 浮层不抢"活动窗口"：它出现时用户还在原来那个窗口里打字。
        detail::setActiveWindow(owner_);
    }
    // 窗口显示前就挂上的服务消息条此时才有原生窗口可叫醒：补一次推进让驻留计时起步。
    refreshSnackbarService();
    // 显示前就开始的动画（例如不定进度环）此刻才有原生窗口可请求帧。
    if (animations_.activeCount() > 0) {
        if (!lastAnimationTick_.has_value()) {
            lastAnimationTick_ = FrameClock::now();
        }
        native_->requestFrame();
    }
}

void Window::Impl::mountContent() {
    const Ref<Widget> view = owner_->contentView();
    if (view != nullptr) {
        reconciler_.mountHosted(*view);
        std::vector<Ref<Widget>> children;
        children.push_back(view);
        if (snackbar_ != nullptr) {
            // 消息条在内容之上、对话框之下：不遮罩内容，但绘制与命中都优先于正文。
            children.push_back(snackbar_);
        }
        if (dialog_ != nullptr) {
            // 对话框永远在内容之上：排在子控件列表的最后，绘制最晚、命中最早。
            children.push_back(dialog_);
        }
        detail::WidgetAccess::setChildren(*owner_, std::move(children));
        return;
    }
    // 正文变化不应让仍在显示的消息条和对话框短暂离树、失去订阅。
    auto content = owner_->children();
    while (!content.empty() && (content.back().get() == dialog_.get() ||
                                content.back().get() == snackbar_.get())) {
        content = content.first(content.size() - 1);
    }
    reconciler_.reconcileChild(owner_->content(), *owner_, owner_->children().size() - content.size());
}

void Window::Impl::attachDialogChild(const Ref<Dialog>& dialog) {
    if (dialog == nullptr) {
        return;
    }
    const std::span<const Ref<Widget>> current = owner_->children();
    if (std::any_of(current.begin(), current.end(),
                    [&dialog](const Ref<Widget>& child) { return child.get() == dialog.get(); })) {
        return;
    }
    std::vector<Ref<Widget>> children(current.begin(), current.end());
    children.push_back(dialog);
    detail::WidgetAccess::setChildren(*owner_, std::move(children));
}

void Window::Impl::detachDialogChild(const Ref<Dialog>& dialog) {
    if (dialog == nullptr) {
        return;
    }
    const std::span<const Ref<Widget>> current = owner_->children();
    std::vector<Ref<Widget>> children;
    children.reserve(current.size());
    for (const Ref<Widget>& child : current) {
        if (child.get() != dialog.get()) {
            children.push_back(child);
        }
    }
    if (children.size() != current.size()) {
        detail::WidgetAccess::setChildren(*owner_, std::move(children));
    }
}

void Window::Impl::attachSnackbarChild(const Ref<Snackbar>& snackbar) {
    if (snackbar == nullptr) {
        return;
    }
    const std::span<const Ref<Widget>> current = owner_->children();
    if (std::any_of(current.begin(), current.end(), [&snackbar](const Ref<Widget>& child) {
            return child.get() == snackbar.get();
        })) {
        return;
    }
    std::vector<Ref<Widget>> children(current.begin(), current.end());
    // 对话框在最上层：消息条插在它前面，其余情况直接追加在内容之后。
    if (dialog_ != nullptr) {
        const auto found = std::find_if(children.begin(), children.end(),
                                        [this](const Ref<Widget>& child) {
                                            return child.get() == dialog_.get();
                                        });
        children.insert(found, snackbar);
    } else {
        children.push_back(snackbar);
    }
    detail::WidgetAccess::setChildren(*owner_, std::move(children));
}

void Window::Impl::detachSnackbarChild(const Ref<Snackbar>& snackbar) {
    if (snackbar == nullptr) {
        return;
    }
    const std::span<const Ref<Widget>> current = owner_->children();
    std::vector<Ref<Widget>> children;
    children.reserve(current.size());
    for (const Ref<Widget>& child : current) {
        if (child.get() != snackbar.get()) {
            children.push_back(child);
        }
    }
    if (children.size() != current.size()) {
        detail::WidgetAccess::setChildren(*owner_, std::move(children));
    }
}

void Window::Impl::presentDialog(Ref<Dialog> dialog) {
    if (dialog == nullptr) {
        return;
    }
    if (closed_) {
        throw Error{ErrorCode::InvalidHandle, "a closed window cannot show a dialog"};
    }
    // 已经开着一个：旧的以 `None` 结束并被顶掉。回调里若又开了新的，新来的这个仍然
    // 占位；第二次调用把第一次回调里开的那个也收掉，状态不会互相打架。
    finishDialog(DialogResult::None);
    finishDialog(DialogResult::None);
    // 对话框是模态的：菜单、提示条这些浮层该让位了。
    hideAttached();
    dismissTooltip();
    dialog_ = std::move(dialog);
    attachDialogChild(dialog_);
    if (Widget* focused = router_.focus().focused();
        focused != nullptr && focused != dialog_.get()) {
        dialogReturnFocus_ = WeakRef<Widget>(detail::acquireWidget(focused));
    } else {
        dialogReturnFocus_.reset();
    }
    (void)router_.focus().focus(*dialog_);
    present();
}

void Window::Impl::finishDialog(DialogResult result) {
    if (dialog_ == nullptr) {
        return;
    }
    const Ref<Dialog> dialog = std::move(dialog_);
    dialog_ = nullptr;
    // 焦点要先还回去：摘掉之后对话框不在树里，焦点管理就找不到它了。
    if (router_.focus().focused() == dialog.get()) {
        const Ref<Widget> target = dialogReturnFocus_.lock();
        if (target == nullptr || !router_.focus().focus(*target)) {
            router_.focus().clear();
        }
    }
    dialogReturnFocus_.reset();
    detachDialogChild(dialog);
    // 已经不在窗口上了：`Dialog::close()` 走本地结束（记下结果、回调一次）。
    dialog->close(result);
}

void Window::Impl::closeDialog(DialogResult result) {
    if (dialog_ == nullptr) {
        return;
    }
    finishDialog(result);
    present();
}

void Window::Impl::showSnackbar(Ref<Snackbar> snackbar) {
    if (snackbar == nullptr) {
        return;
    }
    if (closed_) {
        throw Error{ErrorCode::InvalidHandle, "a closed window cannot show a snackbar"};
    }
    // 已经有一条：旧的立即以 `Dismissed` 结束并被新的一条替换。回调里若又显示了新的
    // 消息条，那一份优先，本次调用让位。
    if (snackbar_ != nullptr) {
        const Ref<Snackbar> previous = std::move(snackbar_);
        snackbarDue_.reset();
        if (router_.focus().focused() == previous.get()) {
            router_.focus().clear();
        }
        detachSnackbarChild(previous);
        previous->complete(SnackbarResult::Replaced);
        if (snackbar_ != nullptr) {
            return;
        }
    }
    snackbar_ = std::move(snackbar);
    attachSnackbarChild(snackbar_);
    const bool animate = native_ != nullptr && visible_;
    snackbar_->beginShow(animate);
    const std::chrono::milliseconds duration = snackbar_->duration();
    if (duration > std::chrono::milliseconds::zero()) {
        snackbarDue_ = FrameClock::now() + duration;
        if (native_ != nullptr) {
            const auto count = static_cast<std::uint64_t>(duration.count());
            native_->requestFrameAfter(static_cast<std::uint32_t>(
                (std::min)(count, static_cast<std::uint64_t>(
                                       (std::numeric_limits<std::uint32_t>::max)()))));
        }
    } else {
        snackbarDue_.reset();
    }
    present();
}

void Window::Impl::dismissSnackbar(SnackbarResult result) {
    if (snackbar_ == nullptr) {
        return;
    }
    snackbarDue_.reset();
    if (snackbar_->isClosed() || snackbar_->isClosing()) {
        return;
    }
    const style::MotionSpec motion =
        owner_->theme().motion(style::MotionToken::StandardAccelerate);
    const bool animate =
        native_ != nullptr && visible_ && motion.duration > style::Duration::zero();
    if (!animate) {
        const Ref<Snackbar> finished = std::move(snackbar_);
        if (router_.focus().focused() == finished.get()) {
            router_.focus().clear();
        }
        detachSnackbarChild(finished);
        finished->complete(result);
        present();
        return;
    }
    snackbar_->beginClose(result);
    present();
}

void Window::Impl::detachSnackbarNow(Snackbar* snackbar) {
    if (snackbar == nullptr || snackbar_.get() != snackbar) {
        return;
    }
    const Ref<Snackbar> finished = std::move(snackbar_);
    snackbarDue_.reset();
    if (router_.focus().focused() == finished.get()) {
        router_.focus().clear();
    }
    detachSnackbarChild(finished);
}

void Window::Impl::hide() {
    // 子菜单先收：它是这个窗口的浮层，父窗口一藏，它留在屏幕上就没人管了。
    if (menuPopup_ != nullptr && menuPopup_->isOpen()) {
        menuPopup_->hide();
    }
    menuHost_.reset();
    // 窗口藏起来了，贴在它上面的提示条没有理由留着。
    if (TooltipService* service = tooltipService(); service != nullptr) {
        detail::TooltipAccess::windowHidden(*service, *owner_);
    }
    hideTooltipPresentation();
    if (native_ != nullptr) {
        native_->hide();
    }
    visible_ = false;
    lastAnimationTick_.reset();
    // 自己是别的窗口的浮层时告诉归属窗口：挂在那里的浮层已经收起（宿主据此更新展开态）。
    if (options_.owner != nullptr) {
        options_.owner->impl_->overlayHidden(*owner_);
    }
}

void Window::Impl::close(DialogResult result) {
    if (closed_) {
        return;
    }
    if (detail::messageDispatchDepth() > 0) {
        // 正在派发输入/帧消息：原生窗口还在自己的消息处理栈上，不能当场销毁。先收掉
        // 可见性，等这条消息派发返回之后（`detail::runDeferredUiTasks()`）再真正关闭。
        closed_ = true;
        visible_ = false;
        if (native_ != nullptr) {
            native_->hide();
        }
        owner_->addRef();
        Ref<Window> keep(owner_);
        detail::postUiTask([keep = std::move(keep), result]() mutable {
            keep->impl_->closeNow(result);
        });
        return;
    }
    closeNow(result);
}

void Window::Impl::closeNow(DialogResult result) {
    closed_ = true;
    visible_ = false;
    // 本窗口是所有者：挂在它上面的模态对话框以 Cancel 结束（它恢复自己的所有者、
    // 完成自己的等待方）。
    if (const Ref<Window> dialog = modalDialog_.lock(); dialog != nullptr) {
        modalDialog_.reset();
        dialog->close(DialogResult::Cancel);
    }
    // 浮层随归属窗口结束：先关它们，注册表与"还有几个独立窗口"的计数在下面那步
    // 才算得对。
    detail::closeOwnedWindows(*owner_);
    detail::unregisterWindow(*owner_);
    closeTooltipService();
    if (surface_ != 0) {
        if (services_ != nullptr && services_->render != nullptr) {
            services_->render->destroySurface(surface_);
        }
        surface_ = 0;
    }
    if (layer_ != 0) {
        if (services_ != nullptr && services_->render != nullptr) {
            services_->render->destroyLayer(layer_);
        }
        layer_ = 0;
    }
    if (native_ != nullptr) {
        native_->setInputSink(nullptr);
        native_->close();
        native_.reset();
    }
    events_.reset();
    services_ = nullptr;
    // 从析构进来的窗口已没有强引用：派发 Leave/Focus 事件会为根控件创建临时
    // `Ref<Widget>`，在引用计数为零时释放等于再次 `delete this`。析构路径只需清空状态。
    if (!destroying_) {
        router_.reset();
    }
    composer_.reset();
    // Closing unmounts the content, so no widget keeps a loaded flag it can no
    // longer honour.
    dialog_.reset();
    dialogReturnFocus_.reset();
    // 先让服务清理队列并回调以 `Cancelled` 结束；再静默摘掉窗口持有的消息条。
    owner_->closeSnackbarService();
    if (snackbar_ != nullptr) {
        const Ref<Snackbar> finished = std::move(snackbar_);
        snackbarDue_.reset();
        finished->complete(SnackbarResult::Cancelled);
    }
    snackbar_.reset();
    snackbarDue_.reset();
    detail::WidgetAccess::setChildren(*owner_, {});
    detail::WidgetAccess::setLoaded(*owner_, false);
    detail::notifyWindowClosed();
    // 唤醒等待方放最后：它恢复的调用方协程可能立刻释放这个窗口。
    finishModalDialog(result);
}

void Window::Impl::beginDialog(const Window* owner) {
    if (closed_) {
        throw Error{ErrorCode::InvalidHandle, "a closed window cannot be shown as a dialog"};
    }
    if (modal_) {
        throw Error{ErrorCode::InvalidArgument, "the window is already shown as a dialog"};
    }
    Window* target = owner != nullptr ? const_cast<Window*>(owner) : detail::activeWindow();
    if (target == owner_ || (target != nullptr && target->isClosed())) {
        target = nullptr;
    }
    modal_ = true;
    modalSignal_.reset();
    if (target != nullptr) {
        modalOwner_ = weakWindow(target);
        target->impl_->modalDialog_ = weakWindow(owner_);
        if (target->impl_->native_ != nullptr) {
            target->impl_->native_->setEnabled(false);
        }
    }
    try {
        owner_->show();
    } catch (...) {
        // 显示失败：撤销禁用与链接，别把所有者留在禁用状态。
        modal_ = false;
        if (const Ref<Window> targetWindow = modalOwner_.lock(); targetWindow != nullptr) {
            targetWindow->impl_->modalDialog_.reset();
            if (!targetWindow->isClosed() && targetWindow->impl_->native_ != nullptr) {
                targetWindow->impl_->native_->setEnabled(true);
            }
        }
        modalOwner_.reset();
        throw;
    }
}

void Window::Impl::finishModalDialog(DialogResult result) {
    if (!modal_) {
        return;
    }
    modal_ = false;
    const WeakRef<Window> owner = modalOwner_;
    modalOwner_.reset();
    if (const Ref<Window> ownerWindow = owner.lock(); ownerWindow != nullptr) {
        ownerWindow->impl_->modalDialog_.reset();
        if (!ownerWindow->isClosed() && ownerWindow->impl_->native_ != nullptr) {
            ownerWindow->impl_->native_->setEnabled(true);
        }
    }
    // 决定性的最后一步：恢复等待方。它可能立刻释放这个窗口，之后不能再碰任何成员。
    modalSignal_.complete(DialogOutcome{result, {}});
}

void Window::Impl::handleCloseRequested() {
    // The platform destroys the native window right after this callback, so only
    // the bookkeeping and GPU resources are released here.
    if (closed_) {
        return;
    }
    closed_ = true;
    visible_ = false;
    detail::closeOwnedWindows(*owner_);
    detail::unregisterWindow(*owner_);
    closeTooltipService();
    if (surface_ != 0) {
        if (services_ != nullptr && services_->render != nullptr) {
            services_->render->destroySurface(surface_);
        }
        surface_ = 0;
    }
    if (layer_ != 0) {
        if (services_ != nullptr && services_->render != nullptr) {
            services_->render->destroyLayer(layer_);
        }
        layer_ = 0;
    }
    dialog_.reset();
    dialogReturnFocus_.reset();
    owner_->closeSnackbarService();
    if (snackbar_ != nullptr) {
        const Ref<Snackbar> finished = std::move(snackbar_);
        snackbarDue_.reset();
        finished->complete(SnackbarResult::Cancelled);
    }
    snackbar_.reset();
    snackbarDue_.reset();
    detail::WidgetAccess::setChildren(*owner_, {});
    detail::WidgetAccess::setLoaded(*owner_, false);
    router_.reset();
    composer_.reset();
    detail::notifyWindowClosed();
    // 模态相关的收尾不能待在消息处理栈上（完成等待方可能销毁窗口、关闭别的窗口）：
    // 推到这条消息派发结束之后。`keep` 保证窗口活到那一刻。
    owner_->addRef();
    Ref<Window> keep(owner_);
    detail::postUiTask([keep = std::move(keep)]() mutable {
        Window::Impl* impl = keep->impl_.get();
        // 自己是模态对话框：用户关掉窗口按取消算。
        impl->finishModalDialog(DialogResult::Cancel);
        // 自己是所有者：挂在它上面的模态对话框以取消结束。
        if (const Ref<Window> dialog = impl->modalDialog_.lock(); dialog != nullptr) {
            impl->modalDialog_.reset();
            dialog->close(DialogResult::Cancel);
        }
    });
}

void Window::Impl::publishViewport() {
    if (native_ == nullptr) {
        return;
    }
    // 最大化/还原/最小化都会带来尺寸消息；先同步状态，标题栏的还原图标才能跟着换。
    syncState();
    // 分层窗口没有交换链，尺寸变化由下一次呈现自己重新建层（这里只需让布局失效）。
    if (services_ == nullptr || services_->render == nullptr ||
        (surface_ == 0 && layer_ == 0)) {
        return;
    }
    const Size client = native_->clientSize();
    // 最小化时客户区是 0：交换链不接受零尺寸，等恢复时再来。
    if (!(client.width > 0.0f) || !(client.height > 0.0f)) {
        viewportEmpty_ = true;
        return;
    }
    const bool resumedFromEmpty = std::exchange(viewportEmpty_, false);
    // 平台改了客户区：把真实尺寸写进属性，观察者与双向绑定因此能跟上；这次写入
    // 不能再反过来调用平台，否则用户拖动窗口会和 `setSize` 打架。
    const bool wasApplying = applyingPlatformSize_;
    applyingPlatformSize_ = true;
    owner_->setProperty(Window::ClientSizeProperty, client);
    applyingPlatformSize_ = wasApplying;
    detail::WidgetAccess::setDpiScale(*owner_, native_->dpiScale());
    if (resumedFromEmpty) {
        // 最小化期间不能提交新帧；恢复后即使客户区尺寸与最小化前相同，也要让内容
        // 重新录制并请求一帧，否则内存里的旧场景可能是空的，窗口会停在黑屏。
        invalidateContentPaint();
    }
    if (surface_ != 0) {
        services_->render->resizeSurface(surface_,
                                         toPixels(client.width, native_->dpiScale()),
                                         toPixels(client.height, native_->dpiScale()),
                                         native_->dpiScale());
    } else if (layer_ != 0) {
        // 浮层的离屏目标按像素尺寸分配：尺寸变了就换一块。
        services_->render->destroyLayer(layer_);
        const auto layer = services_->render->createLayer(toPixels(client.width, native_->dpiScale()),
                                                          toPixels(client.height, native_->dpiScale()),
                                                          native_->dpiScale());
        layer_ = layer ? *layer : 0;
    }
    // 视口立即更新，布局延后：拖动窗口时一秒钟会来几十封 WM_SIZE，逐封重排等于把 UI
    // 线程钉死在布局上。拖动期间只让一个计时器把"可以重排了"这件事送回来，永远用最新
    // 尺寸（latest-wins）；松手时再做一次完整布局。
    layoutPending_ = true;
    if (native_ == nullptr) {
        return;
    }
    if (!liveResize_) {
        native_->requestFrame();
        return;
    }
    const double sinceMs =
        std::chrono::duration<double, std::milli>(FrameClock::now() - lastLiveLayout_).count();
    const auto waitMs =
        static_cast<std::uint32_t>(sinceMs < kLiveRelayoutMs ? kLiveRelayoutMs - sinceMs : 0.0);
    native_->requestFrameAfter(waitMs);
}

void Window::Impl::syncState() {
    if (native_ == nullptr) {
        return;
    }
    WindowState next = state_;
    if (native_->isMinimized()) {
        next = WindowState::Minimized;
    } else if (native_->isMaximized()) {
        next = WindowState::Maximized;
    } else {
        next = WindowState::Normal;
    }
    if (next == state_) {
        return;
    }
    state_ = next;
    invalidateContentPaint();
}

void Window::Impl::setState(WindowState desired) {
    if (closed_) {
        return;
    }
    if (state_ != desired) {
        state_ = desired;
        invalidateContentPaint();
    }
    if (native_ == nullptr) {
        return;
    }
    switch (desired) {
    case WindowState::Minimized:
        native_->minimize();
        break;
    case WindowState::Maximized:
        native_->maximize();
        break;
    case WindowState::Normal:
        native_->restore();
        break;
    }
    syncState();
}

void Window::Impl::invalidateContentPaint() {
    if (owner_ != nullptr) {
        invalidateSubtreePaint(*owner_);
    }
}

void Window::Impl::invalidateContentLayout() {
    if (owner_ != nullptr) {
        invalidateSubtreeLayout(*owner_);
    }
}

void Window::Impl::setResizeSession(bool active) {
    if (liveResize_ == active) {
        return;
    }
    liveResize_ = active;
    if (active) {
        return;
    }
    // 拖动结束：把期间累积的尺寸变化一次性重排并呈现。
    layoutPending_ = true;
    produceFrame();
}

void Window::Impl::updateCursor() {
    if (closed_ || native_ == nullptr) {
        return;
    }
    // 悬停控件可能只是叶子，形状却由最近的表态祖先决定；没有悬停控件时回到箭头。
    const Widget* hovered = router_.hovered();
    const platform::CursorShape shape =
        toPlatform(hovered != nullptr ? hovered->effectiveCursor() : CursorShape::Arrow);
    if (shape == cursorShape_) {
        return;
    }
    cursorShape_ = shape;
    native_->setCursor(shape);
}

void Window::Impl::hoverChanged(Widget* hovered) {
    if (closed_ || destroying_) {
        return;
    }
    // 菜单开着的时候用户在看菜单：底下控件再弹提示条只会挡住它。
    if (menuPopup_ != nullptr && menuPopup_->isOpen()) {
        dismissTooltip();
        return;
    }
    if (TooltipService* service = tooltipService(); service != nullptr) {
        detail::TooltipAccess::hoverChanged(*service, *owner_, hovered);
    }
}

void Window::Impl::focusChanged(Widget* focused) {
    if (closed_ || destroying_) {
        return;
    }
    if (menuPopup_ != nullptr && menuPopup_->isOpen()) {
        dismissTooltip();
        return;
    }
    if (TooltipService* service = tooltipService(); service != nullptr) {
        detail::TooltipAccess::focusChanged(*service, *owner_, focused);
    }
}

void Window::Impl::pointerMoved() {
    if (closed_ || destroying_) {
        return;
    }
    if (TooltipService* service = tooltipService(); service != nullptr) {
        detail::TooltipAccess::pointerMoved(*service, *owner_, router_.hovered());
    }
}

TooltipService* Window::Impl::tooltipService() const noexcept {
    detail::HostServices* host = detail::hostServices();
    return host != nullptr ? host->tooltips : nullptr;
}

void Window::Impl::dismissTooltip() {
    if (TooltipService* service = tooltipService(); service != nullptr) {
        service->dismiss(*owner_);
    }
    hideTooltipPresentation();
}

void Window::Impl::showTooltipPresentation(const Widget& anchor, const TooltipOptions& options) {
    if (closed_ || native_ == nullptr || !visible_) {
        return;
    }
    if (tooltip_ == nullptr) {
        tooltip_ = Ref<Popup>(new Popup(*owner_));
        // 它不吃鼠标——否则指针"进入"提示条，下面的控件收到离开事件，刚弹出来的提示条会
        // 立刻被收起。逐像素透明：圆角、底色与阴影都由设计包的 `TooltipVisual` 画。
        tooltip_->ignoresPointer().transparent();
    }
    tooltip_->placement(options.placement)
        .gap(options.gap)
        .constrainToOwner(options.constrainToOwner);
    // 提示条的外观全在包里：这里只给一段文字，容器、阴影、字色与留白都由 `TooltipVisual`
    // 决定，`src/ui` 因此一个颜色令牌都不碰。
    tooltip_->content(Element(Tooltip(options.text)));
    tooltip_->showAt(anchor.boundsInRoot());
}

void Window::Impl::hideTooltipPresentation() {
    if (tooltip_ != nullptr && tooltip_->isOpen()) {
        tooltip_->hide();
    }
}

void Window::Impl::presentAttached(Widget& host, const Ref<Widget>& content, Point anchor,
                                   PopupPlacement placement) {
    if (content == nullptr) {
        return;
    }
    const Ref<Widget> openHost = menuHost_.lock();
    const bool sameHost = openHost != nullptr && openHost.get() == &host;
    // 同一个控件再来一次是"收起"。
    if (sameHost && menuPopup_ != nullptr && menuPopup_->isOpen()) {
        menuPopup_->hide();
        menuHost_.reset();
        return;
    }
    // 点击宿主时菜单已经先在那一下按下里收起了。这次激活是用户"把菜单关掉"的那一下，
    // 不能再打开——否则点两下菜单反而一直开着。
    if (sameHost && menuPopup_ != nullptr && !menuPopup_->isOpen() &&
        std::chrono::steady_clock::now() - menuDismissedAt_ < kMenuDismissGrace) {
        menuHost_.reset();
        menuDismissedAt_ = {};
        return;
    }
    if (menuPopup_ == nullptr) {
        menuPopup_ = Ref<Popup>(new Popup(*owner_));
        // 菜单不抢激活：抢了宿主窗口的标题栏就变灰、用户手里的焦点也跑了。键盘由宿主转给
        // 它（见 `deepestMenuWindow`）；剪影与阴影由内容自己画。提示条让位——菜单开着的时候
        // 用户已经在看菜单了。
        menuPopup_->gap(4.0f).transparent();
    }
    // 换了宿主：前一个宿主身上的浮层已经在屏幕上消失了，它也该知道（同一个宿主走到这里
    // 说明浮层本来就关着，不需要再通知一次）。
    if (openHost != nullptr && !sameHost) {
        notifyFlyoutChanged(openHost, false);
    }
    dismissTooltip();
    // 子菜单可能把同一个浮层改成零间距；这里恢复点击浮层的标准间距与本次方向。
    menuPopup_->placement(placement).gap(4.0f);
    menuPopup_->content(content);
    menuPopup_->showAt(Rect{anchor.x, anchor.y, 0.0f, 0.0f});
    menuHost_ = WeakRef<Widget>(detail::acquireWidget(&host));
    notifyFlyoutChanged(menuHost_.lock(), true);
    focusMenuContent();
}

void Window::Impl::presentFlyout(Widget& host) {
    const Ref<Widget> content = detail::WidgetAccess::flyoutForOpening(host);
    if (content == nullptr) {
        return;
    }
    const Rect box = host.boundsInRoot();
    // 默认从控件的**左下角**长出来：与触发器左对齐、贴在它下面。锚点取右下角会让
    // 菜单整个跑到触发器右边去，看起来像是开在了别处；其他方向只改锚点与摆放方向。
    const PopupPlacement placement = host.flyoutPlacement();
    Point anchor{box.x, box.bottom()};
    switch (placement) {
    case PopupPlacement::Below:
        break;
    case PopupPlacement::Above:
        anchor = Point{box.x, box.y};
        break;
    case PopupPlacement::Right:
        anchor = Point{box.x + box.width, box.y};
        break;
    case PopupPlacement::Left:
        anchor = Point{box.x, box.y};
        break;
    }
    presentAttached(host, content, anchor, placement);
}

void Window::Impl::presentContextMenu(Widget& host, const Ref<Widget>& menu) {
    const Rect box = host.boundsInRoot();
    // 键盘的"右键"没有指针位置：挂在控件左下角，与系统菜单的行为一致。
    presentAttached(host, menu, Point{box.x, box.bottom()});
}

void Window::Impl::hideAttached() {
    if (menuPopup_ != nullptr && menuPopup_->isOpen()) {
        menuPopup_->hide();
    }
    menuHost_.reset();
    menuDismissedAt_ = {};
}

void Window::Impl::showSubmenu(Widget& host, const Ref<Widget>& content, Rect anchor) {
    if (content == nullptr) {
        return;
    }
    if (menuPopup_ == nullptr) {
        menuPopup_ = Ref<Popup>(new Popup(*owner_));
        // 子菜单与菜单同一条路：不抢激活（键盘由宿主一路转下来）、剪影与阴影自绘。间距为
        // 0：下一级贴着卡片的边，跟系统菜单一样，中间不留缝。
        menuPopup_->transparent().gap(0.0f);
    }
    // 摆在行右侧：菜单的下一级从行尾长出来，跟系统菜单一样。
    menuPopup_->placement(PopupPlacement::Right);
    menuPopup_->content(content);
    menuPopup_->showAt(anchor);
    if (const Ref<Widget> openHost = menuHost_.lock();
        openHost != nullptr && openHost.get() != &host) {
        notifyFlyoutChanged(openHost, false);
    }
    menuHost_ = WeakRef<Widget>(detail::acquireWidget(&host));
    notifyFlyoutChanged(menuHost_.lock(), true);
    focusMenuContent();
}

Window::Impl* Window::Impl::deepestMenuWindow() {
    Impl* current = this;
    for (;;) {
        if (current->menuPopup_ == nullptr || !current->menuPopup_->isOpen()) {
            break;
        }
        Window* next = current->menuPopup_->window();
        if (next == nullptr || next->isClosed()) {
            break;
        }
        current = next->impl_.get();
    }
    return current == this ? nullptr : current;
}

void Window::Impl::dismissAttachedByPointer() {
    if (menuPopup_ == nullptr || !menuPopup_->isOpen()) {
        return;
    }
    menuPopup_->hide();
    // `menuHost_` 留着：同一次点击随后触发宿主激活时，`presentAttached` 靠它认出"这一下
    // 是关菜单的"，不是"再开一次"。
    menuDismissedAt_ = std::chrono::steady_clock::now();
}

void Window::Impl::focusMenuContent() {
    if (menuPopup_ == nullptr) {
        return;
    }
    Window* popup = menuPopup_->window();
    if (popup == nullptr || popup->isClosed()) {
        return;
    }
    // 同一份菜单再打开时内容根可能还"拿着"上一次的焦点，`focus()` 因此什么也不会做；先
    // 清掉，每次打开才会重新派发 `onFocusChanged`，菜单从同一状态起步（上一轮的展开记号
    // 与首行高亮都由它复位）。
    popup->impl_->router_.focus().clear();
    if (const Widget* root = detail::contentRoot(*popup); root != nullptr) {
        (void)popup->impl_->router_.focus().focus(*const_cast<Widget*>(root));
    }
    // 焦点落到菜单上会改写"当前行"（`initialHighlight` 指定的那一行，或首行），那是画面上
    // 的一层高亮：首帧在焦点之前就已经呈出去了，得再产一帧才看得见，否则要等第一次按键。
    popup->impl_->present();
}

void Window::Impl::hideSubmenu() {
    if (menuPopup_ != nullptr && menuPopup_->isOpen()) {
        menuPopup_->hide();
    }
    menuHost_.reset();
}

void Window::Impl::overlayDismissed(const Window& overlay) {
    if (menuPopup_ != nullptr && menuPopup_->window() == &overlay) {
        menuDismissedAt_ = std::chrono::steady_clock::now();
    }
}

void Window::Impl::overlayHidden(const Window& overlay) {
    if (menuPopup_ != nullptr && menuPopup_->window() == &overlay) {
        // `menuHost_` 留着：同一次点击的"收起"语义（`presentAttached` 的宽限期）还要靠它。
        notifyFlyoutChanged(menuHost_.lock(), false);
    }
}

void Window::Impl::notifyFlyoutChanged(const Ref<Widget>& host, bool open) {
    if (host != nullptr) {
        detail::WidgetAccess::flyoutChanged(*host, open);
    }
}

bool Window::Impl::openAttached(Point point) {
    const HitTestResult hit = owner_->hitTest(point);
    if (hit.target == nullptr) {
        return false;
    }
    // 命中点所在控件没有菜单就问父控件：把菜单挂在容器上也能覆盖整片区域。每一层都问
    // "此刻要开什么菜单"——菜单可能按当下状态现建（文本框的默认右键菜单就是）。
    Widget* host = hit.target.get();
    Ref<Widget> menu;
    while (host != nullptr) {
        menu = detail::WidgetAccess::contextMenuForOpening(*host);
        if (menu != nullptr) {
            break;
        }
        host = host->parent();
    }
    if (host == nullptr) {
        return false;
    }
    presentAttached(*host, menu, point);
    return menuPopup_ != nullptr && menuPopup_->isOpen();
}

void Window::Impl::applyLayout() {
    if (native_ == nullptr) {
        return;
    }
    layoutPending_ = false;
    const Size client = native_->clientSize();
    detail::LayoutAccess::layoutInPlace(*owner_, client, native_->dpiScale());
    // 首帧与内容挂载要立刻看到画面，否则窗口会先黑一下。
    present(true);
}

void Window::Impl::requestFrameAfter(std::chrono::milliseconds delay) {
    if (native_ == nullptr || delay <= std::chrono::milliseconds::zero()) {
        return;
    }
    const auto count = static_cast<std::uint64_t>(delay.count());
    native_->requestFrameAfter(static_cast<std::uint32_t>((std::min)(
        count, static_cast<std::uint64_t>((std::numeric_limits<std::uint32_t>::max)()))));
}

void Window::Impl::produceFrame() {
    if (closed_) {
        return;
    }
    // 消息条到点了：先开始收起过渡，过渡归零后由 Snackbar 回调摘除。
    if (snackbarDue_.has_value() && FrameClock::now() >= *snackbarDue_) {
        snackbarDue_.reset();
        dismissSnackbar(SnackbarResult::TimedOut);
    }
    // 提示条服务到点了：它有自己的窗口，不参与本窗口的布局，先弹出来再说。
    if (TooltipService* service = tooltipService(); service != nullptr) {
        detail::TooltipAccess::tickWindow(*service, *owner_, FrameClock::now());
    }
    // 拖动窗口期间重排要限频：一帧布局 + 场景重建约 15–30 ms，逐封 WM_SIZE 都做等于
    // 把 UI 线程钉死。节流到大约每 `kLiveRelayoutMs` 一次，永远用最新尺寸（latest-wins），
    // 其余帧让渲染线程按新视口重放上一帧。
    if (liveResize_ && layoutPending_) {
        const FrameTimePoint now = FrameClock::now();
        const double sinceMs =
            std::chrono::duration<double, std::milli>(now - lastLiveLayout_).count();
        if (sinceMs < kLiveRelayoutMs) {
            // 还没到时间：把剩余的等待交给计时器（`publishViewport()` 也会续一次）。
            if (native_ != nullptr) {
                native_->requestFrameAfter(
                    static_cast<std::uint32_t>(kLiveRelayoutMs - sinceMs) + 1);
            }
            return;
        }
        lastLiveLayout_ = now;
    }
    // 帧循环：先补上被合并的布局，再推进动画，最后按脏标记决定要不要真的出帧。
    // 动画只吃真实时间差：呈现本身由 vsync 节拍，因此不需要定时器，也不需要写死帧率。
    const FrameTimePoint frameTime = FrameClock::now();
    const anim::Duration delta =
        lastAnimationTick_.has_value()
            ? std::chrono::duration_cast<anim::Duration>(frameTime - *lastAnimationTick_)
            : anim::Duration{0};
    lastAnimationTick_ = frameTime;
    // 泵在空闲时不产帧，因此这段时间差可能很大（几百毫秒）。按真实差值推进会让新起的
    // 过渡直接跨到终点，所以按两帧上限截断：慢一帧，好过跳变。
    anim::Duration step = delta;
    if (step > kMaxAnimationStep) {
        step = kMaxAnimationStep;
    }
    animations_.advance(step);
    // 服务托管的消息条把驻留计时放在出现过渡完成之后：动画推进完再问一次。
    owner_->tickSnackbarService();
    if (layoutPending_) {
        const Size pendingClient = native_ != nullptr ? native_->clientSize() : Size{};
        if (native_ != nullptr &&
            (!(pendingClient.width > 0.0f) || !(pendingClient.height > 0.0f))) {
            // 最小化期间不拿空视口布局；标记留着，恢复后的第一帧再重排。
            return;
        }
        layoutPending_ = false;
        const Size client = pendingClient;
        const FrameTimePoint layoutStart = FrameClock::now();
        const LayoutStats stats =
            detail::LayoutAccess::layoutInPlace(*owner_, client, native_->dpiScale());
        const double layoutMs =
            std::chrono::duration<double, std::milli>(FrameClock::now() - layoutStart).count();
        jewel::log(jewel::LogLevel::Debug,
                   "layout: " + std::to_string(layoutMs) + " ms, inputNodes=" +
                       std::to_string(stats.nodes) + " measured=" + std::to_string(stats.measured) +
                       " reused=" + std::to_string(stats.reused) + " size=" +
                       std::to_string(client.width) + "x" + std::to_string(client.height));
    }
    const bool framePending = present();
    if (animations_.activeCount() == 0) {
        lastAnimationTick_.reset();
    }
    scheduleWake(framePending);
}

void Window::Impl::scheduleWake(bool framePending) {
    if (native_ == nullptr) {
        return;
    }
    // 动画节拍、消息条存留与提示条计时共用同一个平台定时器：取最早的那个，否则后一次
    // `requestFrameAfter` 会把更早的叫醒覆盖掉。
    std::optional<std::uint32_t> wakeDelay;
    const auto merge = [&wakeDelay](std::chrono::milliseconds delay) {
        const auto count = static_cast<std::uint64_t>((std::max)(delay.count(), std::int64_t{1}));
        const auto clamped = static_cast<std::uint32_t>((std::min)(
            count, static_cast<std::uint64_t>((std::numeric_limits<std::uint32_t>::max)())));
        if (!wakeDelay.has_value() || clamped < *wakeDelay) {
            wakeDelay = clamped;
        }
    };
    // 正常表面已把新场景交给渲染线程：呈现完成后它会请求下一帧，由 vsync 驱动动画。
    // 只有同步呈现（透明浮层、waitForFrame）或这一帧没有脏内容可提交时才用定时器兜底。
    if (animations_.activeCount() > 0 && !framePending) {
        merge(std::chrono::milliseconds(kAnimationTickMs));
    }
    if (const std::optional<std::chrono::milliseconds> snackbarWake =
            owner_->snackbarWakeDelay();
        snackbarWake.has_value()) {
        merge(*snackbarWake);
    }
    if (TooltipService* service = tooltipService(); service != nullptr) {
        if (const std::optional<std::chrono::milliseconds> tooltipWake =
                detail::TooltipAccess::nextWake(*service, *owner_);
            tooltipWake.has_value()) {
            merge(*tooltipWake);
        }
    }
    if (wakeDelay.has_value()) {
        native_->requestFrameAfter(*wakeDelay);
    }
}

void Window::Impl::closeTooltipService() {
    if (TooltipService* service = tooltipService(); service != nullptr) {
        detail::TooltipAccess::windowClosing(*service, *owner_);
    }
    hideTooltipPresentation();
    tooltip_.reset();
}

bool Window::Impl::present(bool waitForFrame) {
    // 普通窗口要交换链，透明浮层要的是离屏表面：两者都没有就说明窗口还没准备好。
    if (closed_ || (surface_ == 0 && layer_ == 0) || native_ == nullptr ||
        services_ == nullptr || services_->render == nullptr) {
        return false;
    }
    const Size client = native_->clientSize();
    // 最小化时客户区为空：此时既不能布局也不能提交空视口的场景，等恢复后的帧再来。
    // 必须在取走脏标记之前返回，恢复时那一帧才会继续产出内容。
    if (!(client.width > 0.0f) || !(client.height > 0.0f)) {
        return false;
    }
    // 控件树自上次呈现以来没有任何变化时不产出新帧：鼠标在控件内移动这类事件因此
    // 不会去抢动画的帧。
    const bool dirty = detail::WidgetAccess::takeFrameRequest(*owner_);
    if (!dirty && !waitForFrame) {
        return false;
    }
    // A component that asked for a rebuild (a command or a state change) produces a new
    // subtree here; the layout has to run again before the frame is composed. A control
    // that changed its own desired size (text, font, spacing) only sets the dirty flag,
    // so the same pass covers it.
    const Ref<Widget>& view = owner_->contentView();
    const bool rebuilt = view != nullptr && reconciler_.mountHosted(*view).changed();
    // 嵌套的组件（重复器按数据源重建行、列表项自己改状态）不在宿主视图上，因此整棵树
    // 要走一遍"有没有人请求重建"。这一趟只在真要出帧时做，代价与随后的布局同阶。
    const bool pumped = reconciler_.pumpRebuilds(*owner_).changed();
    if (rebuilt || pumped || detail::WidgetAccess::layoutRequested(*owner_)) {
        detail::LayoutAccess::layoutInPlace(*owner_, client, native_->dpiScale());
    }
    detail::SceneBuildOptions options;
    options.viewport = Size{client.width, client.height};
    options.dpiScale = native_->dpiScale();
    options.epoch = surface_;
    // 普通窗口跨帧保留场景纹理；透明浮层每次都整帧读回。
    options.incrementalDamage = !options_.transparent;
    // 窗口自己画背景：主题的表面色，因此没有铺满客户区的内容仍然落在应用的底色上，而不是
    // 渲染器的默认清除色。渲染器按表面保存清除色，所以它设在服务上、不随场景传递。
    const Color surfaceColor = owner_->theme().color(style::ColorRole::Surface);
    // 分层窗口这时的清屏色是全零（见 `detail::clearColorFor`）：它既是"完全透明"，也是
    // 预乘表示下唯一不会把系统合成带偏的底色。
    const render::ClearColor clearColor = detail::clearColorFor(surfaceColor, options_.transparent);
    if (!options_.transparent && clearColor_ != clearColor) {
        clearColor_ = clearColor;
        services_->render->setClearColor(surface_, clearColor);
    }
    options.clearColor = clearColor;
    if (composer_ == nullptr) {
        return false;
    }
    const render::SceneSnapshot scene = composer_->build(*owner_, options);
    if (options_.transparent) {
        // 分层窗口：渲染线程画完把预乘 BGRA 读回来，再由平台交给系统合成。同步等待是
        // 刻意的——浮层是静态的小块内容，等一帧比引入第二套异步管线省事。
        const Result<std::vector<std::uint8_t>> pixels =
            services_->render->renderLayer(layer_, scene);
        if (!pixels) {
            jewel::log(LogLevel::Warning, "layer present failed: " + pixels.error().message);
            return false;
        }
        native_->presentBitmap(*pixels,
                               toPixels(client.width, native_->dpiScale()),
                               toPixels(client.height, native_->dpiScale()));
        return false;
    }
    if (waitForFrame) {
        services_->render->renderOnce(surface_, scene);
        return false;
    }
    // 只提交就返回：渲染线程按 vsync 呈现，UI 线程继续处理输入与下一帧。
    services_->render->submitScene(surface_, scene);
    return true;
}

void Window::Impl::applyContent() {
    if (native_ == nullptr) {
        return;
    }
    mountContent();
    // 按内容定尺寸的窗口（浮层）换内容就得跟着换尺寸：提示条从一条短句换成一段长文时，
    // 窗口必须变高变宽，否则后设的内容会被上一份内容的尺寸裁掉。
    resizeToContent();
    applyLayout();
}

void Window::Impl::resizeToContent() {
    if (native_ == nullptr || !options_.sizeToContent) {
        return;
    }
    const Rect area = native_->display().workArea;
    const Size wanted = contentExtent(area);
    const Size current = owner_->clientSizeValue();
    // 量出来的和现在一样就不打扰平台：改尺寸会触发 WM_SIZE 与重排。
    if (std::abs(wanted.width - current.width) < 0.5f &&
        std::abs(wanted.height - current.height) < 0.5f) {
        return;
    }
    native_->setSize(wanted);
}

Size Window::Impl::contentExtent(Rect area) const {
    // 上限取屏幕工作区与配置的最大尺寸里小的那个——需要换行的内容必须在这里就看到真实的
    // 行宽约束，否则一段长文本会先按整屏宽度排成一行，再被裁掉。
    const float limitWidth =
        options_.maxWidth > 0.0f ? (std::min)(options_.maxWidth, area.width) : area.width;
    const float limitHeight =
        options_.maxHeight > 0.0f ? (std::min)(options_.maxHeight, area.height) : area.height;
    const float unboundedHeight = limitHeight > 0.0f ? limitHeight : kUnbounded;
    // 量两趟：先按"不限宽"问内容自然要多宽，超过上限才按上限重排。只量一趟会得到上限宽度
    // ——会换行的文本接受给出的宽度并把它占满，于是所有浮层都一样宽。
    const Size natural = detail::measureWidget(*owner_, Size{kUnbounded, unboundedHeight});
    const Size wanted =
        (!(limitWidth > 0.0f) || natural.width <= limitWidth)
            ? natural
            : detail::measureWidget(*owner_, Size{limitWidth, unboundedHeight});
    // 向上取到整设备像素：平台按四舍五入换算 DIP→像素，418.11 会落成 418，内容于是比量
    // 的时候窄了一点，本来一行的字就折到第二行、还被窗口高度裁掉。
    const float scale = owner_->dpiScale();
    const float s = scale > 0.0f ? scale : 1.0f;
    return Size{std::ceil(wanted.width * s) / s, std::ceil(wanted.height * s) / s};
}

Window::Window(WindowOptions options) : Window(std::move(options), Dispatcher::current()) {}

Window::Window(WindowOptions options, Dispatcher& dispatcher)
    : ContentControl(dispatcher), impl_(std::make_unique<Impl>(this, std::move(options))) {
    // 窗口自己是控件树的宿主，不是控件：它一旦进了 Tab 链，第一下 Tab 就落在看不见的
    // 根上，真正的第一个控件要按第二次才拿到焦点。
    focusable(false);
}

Window::~Window() {
    if (impl_ != nullptr && !impl_->closed_) {
        // 引用计数已经归零：销毁过程中的路由/通知不能再创建指向自身的 `Ref<Window>`
        // （否则 `addRef()` 后释放会再次触发析构）。
        impl_->destroying_ = true;
        impl_->closeNow(DialogResult::None);
    }
}

Window& Window::show() {
    impl_->show();
    return *this;
}

Task<DialogOutcome> Window::showDialogAsync(const Window* owner) {
    impl_->beginDialog(owner);
    return waitForDialogOutcome(impl_->modalSignal_);
}

Window& Window::prepare() {
    impl_->prepare();
    return *this;
}

void Window::hide() {
    impl_->hide();
}

void Window::close(DialogResult result) {
    // 关闭可能延后到消息派发结束（事件回调里关窗口），也可能在完成模态任务时恢复
    // 调用方协程——那份协程可能释放最后一个引用。这里先给自己留一份，函数返回前不发丧。
    addRef();
    const Ref<Window> keep(this);
    impl_->close(result);
}

bool Window::isVisible() const {
    return impl_->visible_;
}

bool Window::isClosed() const {
    return impl_->closed_;
}

bool Window::isActive() const {
    return detail::activeWindow() == this;
}

bool Window::isOverlay() const noexcept { return impl_->options_.owner != nullptr; }

void Window::showFlyout(Widget& host) { impl_->presentFlyout(host); }

void Window::showContextMenu(Widget& host) {
    impl_->presentContextMenu(host, detail::WidgetAccess::contextMenuForOpening(host));
}

void Window::hideFlyout() { impl_->hideAttached(); }

void Window::showSubmenu(Widget& host, const Ref<Widget>& content, Rect anchor) {
    impl_->showSubmenu(host, content, anchor);
}

void Window::hideSubmenu() { impl_->hideSubmenu(); }

bool Window::isSubmenuOpen() const noexcept {
    return impl_->menuPopup_ != nullptr && impl_->menuPopup_->isOpen();
}

void Window::presentDialog(Ref<Dialog> dialog) { impl_->presentDialog(std::move(dialog)); }

void Window::closeDialog(DialogResult result) { impl_->closeDialog(result); }

bool Window::isDialogOpen() const noexcept { return impl_->isDialogOpen(); }

Dialog* Window::currentDialog() const noexcept { return impl_->currentDialog(); }

void Window::showSnackbar(Ref<Snackbar> snackbar) { impl_->showSnackbar(std::move(snackbar)); }

void Window::dismissSnackbar(SnackbarResult result) { impl_->dismissSnackbar(result); }

bool Window::isSnackbarOpen() const noexcept { return impl_->isSnackbarOpen(); }

Snackbar* Window::currentSnackbar() const noexcept { return impl_->currentSnackbar(); }

void Window::detachSnackbarNow(Snackbar* snackbar) { impl_->detachSnackbarNow(snackbar); }

void Window::bindSnackbarService(SnackbarService* service) {
    impl_->setSnackbarService(service);
}

void Window::tickSnackbarService() {
    SnackbarService* service = impl_->snackbarService();
    if (service != nullptr) {
        service->tickWindow(*this, FrameClock::now());
    }
}

void Window::closeSnackbarService() {
    SnackbarService* service = impl_->snackbarService();
    if (service != nullptr) {
        impl_->setSnackbarService(nullptr);
        service->windowClosing(*this);
    }
}

void Window::requestSnackbarFrame(std::chrono::milliseconds delay) {
    impl_->requestFrameAfter(delay);
}

std::optional<std::chrono::milliseconds> Window::snackbarWakeDelay() const {
    SnackbarService* service = impl_->snackbarService();
    if (service == nullptr) {
        return std::nullopt;
    }
    return service->nextWake(*this);
}

void Window::showTooltipPresentation(const Widget& anchor, const TooltipOptions& options) {
    impl_->showTooltipPresentation(anchor, options);
}

void Window::hideTooltipPresentation() { impl_->hideTooltipPresentation(); }

void Window::scheduleTooltipWake() { impl_->scheduleWake(); }

const WindowOptions& Window::options() const noexcept {
    return impl_->options_;
}

Window& Window::title(std::string value) {
    setProperty(TitleProperty, std::move(value));
    return *this;
}

const std::string& Window::title() const {
    return impl_->options_.title;
}

Window& Window::resize(float width, float height) {
    setProperty(ClientSizeProperty, Size{width, height});
    return *this;
}

float Window::width() const {
    return impl_->options_.width;
}

float Window::height() const {
    return impl_->options_.height;
}

Window& Window::position(Point value) {
    impl_->options_.position = value;
    if (impl_->native_ != nullptr) {
        impl_->native_->setPosition(value);
    }
    return *this;
}

Point Window::position() const {
    if (impl_->native_ != nullptr) {
        return impl_->native_->position();
    }
    return impl_->options_.position.value_or(Point{});
}

Rect Window::workArea() const {
    if (impl_->native_ != nullptr) {
        return impl_->native_->display().workArea;
    }
    return {};
}

void Window::drag() {
    if (impl_->native_ != nullptr && !impl_->closed_) {
        impl_->native_->beginDrag();
    }
}

void Window::minimize() { impl_->setState(WindowState::Minimized); }

void Window::maximize() { impl_->setState(WindowState::Maximized); }

void Window::restore() { impl_->setState(WindowState::Normal); }

void Window::toggleMaximize() {
    impl_->syncState();
    impl_->setState(impl_->state_ == WindowState::Maximized ? WindowState::Normal
                                                            : WindowState::Maximized);
}

WindowState Window::state() const noexcept { return impl_->state_; }

bool Window::isMaximized() const noexcept { return impl_->state_ == WindowState::Maximized; }

bool Window::isMinimized() const noexcept { return impl_->state_ == WindowState::Minimized; }

void Window::showSystemMenu(Point screenPosition) {
    if (impl_->native_ != nullptr && !impl_->closed_) {
        impl_->native_->showSystemMenu(screenPosition);
    }
}

bool Window::layoutPending() const {
    return impl_->layoutPending_;
}

WindowCapabilities Window::capabilities() const {
    if (impl_->native_ != nullptr) {
        return fromPlatform(impl_->native_->capabilities());
    }
    // 还没有原生窗口时按当前系统探测一次，界面可以据此决定露出哪些外观选项。
    if (detail::HostServices* services = detail::hostServices();
        services != nullptr && services->platform != nullptr) {
        return fromPlatform(services->platform->capabilities());
    }
    return {};
}

void Window::setCornerPreference(WindowCornerPreference preference) {
    impl_->options_.corner = preference;
    if (impl_->native_ != nullptr) {
        impl_->native_->setCornerPreference(toPlatform(preference));
    }
}

void Window::setBackdrop(WindowBackdrop backdrop) {
    impl_->options_.backdrop = backdrop;
    if (impl_->native_ != nullptr) {
        impl_->native_->setBackdrop(toPlatform(backdrop));
    }
}

void Window::setBorderColor(std::optional<Color> color) {
    impl_->options_.borderColor = color;
    if (impl_->native_ != nullptr) {
        impl_->native_->setBorderColor(color.has_value() ? argbOf(*color) : 0u, color.has_value());
    }
}

void Window::setDarkTitleBar(bool dark) {
    impl_->options_.darkTitleBar = dark;
    if (impl_->native_ != nullptr) {
        impl_->native_->setDarkTitleBar(dark);
    }
}

void Window::writeTitle(std::string value) {
    if (impl_->options_.title == value) {
        return;
    }
    impl_->options_.title = std::move(value);
    if (impl_->native_ != nullptr) {
        impl_->native_->setTitle(impl_->options_.title);
    }
    // 自绘标题栏在自身标题为空时跟随窗口标题：标题变了要让它们重新测量与绘制。
    impl_->invalidateContentLayout();
}

std::string Window::titleValue() const {
    return impl_->options_.title;
}

void Window::writeClientSize(Size value) {
    Impl& impl = *impl_;
    if (impl.options_.width == value.width && impl.options_.height == value.height) {
        return;
    }
    impl.options_.width = value.width;
    impl.options_.height = value.height;
    // 客户区是根布局的约束：无论这个值来自用户还是平台，下一次布局都要重新测量。
    invalidateMeasure();
    if (impl.applyingPlatformSize_) {
        // 值来自平台：不要再回写平台，否则用户拖动窗口会和 `setSize` 打架。
        return;
    }
    if (impl.native_ == nullptr) {
        return;
    }
    impl.native_->setSize(value);
    // 平台可能按最小尺寸或 DPI 取整调整，`publishViewport()` 会把真实值写回属性。
    impl.publishViewport();
}

Size Window::clientSizeValue() const {
    return Size{impl_->options_.width, impl_->options_.height};
}

void Window::collectProperties(std::vector<PropertyEntry>& properties) const {
    ContentControl::collectProperties(properties);
    detail::snapshotProperties(*this, properties, TitleProperty, ClientSizeProperty);
}

void Window::onContentChanged() {
    impl_->applyContent();
}

TypeId Window::typeId() const noexcept {
    return typeIdOf<Window>();
}

anim::AnimationScheduler* Window::animationScheduler() {
    return &impl_->animations_;
}

void Window::reportImeCaret(Rect rect) {
    if (impl_->native_ != nullptr) {
        impl_->native_->setImeCaretRect(rect);
    }
}

namespace detail {

namespace {

// 一条消息派发之后最多抽取的调度器任务数：后台突发大量投递时让输入与帧消息先过一轮，
// 剩余工作由 `Dispatcher` 的下一次唤醒带回来。
constexpr std::size_t kDispatcherTaskBudget = 1024;

} // namespace

void presentDirtyWindows() {
    // 呈现可能触发延迟关闭或回调，先复制窗口表，避免迭代注册表时被修改。
    const std::vector<Window*> windows(openWindows().begin(), openWindows().end());
    for (Window* window : windows) {
        if (window == nullptr || window->isClosed() || !window->isVisible()) {
            continue;
        }
        window->impl_->present();
    }
}

void pumpDispatcherTasks() {
    Dispatcher* dispatcher = Dispatcher::tryCurrent();
    if (dispatcher == nullptr) {
        return;
    }
    dispatcher->runPending(kDispatcherTaskBudget);
    presentDirtyWindows();
}

render::ClearColor clearColorFor(Color surface, bool transparent) {
    render::ClearColor color{surface.r, surface.g, surface.b, 1.0f};
    if (transparent) {
        // 全零是预乘表示里的"完全透明"；表面色留着任何分量都会被系统当成"要加上的光"。
        color = render::ClearColor{};
        color.a = 0.0f;
    }
    return color;
}

} // namespace detail

} // namespace jewel
