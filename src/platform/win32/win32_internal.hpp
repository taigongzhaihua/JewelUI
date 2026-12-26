#pragma once

/// @file
/// @brief Win32 后端的内部共享声明：窗口过程、输入翻译与 DPI 工具
///
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。

#if !defined(WIN32_LEAN_AND_MEAN)
/// @brief 让 `windows.h` 只声明后端实际用到的部分
#define WIN32_LEAN_AND_MEAN
#endif
#if !defined(NOMINMAX)
/// @brief 阻止 `windows.h` 定义与标准库冲突的 `min` 与 `max` 宏
#define NOMINMAX
#endif
#if !defined(_WIN32_WINNT)
/// @brief 目标 Windows 版本，`0x0A00` 对应 Windows 10
#define _WIN32_WINNT 0x0A00
#endif

#include <atomic>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <platform/api/platform.hpp>
#include <platform/api/window.hpp>
#include <platform/win32/win32_surface.hpp>
#include <string>
#include <string_view>
#include <windows.h>
#include <windowsx.h>

/// @brief Win32 后端的内部实现
namespace jewel::platform::win32 {

/// @brief 窗口类的注册名，全进程唯一
extern const wchar_t* const kWindowClassName;

/// @brief 把 UTF-8 文本转换为 UTF-16
/// @param[in] utf8 源文本。
/// @return 等价的 UTF-16 文本；输入为空或转换失败时为空串。
std::wstring toUtf16(std::string_view utf8);

/// @brief 把 UTF-16 文本转换为 UTF-8
/// @param[in] utf16 源文本。
/// @return 等价的 UTF-8 文本；输入为空或转换失败时为空串。
std::string toUtf8(std::wstring_view utf16);

/// @brief 把系统 DPI 换算为缩放系数
/// @param[in] dpi 系统 DPI，参考值为 96。
/// @return 设备像素与 DIP 的比值；`dpi` 为 0 时返回 1。
float dpiScaleFromDpi(UINT dpi) noexcept;

/// @brief 查询窗口当前所在显示器的缩放系数
/// @param[in] window 目标窗口，必须非空。
/// @return 设备像素与 DIP 的比值，恒为正。
float windowDpiScale(HWND window) noexcept;

/// @brief 按窗口模式将还原态客户区换算为窗口外框。
/// @param[in,out] rect 客户区矩形，返回对应的窗口矩形，单位为像素。
/// @param[in] mode 窗口模式。
/// @param[in] style 窗口样式。
/// @param[in] exStyle 扩展样式。
/// @param[in] dpi 目标 DPI。
void adjustClientRect(RECT& rect, WindowMode mode, DWORD style, DWORD exStyle, UINT dpi);

/// @brief 查询窗口当前所在显示器的信息
/// @param[in] window 目标窗口，必须非空。
/// @return 显示器信息，工作区单位为 DIP。
DisplayInfo displayInfoFor(HWND window);

/// @brief 记入一个存活窗口，供“最后一个窗口关闭即退出”的判定使用
///
/// 与 `unregisterWindowInstance()` 必须成对调用。
void registerWindowInstance();

/// @brief 注销一个存活窗口，计数归零时投递退出消息
void unregisterWindowInstance();

/// @brief 探测系统支持的窗口外观能力（按版本号，结果缓存）
/// @return 能力集合；旧系统上全部为 `false`。
WindowCapabilities win32WindowCapabilities() noexcept;

/// @brief 设置 DWM 深色标题栏
/// @param[in] window 目标窗口。
/// @param[in] dark 是否为深色；系统太旧时忽略。
void win32SetDarkTitleBar(HWND window, bool dark) noexcept;

/// @brief 设置 DWM 圆角偏好
/// @param[in] window 目标窗口。
/// @param[in] preference 圆角偏好；Win10 上忽略。
void win32SetCornerPreference(HWND window, WindowCornerPreference preference) noexcept;

/// @brief 设置 DWM 系统背景材质
/// @param[in] window 目标窗口。
/// @param[in] backdrop 背景材质；Win11 22H2 之前忽略。
void win32SetBackdrop(HWND window, WindowBackdrop backdrop) noexcept;

/// @brief 设置 DWM 边框颜色
/// @param[in] window 目标窗口。
/// @param[in] argb 颜色，`0xAARRGGBB` 编码。
/// @param[in] enabled 是否启用；`false` 时恢复系统默认。
void win32SetBorderColor(HWND window, std::uint32_t argb, bool enabled) noexcept;

/// @brief 让系统把接下来的鼠标事件当作拖动标题栏
/// @param[in] window 目标窗口；窗口销毁后不要调用。
void win32BeginDrag(HWND window) noexcept;

/// @brief 把原始 Win32 消息翻译为平台无关的输入事件
///
/// 除读取修饰键的键盘状态外没有其他副作用，因此可以独立做单元测试。实例不做
/// 同步，只应在窗口线程上使用。
class InputTranslator {
public:
    /// @brief 设置 DPI 缩放系数
    /// @param[in] scale 设备像素与 DIP 的比值，非正时按 1 处理。
    void setDpiScale(float scale) noexcept { dpiScale_ = scale > 0.0f ? scale : 1.0f; }

    /// @brief 当前 DPI 缩放系数
    /// @return 设备像素与 DIP 的比值，恒为正。
    float dpiScale() const noexcept { return dpiScale_; }

    /// @brief 翻译指针按下、抬起、移动与滚轮消息
    ///
    /// `window` 允许为空，供测试使用；为空时滚轮坐标不做屏幕到客户区的换算。
    /// @param[in] window 接收消息的窗口，可为 `nullptr`。
    /// @param[in] message Win32 消息号。
    /// @param[in] wParam 消息的 `WPARAM`。
    /// @param[in] lParam 消息的 `LPARAM`。
    /// @return 翻译结果；消息不属于指针输入时为 `std::nullopt`。
    std::optional<PointerEvent>
    pointerEvent(HWND window, UINT message, WPARAM wParam, LPARAM lParam) const;

    /// @brief 翻译按键按下与抬起消息
    /// @param[in] message Win32 消息号。
    /// @param[in] wParam 消息的 `WPARAM`，含虚拟键码。
    /// @param[in] lParam 消息的 `LPARAM`，含重复计数标志。
    /// @return 翻译结果；消息不属于按键输入时为 `std::nullopt`。
    std::optional<KeyEvent> keyEvent(UINT message, WPARAM wParam, LPARAM lParam) const;

    /// @brief 翻译字符消息，必要时把代理对拼成完整码位
    ///
    /// 高代理项会先缓存，直到低代理项到达才产出一个事件；孤立代理项被丢弃。
    /// @param[in] message Win32 消息号。
    /// @param[in] wParam 消息的 `WPARAM`，含一个 UTF-16 码元。
    /// @return 翻译结果；消息不是字符消息或代理对尚未完整时为 `std::nullopt`。
    std::optional<TextEvent> textEvent(UINT message, WPARAM wParam);

    /// @brief 读取当前键盘与鼠标的修饰键状态
    /// @return 修饰键位掩码，可包含大写锁定状态。
    static Modifier modifierState() noexcept;

private:
    float dpiScale_ = 1.0f;
    /// @brief 尚未配对的高代理项，跨 `textEvent()` 调用保留
    std::optional<wchar_t> pendingHighSurrogate_;
};

/// @brief 把虚拟键码映射为平台无关键码
/// @param[in] virtualKey Win32 虚拟键码。
/// @return 对应的 `KeyCode`；无法识别时返回 `KeyCode::Unknown`。
KeyCode keyCodeFromVirtualKey(UINT virtualKey) noexcept;

/// @brief Win32 窗口实现
///
/// 窗口过程通过 `GWLP_USERDATA` 找回本对象，因此同一个 `HWND` 只能绑定一个
/// 实例；析构时销毁尚未关闭的窗口。
class Win32Window final : public IWindow {
public:
    /// @brief 包装一个已创建的原生窗口
    /// @param[in] handle 原生窗口句柄，所有权转移给本对象。
    /// @param[in] dpiScale 当前 DPI 缩放系数，非正时按 1 处理。
    /// @param[in] minSize 最小客户区尺寸，单位 DIP。
    /// @param[in] mode 创建时使用的窗口样式。
    /// @param[in] activatesOnShow 显示时是否激活并抢焦点。
    Win32Window(HWND handle, float dpiScale, Size minSize, WindowMode mode,
                bool activatesOnShow) noexcept;

    /// @brief 销毁窗口；尚未关闭时补做销毁
    ~Win32Window() override;

    /// @brief 窗口过程的静态入口
    /// @param[in] window 消息目标窗口。
    /// @param[in] message Win32 消息号。
    /// @param[in] wParam 消息的 `WPARAM`。
    /// @param[in] lParam 消息的 `LPARAM`。
    /// @return 已处理消息时返回处理结果，否则返回 `DefWindowProcW` 的结果。
    static LRESULT CALLBACK windowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam);

    /// @brief 获取原生窗口句柄
    /// @return 窗口句柄；已关闭时为空句柄。
    NativeHandle nativeHandle() const override;

    /// @brief 显示并激活窗口
    void show() override;

    /// @brief 隐藏窗口并保留原生资源
    void hide() override;

    /// @brief 启用或禁用窗口输入（模态对话框禁用所有者）
    /// @param[in] enabled 为 `true` 时启用。
    void setEnabled(bool enabled) override;

    /// @brief 销毁窗口并注销存活计数
    void close() override;

    /// @brief 判断窗口是否已销毁
    /// @return 已收到 `WM_DESTROY` 时为 `true`。
    bool isClosed() const override;

    /// @brief 设置窗口标题
    /// @param[in] title 新标题，UTF-8 编码。
    void setTitle(std::string_view title) override;

    /// @brief 按客户区尺寸调整窗口，并受最小尺寸约束
    /// @param[in] size 新客户区尺寸，单位 DIP。
    void setSize(Size size) override;

    /// @brief 设置是否始终置顶
    /// @param[in] topmost 为 `true` 时置顶。
    void setAlwaysOnTop(bool topmost) override;

    /// @brief 把客户区左上角移到屏幕上的某个位置，并夹紧到显示器工作区
    /// @param[in] position 客户区左上角的屏幕坐标，单位 DIP。
    void setPosition(Point position) override;

    /// @brief 客户区左上角在屏幕上的位置
    /// @return 屏幕坐标，单位 DIP。
    Point position() const override;

    /// @brief 用预乘 BGRA 位图呈现整块客户区（分层窗口）
    /// @param[in] pixels 预乘 BGRA 像素，逐行紧密排列。
    /// @param[in] width 位图宽度，单位设备像素。
    /// @param[in] height 位图高度，单位设备像素。
    void presentBitmap(std::span<const std::uint8_t> pixels,
                       std::uint32_t width,
                       std::uint32_t height) override;

    /// @brief 窗口整体尺寸
    /// @return 含边框的窗口矩形尺寸，单位 DIP。
    Size size() const override;

    /// @brief 客户区尺寸
    /// @return 不含边框的客户区尺寸，单位 DIP。
    Size clientSize() const override;

    /// @brief 当前 DPI 缩放系数
    /// @return 设备像素与 DIP 的比值，恒为正。
    float dpiScale() const override;

    /// @brief 窗口所在显示器的信息快照
    /// @return 显示器信息，工作区单位为 DIP。
    DisplayInfo display() const override;

    /// @brief 设置输入事件接收者
    ///
    /// 接收者不随窗口销毁，调用方必须在销毁窗口前用 `nullptr` 解除。
    /// @param[in] sink 新的接收者；传 `nullptr` 停止投递事件。
    void setInputSink(IInputSink* sink) override;

    /// @brief 创建原生渲染表面，并记住创建时的实例供销毁使用
    /// @param[in] instance Vulkan 后端为 `VkInstance`。
    /// @return 新表面；失败时为空句柄。
    NativeHandle createSurface(NativeHandle instance) override;

    /// @brief 销毁 `createSurface()` 返回的表面
    /// @param[in] surface 待销毁的表面。
    void destroySurface(NativeHandle surface) override;

    /// @brief 请求 UI 线程再产出一帧
    ///
    /// 投递一条自定义消息；已有一条待处理时不再重复投递。
    void requestFrame() override;

    /// @brief 延迟一段时再请求一帧
    ///
    /// 反复调用只是把截止时间往后推；窗口销毁时定时器随之失效。
    /// @param[in] delayMs 延迟毫秒数。
    void requestFrameAfter(std::uint32_t delayMs) override;

    /// @brief 让系统把接下来的鼠标事件当作拖动标题栏
    void beginDrag() override;

    /// @brief 最小化窗口
    void minimize() override;

    /// @brief 最大化窗口
    void maximize() override;

    /// @brief 还原窗口
    void restore() override;

    /// @brief 窗口当前是否最大化
    /// @return 已最大化时为 `true`。
    bool isMaximized() const override;

    /// @brief 窗口当前是否最小化
    /// @return 已最小化时为 `true`。
    bool isMinimized() const override;

    /// @brief 在屏幕位置弹出系统菜单
    /// @param[in] screenPosition 屏幕坐标，单位 DIP。
    void showSystemMenu(Point screenPosition) override;

    /// @brief 系统支持哪些较新的窗口外观能力
    /// @return 能力集合，按系统版本探测并缓存。
    WindowCapabilities capabilities() const override;

    /// @brief 设置窗口圆角偏好
    /// @param[in] preference 圆角偏好；系统不支持时忽略。
    void setCornerPreference(WindowCornerPreference preference) override;

    /// @brief 设置系统背景材质
    /// @param[in] backdrop 背景材质；系统不支持时不支持的项退化为 `None`。
    void setBackdrop(WindowBackdrop backdrop) override;

    /// @brief 设置深色标题栏
    /// @param[in] dark 是否为深色。
    void setDarkTitleBar(bool dark) override;

    /// @brief 设置系统绘制的窗口边框颜色
    /// @param[in] argb 颜色，`0xAARRGGBB` 编码。
    /// @param[in] enabled 是否启用；`false` 时恢复系统默认。
    void setBorderColor(std::uint32_t argb, bool enabled) override;

    /// @brief 报告文本光标矩形，供输入法安放候选窗
    /// @param[in] rect 客户区坐标系中的光标矩形，单位 DIP；空表示没有光标。
    void setImeCaretRect(Rect rect) override;

    /// @brief 设置指针停在客户区时的形状
    /// @param[in] shape 指针形状。
    void setCursor(CursorShape shape) override;

private:
    /// @brief 处理窗口线程消息
    /// @param[in] message Win32 消息号。
    /// @param[in] wParam 消息的 `WPARAM`。
    /// @param[in] lParam 消息的 `LPARAM`。
    /// @return 已消费消息时返回结果，否则返回 `std::nullopt` 交给默认处理。
    std::optional<LRESULT> handleMessage(UINT message, WPARAM wParam, LPARAM lParam);

    /// @brief 应用 DPI 变化：更新缩放系数、窗口矩形并通知接收者
    /// @param[in] dpi 新的系统 DPI。
    /// @param[in] suggested 系统建议的新窗口矩形，单位为设备像素。
    void applyDpiChange(UINT dpi, const RECT& suggested);

    /// @brief 把最近一次报告的光标位置交给输入法
    ///
    /// 同时设置组合窗（客户区坐标 `CFS_FORCE_POSITION`）与候选窗（屏幕坐标
    /// `CFS_CANDIDATEPOS`）的位置，并把组合字体设成与光标行同高——输入法据此算行高、
    /// 摆自己的窗口。只有拿到注入上下文时才能设置；组合开始时再调用一次，因为输入法
    /// 是在那时才去读这些位置。
    void applyImeCaret();

    /// @brief 最近一次报告的光标矩形，单位屏幕像素
    /// @return 屏幕坐标系中的光标矩形；没有光标时是空矩形。
    RECT screenCaretRect() const;

    /// @brief 把当前客户区尺寸通知给接收者
    void notifyResize();

    /// @brief 无标题栏窗口的缩放边框厚度
    /// @return 设备像素；边框命中的判定与最大化时的裁剪都用它。
    int resizeBorder() const noexcept;

    /// @brief 无标题栏窗口的非客户区命中测试
    ///
    /// 客户区覆盖整个窗口（`WM_NCCALCSIZE` 交给内容），缩放因此必须自己判定：
    /// 边缘一圈返回 `HTLEFT`/`HTTOPLEFT` 等，其余交给默认处理（即 `HTCLIENT`）。
    /// @param[in] lParam `WM_NCHITTEST` 的屏幕坐标。
    /// @return 命中结果；不是可缩放边缘时为 `std::nullopt`。
    std::optional<LRESULT> resizeHitTest(LPARAM lParam) const;

    /// @brief 把客户区左上角挪到屏幕位置（像素换算用当前 DPI）
    /// @param[in] position 客户区左上角的屏幕坐标，单位 DIP。
    void moveClientTo(Point position);

    HWND handle_ = nullptr;
    float dpiScale_ = 1.0f;
    Size minSize_{};
    WindowMode mode_ = WindowMode::Normal;
    /// @brief 显示时是否激活；浮层为 `false`，它出现时焦点留在原处
    bool activates_ = true;
    /// @brief 应用是否显式摆过位置
    ///
    /// 摆过的窗口（浮层贴着锚点）在 `WM_DPICHANGED` 之后要把客户区原点摆回去：系统建议的
    /// 矩形按新 DPI 的边框重算过，left/top 会差几个像素，浮层就悄悄偏离锚点了。
    bool explicitPosition_ = false;
    /// @brief 分层窗口的位图缓存：内存 DC 与 32 位 DIB，按客户区尺寸复用
    HDC layerDc_ = nullptr;
    HBITMAP layerBitmap_ = nullptr;
    void* layerBits_ = nullptr;
    std::uint32_t layerWidth_ = 0;
    std::uint32_t layerHeight_ = 0;
    bool closed_ = false;
    IInputSink* sink_ = nullptr;
    InputTranslator input_;
    /// @brief 输入法正在组合（`WM_IME_STARTCOMPOSITION` 到 `WM_IME_ENDCOMPOSITION` 之间）
    ///
    /// 组合期间的按键属于输入法（退格在删拼音、回车在提交候选），平台层不再把它们
    /// 送给控件。
    bool composing_ = false;
    /// @brief 本轮组合的最终文本是否已经由 `WM_IME_COMPOSITION` 送出
    ///
    /// 送出之后同一轮的 `WM_IME_CHAR` 是重复内容，不能再插一次。
    bool resultDelivered_ = false;
    /// @brief 控件最近报告的光标矩形，单位 DIP；`hasImeCaret_` 为假时无意义
    ///
    /// 组合开始时输入法才读组合窗与候选窗的位置，因此这里留一份最新的供那时重放。
    Rect imeCaret_{};
    bool hasImeCaret_ = false;
    /// @brief 首次移动之后到 `WM_MOUSELEAVE` 之前为 `true`，用于驱动悬停跟踪
    bool trackingMouse_ = false;
    /// @brief 指针停在客户区时使用的形状，由上层按悬停控件设置
    CursorShape cursor_ = CursorShape::Arrow;
    /// @brief 最近一次指针位置，单位 DIP，由合成的离开事件回报
    Point lastPointer_{};
    /// @brief 本窗口正替一次按下拿着系统鼠标捕获（按下时 `SetCapture`，松手后放开）
    bool capturingMouse_ = false;
    /// @brief 还按着的鼠标按键（每种按键一位）：最后一个松开才放开捕获
    std::uint32_t heldButtons_ = 0;
    /// @brief 当前表面创建时使用的实例，平台层不解释其内容
    void* surfaceInstance_ = nullptr;
    /// @brief 帧请求消息是否已经在队列里，用于合并重复请求
    ///
    /// 渲染线程呈现完一帧后也会请求下一帧，因此这个标记跨线程访问。
    std::atomic<bool> frameRequested_{false};
};

/// @brief Win32 平台后端
///
/// 初始化时把进程设为每显示器 V2 DPI 感知并把调用线程的 COM 设为 STA；所有
/// 窗口都必须在该线程创建，消息循环也只能在该线程运行。
class Win32Platform final : public IPlatform {
public:
    /// @brief 构造未初始化的后端
    Win32Platform() = default;

    /// @brief 反初始化后端
    ~Win32Platform() override;

    /// @brief 应用进程级设置并注册窗口类
    /// @param[in] init 初始化选项。
    /// @return 失败时返回平台错误，此时后端保持未初始化。
    jewel::Result<void> initialize(const PlatformInit& init) override;

    /// @brief 反初始化后端并释放进程级资源
    void shutdown() override;

    /// @brief 创建一个 Win32 窗口
    /// @param[in] desc 窗口描述。
    /// @return 新窗口；后端未初始化或创建失败时为 `nullptr`。
    std::unique_ptr<IWindow> createWindow(const WindowDesc& desc) override;

    /// @brief 运行消息泵，阻塞到收到退出消息
    void runMessageLoop() override;

    /// @brief 请求消息泵退出
    /// @param[in] exitCode 进程退出码。
    void quit(int exitCode) override;

    /// @brief 用线程消息唤醒消息循环，让派发后钩子执行排队的调度器工作
    void wake() override;

    /// @brief 设置每条消息派发结束后的回调
    /// @param[in] hook 回调；空表示清除。
    void setMessageDispatchHook(std::function<void()> hook) override;

    /// @brief 当前系统支持哪些窗口外观能力
    /// @return 能力集合，按系统版本探测并缓存。
    WindowCapabilities capabilities() const override { return win32WindowCapabilities(); }

private:
    /// @brief 取走队列里因退出请求产生的全部 WM_QUIT
    static void discardQuitMessages() noexcept;

    bool initialized_ = false;
    bool comInitialized_ = false;
    std::atomic<DWORD> uiThreadId_{0};
    // 只有正在运行的消息循环才需要 WM_QUIT；循环外的退出请求留给 `runMessageLoop()`
    // 入口检查，避免在队列里留下会提前结束下一次循环的陈旧退出消息。
    std::atomic<bool> messageLoopRunning_{false};
    std::atomic<bool> quitRequested_{false};
    std::function<void()> dispatchHook_;
};

} // namespace jewel::platform::win32
