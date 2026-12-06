#pragma once

/// @file
/// @brief 平台窗口契约：窗口描述、窗口操作与渲染表面创建
///
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。

#include <cstdint>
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

/// @brief 创建窗口的参数
struct WindowDesc {
    std::string title = "JewelUI";        ///< 窗口标题，UTF-8 编码。
    Size size{960.0f, 640.0f};            ///< 初始客户区尺寸，单位 DIP。
    Size minSize{320.0f, 240.0f};         ///< 最小客户区尺寸，单位 DIP。
    WindowMode mode = WindowMode::Normal; ///< 窗口样式。
    bool resizable = true;                ///< 是否允许用户缩放。
    bool centered = true;                 ///< 是否在创建时居中到当前显示器。
    bool alwaysOnTop = false;             ///< 是否始终置顶。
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

    /// @brief 请求 UI 线程再产出一帧
    ///
    /// 异步且可合并：重复调用最多留下一个待处理请求。逐帧动画用它把节拍交给消息
    /// 循环（呈现本身阻塞到 vblank），而不是让平台自己定时轮询。
    ///
    /// @par 线程安全
    /// UI 线程与渲染线程都会调用（渲染线程呈现完一帧后请求下一帧），实现必须用
    /// 原子标记合并请求：先置位再投递，由消息处理函数清位。
    virtual void requestFrame() {}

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
