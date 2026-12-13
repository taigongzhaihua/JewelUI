#include <jewel/core/frame_clock.hpp>
#include <jewel/style/color_role.hpp>
#include <jewel/style/theme.hpp>
#include <jewel/ui/application.hpp>
#include <jewel/ui/layout.hpp>
#include <jewel/ui/window.hpp>

#include <chrono>
#include <limits>
#include <optional>
#include <platform/api/platform.hpp>
#include <utility>
#include <vector>
#include "ui/internal.hpp"
#include "ui/reconciler.hpp"
#include "ui/render_service.hpp"
#include "ui/scene_builder.hpp"
#include "ui/widget_internal.hpp"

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

} // namespace

class Window::Impl {
public:
    explicit Impl(Window* owner, WindowOptions options)
        : owner_(owner), options_(std::move(options)), router_(*owner) {
        // 动画靠帧循环推进，而帧只在有人请求时才产出：新动画一开始就把下一拍排上，
        // 否则控件已经把偏移写好了，却要等别的输入（悬停变化之类）带来一帧才看得见。
        animations_.onAnimationStarted([this] {
            if (native_ != nullptr) {
                native_->requestFrameAfter(kAnimationTickMs);
            }
        });
    }

    // 把平台事件转换为 Window/注册表/渲染器动作。与所属窗口一起位于 UI 线程。
    class Events final : public platform::IInputSink {
    public:
        explicit Events(Impl& owner) : owner_(owner) {}

        void onPointerEvent(const platform::PointerEvent& event) override {
            switch (event.action) {
            case PointerAction::Down:
                owner_.router_.pointerDown(event.position, event.button, event.modifiers);
                break;
            case PointerAction::Up:
                owner_.router_.pointerUp(event.position, event.button, event.modifiers);
                break;
            case PointerAction::Move:
                owner_.router_.pointerMove(event.position, event.modifiers);
                break;
            case PointerAction::Wheel:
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
            // 悬停控件可能换了，因此指针形状跟着走（平台只认形状，颜色与大小归系统）。
            owner_.updateCursor();
            owner_.present();
        }

        void onKeyEvent(const platform::KeyEvent& event) override {
            if (event.action == KeyAction::Down) {
                owner_.router_.keyDown(event.code, event.modifiers, event.repeat);
            } else {
                owner_.router_.keyUp(event.code, event.modifiers);
            }
            owner_.present();
        }

        void onTextEvent(const platform::TextEvent& event) override {
            if (event.composition) {
                owner_.router_.textComposition(event.text);
            } else {
                owner_.router_.textInput(event.text);
            }
            owner_.present();
        }

        void onFocusEvent(const platform::FocusEvent& event) override {
            if (event.focused) {
                if (owner_.options_.activatesOnShow) {
                    detail::setActiveWindow(owner_.owner_);
                }
            } else if (detail::activeWindow() == owner_.owner_) {
                detail::setActiveWindow(nullptr);
                // Losing activation drops hover and capture; focus is logical and
                // survives a window switch.
                owner_.router_.reset();
            }
            owner_.present();
        }

        void onDpiChanged(float) override { owner_.publishViewport(); }

        void onResized(Size) override { owner_.publishViewport(); }

        void onCloseRequested() override { owner_.handleCloseRequested(); }

        void onResizeSession(bool active) override { owner_.setResizeSession(active); }

        void onFrameTick() override { owner_.produceFrame(); }

    private:
        Impl& owner_;
    };

    void show();
    void prepare();
    void hide();
    void close();
    void handleCloseRequested();
    void publishViewport();
    // 交互式缩放的开始与结束：拖动期间布局按固定间隔节流，松手时补一次完整布局。
    void setResizeSession(bool active);
    // 产出一帧：先补上被合并的布局，再按脏标记决定要不要提交。
    void produceFrame();
    // 绘制控件树并交给渲染线程。
    //
    // 默认只提交就返回（渲染线程按 vsync 呈现，UI 线程不被阻塞）；`waitForFrame`
    // 为真时等到这一帧被编码并呈现，首帧与内容挂载用它避免闪一下旧画面。
    void present(bool waitForFrame = false);
    // 把内容挂载为窗口的唯一子控件；只有窗口存在后才有意义，因为此前无法布局。
    void mountContent();
    // 挂载内容并按当前客户区尺寸执行一次同步布局。
    void applyContent();
    // 按当前客户区尺寸执行一次同步布局。
    void applyLayout();
    // 把悬停控件的指针形状交给平台；形状没变时不做任何事。
    void updateCursor();

    Window* owner_ = nullptr;
    WindowOptions options_;
    detail::Reconciler reconciler_;
    LayoutEngine layout_;
    detail::SceneComposer composer_;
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
    // 最后推送给渲染服务的清除色；服务每次调用都会排队一条命令，因此仅在主题
    // 变化时重新发送。
    std::optional<render::ClearColor> clearColor_;
    // 客户区尺寸变了但还没重排：帧循环把期间的所有变化合成为一次布局。
    bool layoutPending_ = false;
    // 正在拖窗口边框：期间的布局按 `kLiveRelayoutMs` 节流。
    bool liveResize_ = false;
    // 拖动期间上一次真正重排的时刻。
    FrameTimePoint lastLiveLayout_{};
    bool visible_ = false;
    bool closed_ = false;
    // 正在把平台报告的尺寸写进属性：写入器不要回写平台。
    bool applyingPlatformSize_ = false;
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

    platform::WindowDesc desc;
    desc.title = options_.title;
    desc.size = {options_.width, options_.height};
    desc.minSize = {options_.minWidth, options_.minHeight};
    desc.mode = toPlatform(options_.mode);
    desc.resizable = options_.resizable;
    desc.centered = options_.centered;
    desc.position = options_.position;
    desc.activatesOnShow = options_.activatesOnShow;
    if (options_.owner != nullptr && options_.owner->impl_->native_ != nullptr) {
        // 浮层的归属只在创建那一刻交给系统：之后两边各管各的生命周期，由
        // `closeOwnedWindows()` 保证一起结束。
        desc.owner = options_.owner->impl_->native_->nativeHandle();
    }

    std::unique_ptr<platform::IWindow> native = services_->platform->createWindow(desc);
    if (!native) {
        throw Error{ErrorCode::Internal, "the platform could not create the window"};
    }
    // 外观项在窗口创建后立刻应用：它们只影响 DWM，不影响这个窗口能不能用。
    native->setCornerPreference(toPlatform(options_.corner));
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
        // 浮层按内容定尺寸：提示条不该带一片空白，菜单也不该被裁掉。上限取屏幕工作区，
        // 因此长文本会在屏幕宽度处换行，而不是长成一条缝。
        const Rect area = native->display().workArea;
        const Size wanted = detail::measureWidget(
            *owner_, Size{area.width > 0.0f ? area.width : kUnbounded,
                          area.height > 0.0f ? area.height : kUnbounded});
        native->setSize(wanted);
    }

    const Size client = native->clientSize();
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
    native_ = std::move(native);
    // 平台可能按 DPI 取整调整了请求尺寸：把真实客户区写进属性，但不回写平台。
    applyingPlatformSize_ = true;
    owner_->setProperty(Window::ClientSizeKey, native_->clientSize());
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
    native_->show();
    visible_ = true;
    detail::registerWindow(*owner_);
    if (options_.activatesOnShow) {
        // 浮层不抢"活动窗口"：它出现时用户还在原来那个窗口里打字。
        detail::setActiveWindow(owner_);
    }
}

void Window::Impl::mountContent() {
    const Ref<Widget>& view = owner_->contentView();
    if (view != nullptr) {
        detail::WidgetAccess::setLoaded(*view, true);
        std::vector<Ref<Widget>> children;
        children.push_back(view);
        detail::WidgetAccess::setChildren(*owner_, std::move(children));
        // A component among the hosted views has to produce its subtree before the first
        // frame; element reconciliation is not involved on this path.
        reconciler_.mountHosted(*view);
    } else {
        reconciler_.reconcileChild(owner_->content(), *owner_);
    }
}

void Window::Impl::hide() {
    if (native_ != nullptr) {
        native_->hide();
    }
    visible_ = false;
}

void Window::Impl::close() {
    if (closed_) {
        return;
    }
    closed_ = true;
    visible_ = false;
    // 浮层随归属窗口结束：先关它们，注册表与"还有几个独立窗口"的计数在下面那步
    // 才算得对。
    detail::closeOwnedWindows(*owner_);
    detail::unregisterWindow(*owner_);
    if (surface_ != 0) {
        if (services_ != nullptr && services_->render != nullptr) {
            services_->render->destroySurface(surface_);
        }
        surface_ = 0;
    }
    if (native_ != nullptr) {
        native_->setInputSink(nullptr);
        native_->close();
        native_.reset();
    }
    events_.reset();
    services_ = nullptr;
    router_.reset();
    // Closing unmounts the content, so no widget keeps a loaded flag it can no
    // longer honour.
    detail::WidgetAccess::setChildren(*owner_, {});
    detail::WidgetAccess::setLoaded(*owner_, false);
    detail::notifyWindowClosed();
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
    if (surface_ != 0) {
        if (services_ != nullptr && services_->render != nullptr) {
            services_->render->destroySurface(surface_);
        }
        surface_ = 0;
    }
    detail::WidgetAccess::setChildren(*owner_, {});
    detail::WidgetAccess::setLoaded(*owner_, false);
    router_.reset();
    detail::notifyWindowClosed();
}

void Window::Impl::publishViewport() {
    if (surface_ == 0 || native_ == nullptr || services_ == nullptr ||
        services_->render == nullptr) {
        return;
    }
    const Size client = native_->clientSize();
    // 最小化时客户区是 0：交换链不接受零尺寸，等恢复时再来。
    if (!(client.width > 0.0f) || !(client.height > 0.0f)) {
        return;
    }
    // 平台改了客户区：把真实尺寸写进属性，观察者与双向绑定因此能跟上；这次写入
    // 不能再反过来调用平台，否则用户拖动窗口会和 `setSize` 打架。
    const bool wasApplying = applyingPlatformSize_;
    applyingPlatformSize_ = true;
    owner_->setProperty(Window::ClientSizeKey, client);
    applyingPlatformSize_ = wasApplying;
    detail::WidgetAccess::setDpiScale(*owner_, native_->dpiScale());
    services_->render->resizeSurface(surface_,
                                     toPixels(client.width, native_->dpiScale()),
                                     toPixels(client.height, native_->dpiScale()),
                                     native_->dpiScale());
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
    if (native_ == nullptr) {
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

void Window::Impl::applyLayout() {
    if (native_ == nullptr) {
        return;
    }
    layoutPending_ = false;
    const Size client = native_->clientSize();
    layout_.layout(*owner_, Size{client.width, client.height}, native_->dpiScale());
    // 首帧与内容挂载要立刻看到画面，否则窗口会先黑一下。
    present(true);
}

void Window::Impl::produceFrame() {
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
    if (layoutPending_) {
        layoutPending_ = false;
        const Size client = native_ != nullptr ? native_->clientSize() : Size{};
        const FrameTimePoint layoutStart = FrameClock::now();
        layout_.layout(*owner_, Size{client.width, client.height}, native_->dpiScale());
        const double layoutMs =
            std::chrono::duration<double, std::milli>(FrameClock::now() - layoutStart).count();
        const LayoutStats& stats = layout_.stats();
        jewel::log(jewel::LogLevel::Debug,
                   "layout: " + std::to_string(layoutMs) + " ms, nodes=" +
                       std::to_string(stats.nodes) + " measured=" + std::to_string(stats.measured) +
                       " reused=" + std::to_string(stats.reused) + " size=" +
                       std::to_string(client.width) + "x" + std::to_string(client.height));
    }
    present();
    // 动画还没播完就再排一次节拍；播完就自然停下，不留任何定时器。
    if (animations_.activeCount() > 0 && native_ != nullptr) {
        native_->requestFrameAfter(kAnimationTickMs);
    }
}

void Window::Impl::present(bool waitForFrame) {
    if (surface_ == 0 || native_ == nullptr || services_ == nullptr ||
        services_->render == nullptr) {
        return;
    }
    // 控件树自上次呈现以来没有任何变化时不产出新帧：鼠标在控件内移动这类事件因此
    // 不会去抢动画的帧。
    const bool dirty = detail::WidgetAccess::takeFrameRequest(*owner_);
    if (!dirty && !waitForFrame) {
        return;
    }
    const Size client = native_->clientSize();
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
        layout_.layout(*owner_, Size{client.width, client.height}, native_->dpiScale());
    }
    detail::SceneBuildOptions options;
    options.viewport = Size{client.width, client.height};
    options.dpiScale = native_->dpiScale();
    options.epoch = surface_;
    // 场景带上脏区：后端一旦支持增量重绘（常驻目标 + 剪刀矩形），这里就是输入。
    // 目前只有解释器会累计它，`encodeFrame` 仍按整帧提交。
    options.incrementalDamage = true;
    // The window paints its own backdrop: the theme surface, so a tree that does not
    // fill the client area still sits on the application's colour instead of the
    // renderer's default clear value. The renderer keeps the clear colour per surface,
    // so it is set on the service rather than carried in the scene.
    const Color surfaceColor = owner_->theme().color(style::ColorRole::Surface);
    const render::ClearColor clearColor{surfaceColor.r, surfaceColor.g, surfaceColor.b, 1.0f};
    if (clearColor_ != clearColor) {
        clearColor_ = clearColor;
        services_->render->setClearColor(surface_, clearColor);
    }
    options.clearColor = clearColor;
    const render::SceneSnapshot scene = composer_.build(*owner_, options);
    if (waitForFrame) {
        services_->render->renderOnce(surface_, scene);
        return;
    }
    // 只提交就返回：渲染线程按 vsync 呈现，UI 线程继续处理输入与下一帧。
    services_->render->submitScene(surface_, scene);
}

void Window::Impl::applyContent() {
    if (native_ == nullptr) {
        return;
    }
    mountContent();
    applyLayout();
}

Window::Window(WindowOptions options) : Window(std::move(options), Dispatcher::current()) {}

Window::Window(WindowOptions options, Dispatcher& dispatcher)
    : ContentControl(dispatcher), impl_(std::make_unique<Impl>(this, std::move(options))) {}

Window::~Window() {
    if (impl_ != nullptr) {
        impl_->close();
    }
}

Window& Window::show() {
    impl_->show();
    return *this;
}

Window& Window::prepare() {
    impl_->prepare();
    return *this;
}

void Window::hide() {
    impl_->hide();
}

void Window::close() {
    impl_->close();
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

const WindowOptions& Window::options() const noexcept {
    return impl_->options_;
}

Window& Window::title(std::string value) {
    setProperty(TitleKey, std::move(value));
    return *this;
}

const std::string& Window::title() const {
    return impl_->options_.title;
}

Window& Window::resize(float width, float height) {
    setProperty(ClientSizeKey, Size{width, height});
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
    addProperty(properties, TitleKey, impl_->options_.title);
    addProperty(properties, ClientSizeKey, clientSizeValue());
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

} // namespace jewel
