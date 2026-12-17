#pragma once

/// @file
/// @brief 平台窗口契约：窗口描述、窗口操作与渲染表面创建
///
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>

#include <platform/api/display.hpp>
#include <platform/api/input.hpp>
#include <platform/api/native_handle.hpp>

/// @brief 平台抽象层：窗口与渲染表面
namespace jewel::platform {

/// @brief 窗口的边框与装饰样式
enum class WindowMode {
    Normal,       ///< 系统标题栏加标准边框。
    TitleBarless, ///< 去掉标题栏，保留可缩放边框。
    Borderless,   ///< 无边框无阴影的普通窗口。
    Popup,        ///< 弹出式窗口，不进入任务栏。
    ToolWindow    ///< 工具窗口，标题栏与任务栏行为随平台。
};

/// @brief 窗口圆角偏好
///
/// 与 DWM 的 `DWMWCP_*` 一一对应：默认、直角、圆角、小圆角，没有更大的档位。
enum class WindowCornerPreference {
    Default, ///< 跟随系统（Win11 默认圆角）。
    Square,  ///< 直角。
    Round,   ///< 系统默认半径的圆角。
    Small    ///< 比默认更小的圆角。
};

/// @brief 系统背景材质
enum class WindowBackdrop {
    None,   ///< 无材质，窗口内容自己画背景。
    Mica,   ///< Mica：桌面壁纸的模糊采样。
    Acrylic,///< Acrylic：噪声 + 背景模糊。
    Tabbed  ///< 标签页式材质（Win11 22H2 的 Tabbed/Mica Alt）。
};

/// @brief 指针形状
///
/// 只选形状：颜色、大小与动画由系统指针方案决定，`LoadCursor` 取到的就是用户在
/// 辅助功能里设定的那一套，因此应用不需要也不应该自绘指针。
enum class CursorShape {
    Arrow,            ///< 箭头。
    IBeam,            ///< I 型：文本可选择或可编辑。
    Hand,             ///< 手型：可点击的链接。
    Crosshair,        ///< 十字：绘图、取色。
    ResizeHorizontal, ///< 左右缩放。
    ResizeVertical,   ///< 上下缩放。
    NotAllowed        ///< 禁止操作。
};

/// @brief 窗口能用到的一项平台外观能力
enum class WindowFeature {
    CornerPreference, ///< 圆角偏好。
    Backdrop,         ///< 系统背景材质。
    BorderColor,      ///< 边框颜色。
    DarkTitleBar      ///< 深色标题栏。
};

/// @brief 当前系统支持哪些窗口外观能力
struct WindowCapabilities {
    bool cornerPreference = false; ///< 支持圆角偏好（Win11）。
    bool backdrop = false;         ///< 支持系统背景材质（Win11 22H2）。
    bool borderColor = false;      ///< 支持边框颜色（Win11）。
    bool darkTitleBar = false;     ///< 支持深色标题栏（Win10 1809+）。

    /// @brief 查询某一项能力
    /// @param[in] feature 能力项。
    /// @return 支持时为 `true`。
    bool supports(WindowFeature feature) const noexcept {
        switch (feature) {
        case WindowFeature::CornerPreference:
            return cornerPreference;
        case WindowFeature::Backdrop:
            return backdrop;
        case WindowFeature::BorderColor:
            return borderColor;
        case WindowFeature::DarkTitleBar:
            return darkTitleBar;
        }
        return false;
    }
};

/// @brief 创建窗口的参数
struct WindowDesc {
    std::string title = "JewelUI";        ///< 窗口标题，UTF-8 编码。
    Size size{960.0f, 640.0f};            ///< 初始客户区尺寸，单位 DIP。
    Size minSize{320.0f, 240.0f};         ///< 最小客户区尺寸，单位 DIP。
    WindowMode mode = WindowMode::Normal; ///< 窗口样式。
    bool resizable = true;                ///< 是否允许用户缩放。
    bool centered = true;                 ///< 是否在创建时居中到当前显示器。
    bool alwaysOnTop = false;             ///< 是否始终置顶。
    /// @brief 归属窗口
    ///
    /// 非空时这个窗口是**浮层**：系统把它当作归属窗口的附属窗口，层级永远在归属窗口
    /// 之上、一起最小化，并且不进入任务栏。浮层自己的生命周期由上层决定（归属窗口
    /// 关闭时上层会一并关掉它）。
    NativeHandle owner{};
    /// @brief 首次显示时客户区左上角的屏幕位置，单位 DIP
    ///
    /// 为空表示按 `centered` 或系统默认摆放。非空时会被夹紧到落点所在显示器的工作区
    /// 之内，因此不会有一个浮层被要求显示在屏幕外。
    std::optional<Point> position;
    /// @brief 显示时是否激活并抢键盘焦点
    ///
    /// 提示条、菜单这类浮层设为 `false`：窗口照常出现，但焦点的归属不变（用户正在
    /// 打字的输入框不会因为弹了一个提示条就丢光标）。
    bool activatesOnShow = true;
    /// @brief 是否逐像素透明的浮层
    ///
    /// 为 `true` 时窗口用**分层窗口**呈现（`UpdateLayeredWindowIndirect`，32 位预乘 BGRA）：
    /// 剪影与阴影完全由内容自己画，系统不再提供圆角与投影。代价是没有 DWM 阴影、也没有
    /// 圆角动画，且每帧要把像素读回内存再交给系统——适合提示条、菜单这类小面积、静态的
    /// 浮层，不适合大面积动画。
    bool transparent = false;
    /// @brief 是否忽略指针输入
    ///
    /// 为 `true` 时指针事件穿透这个窗口继续落到它下面的窗口。提示条需要它：否则指针
    /// "进入"提示条本身，下面的控件收到离开事件，刚弹出的提示条立刻被收起。
    bool ignoresPointer = false;
};

/// @brief 平台窗口
///
/// 除 `nativeHandle()` 外，所有方法都只能在窗口所属线程调用；`nativeHandle()`
/// 只读取句柄供表面创建使用，可从渲染线程调用。`close()` 之后对象仍然有效，
/// 但只有 `isClosed()` 有意义。
class IWindow {
public:
    /// @brief 构造未绑定的窗口
    IWindow() = default;

    /// @brief 禁止复制：窗口身份唯一
    IWindow(const IWindow&) = delete;

    /// @brief 禁止复制赋值：窗口身份唯一
    IWindow& operator=(const IWindow&) = delete;

    /// @brief 销毁窗口并释放原生资源
    virtual ~IWindow() = default;

    /// @brief 获取原生窗口句柄
    ///
    /// 可从渲染线程调用；窗口销毁后返回的句柄已失效。
    /// @return 窗口句柄。
    virtual NativeHandle nativeHandle() const = 0;

    /// @brief 显示并激活窗口
    virtual void show() = 0;

    /// @brief 隐藏窗口并保留原生资源
    virtual void hide() = 0;

    /// @brief 启用或禁用窗口的输入（模态对话框用）
    ///
    /// 禁用之后窗口不再接收指针与键盘输入（系统会把它画成灰显，点击时只提示）。模态
    /// 对话框在显示期间禁用所有者，关闭后恢复。
    /// @param[in] enabled 为 `true` 时启用，`false` 时禁用。
    virtual void setEnabled(bool enabled) { (void)enabled; }

    /// @brief 销毁窗口；平台在最后一个窗口销毁后退出
    ///
    /// 调用后只有 `isClosed()` 仍可调用。
    virtual void close() = 0;

    /// @brief 判断窗口是否已销毁
    /// @return 已调用 `close()` 或被系统关闭时为 `true`。
    virtual bool isClosed() const = 0;

    /// @brief 设置窗口标题
    /// @param[in] title 新标题，UTF-8 编码，由窗口拷贝保存。
    virtual void setTitle(std::string_view title) = 0;

    /// @brief 设置客户区尺寸
    /// @param[in] size 新尺寸，单位 DIP；小于 `WindowDesc::minSize` 时按最小值处理。
    virtual void setSize(Size size) = 0;

    /// @brief 设置是否始终置顶
    /// @param[in] topmost 为 `true` 时置顶。
    virtual void setAlwaysOnTop(bool topmost) = 0;

    /// @brief 把客户区左上角移到屏幕上的某个位置
    ///
    /// 浮层靠它贴着锚点摆放。位置会被夹紧到落点所在显示器的工作区之内（窗口比工作区
    /// 还大时只夹紧左上角），因此调用方不需要自己处理多显示器与任务栏。
    /// @param[in] position 客户区左上角的屏幕坐标，单位 DIP。
    virtual void setPosition(Point position) { (void)position; }

    /// @brief 客户区左上角在屏幕上的位置
    ///
    /// 与 `setPosition()` 同一套坐标（含任务栏在内的屏幕坐标，单位 DIP），上层据此把
    /// 客户端坐标里的锚点换算成屏幕坐标。
    /// @return 客户区左上角的屏幕坐标。
    virtual Point position() const { return Point{}; }

    /// @brief 用一张位图呈现整个客户区（分层窗口）
    ///
    /// 只对 `WindowDesc::transparent` 的窗口有效：像素是 32 位**预乘** BGRA，逐行紧密排列，
    /// 首行在上，尺寸即客户区（设备像素）。系统据此合成，因此 alpha 为 0 的地方完全透出
    /// 下面的窗口——浮层的剪影与阴影都由内容自己画。
    /// @param[in] pixels 预乘 BGRA 像素。
    /// @param[in] width 位图宽度，单位设备像素。
    /// @param[in] height 位图高度，单位设备像素。
    virtual void presentBitmap(std::span<const std::uint8_t> pixels,
                               std::uint32_t width,
                               std::uint32_t height) {
        (void)pixels;
        (void)width;
        (void)height;
    }

    /// @brief 窗口整体尺寸
    /// @return 含边框的窗口矩形尺寸，单位 DIP。
    virtual Size size() const = 0;

    /// @brief 客户区尺寸
    /// @return 不含边框的客户区尺寸，单位 DIP。
    virtual Size clientSize() const = 0;

    /// @brief 当前 DPI 缩放系数
    /// @return 设备像素与 DIP 的比值，恒为正。
    virtual float dpiScale() const = 0;

    /// @brief 窗口所在显示器的信息快照
    /// @return 显示器信息，其中 DPI 为窗口当前生效的值。
    virtual DisplayInfo display() const = 0;

    /// @brief 设置输入事件接收者
    ///
    /// 接收者不随窗口销毁，调用方必须用 `nullptr` 解除，否则产生悬空指针。
    /// @param[in] sink 新的接收者；传 `nullptr` 停止投递事件。
    virtual void setInputSink(IInputSink* sink) = 0;

    /// @brief 让系统开始拖动窗口
    ///
    /// 自绘标题栏在指针按下时调用：把这一串鼠标事件交给系统当作拖动标题栏处理，
    /// 窗口跟随指针直到按钮松开（与拖动系统标题栏完全一致）。无边框窗口因此仍然
    /// 可以被拖动，而不需要自己换算位移。
    ///
    /// 只能在窗口所属线程、指针按下之后调用；`Normal` 模式下点击客户区不会触发
    /// 系统的非客户区行为，因此同样有效。
    virtual void beginDrag() {}

    /// @brief 最小化窗口
    ///
    /// 自绘标题栏的最小化按钮调用；等价于系统标题栏的最小化命令。
    virtual void minimize() {}

    /// @brief 最大化窗口
    ///
    /// 自绘标题栏的最大化按钮调用；已经最大化的窗口保持最大化。
    virtual void maximize() {}

    /// @brief 还原窗口
    ///
    /// 从最小化或最大化恢复到普通状态；平台按用户先前的操作恢复。
    virtual void restore() {}

    /// @brief 窗口是否处于最大化状态
    /// @return 最大化时为 `true`；没有原生窗口或已关闭时为 `false`。
    virtual bool isMaximized() const { return false; }

    /// @brief 窗口是否处于最小化状态
    /// @return 最小化时为 `true`；没有原生窗口或已关闭时为 `false`。
    virtual bool isMinimized() const { return false; }

    /// @brief 在屏幕位置弹出窗口的系统菜单
    ///
    /// 自绘标题栏在右键标题区时调用：菜单项（还原、移动、大小、最小化、最大化、关闭）
    /// 由平台提供并执行，应用不需要自己复刻一份。
    /// @param[in] screenPosition 屏幕坐标，单位 DIP。
    virtual void showSystemMenu(Point screenPosition) { (void)screenPosition; }

    /// @brief 设置指针停在客户区时的形状
    ///
    /// 只影响形状：颜色、大小与动画跟随系统指针方案。非客户区（边框拖动、标题栏）
    /// 仍由系统决定，因此缩放窗口时的指针不会被覆盖。
    /// @param[in] shape 指针形状。
    virtual void setCursor(CursorShape shape) { (void)shape; }

    /// @brief 系统支持哪些较新的窗口外观能力
    ///
    /// 只读且与具体窗口无关，用于在设置圆角/材质/边框颜色之前判断。
    /// @return 能力集合；旧系统上全部为 `false`。
    virtual WindowCapabilities capabilities() const { return {}; }

    /// @brief 设置窗口圆角偏好
    ///
    /// 不支持时静默忽略（调用方可用 `capabilities()` 提前判断）。
    /// @param[in] preference 圆角偏好。
    virtual void setCornerPreference(WindowCornerPreference preference) { (void)preference; }

    /// @brief 设置系统背景材质
    ///
    /// 材质由系统在客户区下方绘制，窗口内容需要是透明的才能看到它；不支持时静默
    /// 忽略。
    /// @param[in] backdrop 背景材质。
    virtual void setBackdrop(WindowBackdrop backdrop) { (void)backdrop; }

    /// @brief 设置深色标题栏
    ///
    /// 只影响系统绘制的标题栏；无边框模式没有标题栏，因此没有效果。
    /// @param[in] dark 是否为深色。
    virtual void setDarkTitleBar(bool dark) { (void)dark; }

    /// @brief 设置系统绘制的窗口边框颜色
    ///
    /// `enabled` 为 `false` 时恢复系统默认边框。颜色按 `0xAARRGGBB` 编码。
    /// @param[in] argb 边框颜色。
    /// @param[in] enabled 是否启用自定义颜色。
    virtual void setBorderColor(std::uint32_t argb, bool enabled) {
        (void)argb;
        (void)enabled;
    }

    /// @brief 请求 UI 线程再产出一帧
    ///
    /// 异步且可合并：重复调用最多留下一个待处理请求。逐帧动画用它把节拍交给消息
    /// 循环（呈现本身阻塞到 vblank），而不是让平台自己定时轮询。
    ///
    /// @par 线程安全
    /// UI 线程与渲染线程都会调用（渲染线程呈现完一帧后请求下一帧），实现必须用
    /// 原子标记合并请求：先置位再投递，由消息处理函数清位。
    virtual void requestFrame() {}

    /// @brief 报告文本光标的矩形，供输入法安放候选窗
    ///
    /// 自绘光标的编辑器必须自己告诉输入法"现在光标在哪"，否则候选窗会停在
    /// 上次的位置（甚至窗口左上角）。传空矩形表示没有光标（失焦、控件隐藏），
    /// 平台可以把候选窗收起。
    /// @param[in] rect 客户区坐标系中的光标矩形，单位 DIP；空表示没有光标。
    virtual void setImeCaretRect(Rect rect) { (void)rect; }

    /// @brief 延迟一段时再请求一帧
    ///
    /// 只替换尚未触发的那一次请求；用于"现在不适合做这件事，过一会儿再来一次"的
    /// 场景，节流因此不需要在消息循环里空转。
    /// @param[in] delayMs 延迟毫秒数。
    virtual void requestFrameAfter(std::uint32_t delayMs) { (void)delayMs; }

    /// @brief 为 `instance` 创建原生渲染表面
    ///
    /// 由渲染线程调用：只读取窗口句柄，不改变窗口状态。
    /// @param[in] instance Vulkan 后端为 `VkInstance`，其余后端忽略。
    /// @return 新表面；失败时为空句柄。
    virtual NativeHandle createSurface(NativeHandle instance) = 0;

    /// @brief 销毁 `createSurface()` 返回的表面
    /// @param[in] surface 待销毁的表面，必须由同一窗口创建。
    virtual void destroySurface(NativeHandle surface) = 0;
};

} // namespace jewel::platform
