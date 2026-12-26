#pragma once

/// @file
/// @brief 平台后端契约：窗口工厂、消息泵与进程级初始化
///
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。

#include <functional>
#include <memory>
#include <string>
#include <vector>

#include <jewel/core/result.hpp>
#include <platform/api/window.hpp>

/// @brief 平台抽象层：后端工厂与进程基础设施
namespace jewel::platform {

/// @brief 平台后端的初始化选项
struct PlatformInit {
    bool enableDpiAwareness = true; ///< 是否把进程设为每显示器 V2 DPI 感知。
    bool initializeCom = true;      ///< 是否把调用线程的 COM 初始化为 STA。
};

/// @brief 平台后端：窗口工厂加消息泵
///
/// 由 `createPlatform()` 的返回值掌管生命周期；`initialize()` 与 `shutdown()`
/// 必须在同一线程成对调用，窗口只能在已初始化的后端上创建。
class IPlatform {
public:
    /// @brief 构造未初始化的后端
    IPlatform() = default;

    /// @brief 禁止复制：后端持有进程级资源
    IPlatform(const IPlatform&) = delete;

    /// @brief 禁止复制赋值：后端持有进程级资源
    IPlatform& operator=(const IPlatform&) = delete;

    /// @brief 销毁后端；未调用 `shutdown()` 时由实现补做
    virtual ~IPlatform() = default;

    /// @brief 初始化后端并应用进程级设置
    /// @param[in] init 初始化选项。
    /// @return 失败时返回平台错误，此时后端保持未初始化。
    virtual jewel::Result<void> initialize(const PlatformInit& init) = 0;

    /// @brief 反初始化后端并释放进程级资源
    ///
    /// 可重复调用；调用方必须先销毁全部窗口。
    virtual void shutdown() = 0;

    /// @brief 创建一个平台窗口
    ///
    /// 失败只记录日志，不抛异常；返回 `nullptr` 时调用方应视为致命错误。
    /// @param[in] desc 窗口描述。
    /// @return 新窗口；创建失败或后端未初始化时为 `nullptr`。
    virtual std::unique_ptr<IWindow> createWindow(const WindowDesc& desc) = 0;

    /// @brief 运行消息泵，阻塞到 `quit()` 被调用或最后一个窗口关闭
    ///
    /// 只能在初始化后端的线程上调用。
    virtual void runMessageLoop() = 0;

    /// @brief 请求消息泵退出
    ///
    /// 可从任意线程调用；退出码由 `runMessageLoop()` 的调用方取用。
    /// @param[in] exitCode 进程退出码。
    virtual void quit(int exitCode = 0) = 0;

    /// @brief 唤醒阻塞在消息等待上的 UI 线程
    ///
    /// 可从任意线程调用。平台投递一条不进入窗口过程的内部消息，让 `runMessageLoop()`
    /// 醒来并调用 `setMessageDispatchHook()` 安装的钩子；消息循环尚未运行时为空操作。
    virtual void wake() {}

    /// @brief 设置每条消息派发结束后的回调（UI 线程）
    ///
    /// 消息循环在每条消息 `DispatchMessage` 返回之后调用它。上层借此把"不能待在消息
    /// 处理栈上做的事"（例如销毁刚刚在事件回调里关闭的窗口）推迟到消息派发之外。
    /// @param[in] hook 回调；空表示清除。
    virtual void setMessageDispatchHook(std::function<void()> hook) { (void)hook; }

    /// @brief 当前系统支持哪些较新的窗口外观能力
    ///
    /// 与具体窗口无关，只取决于系统版本；用于在创建窗口之前决定界面要露出哪些
    /// 外观选项。
    /// @return 能力集合；不支持时全部为 `false`。
    virtual WindowCapabilities capabilities() const { return {}; }};

/// @brief 创建 `JEWEL_PLATFORM` 选定的平台后端
/// @return 新的后端实例；平台不受支持时返回 `nullptr`。
std::unique_ptr<IPlatform> createPlatform();

/// @brief 以 UTF-8 形式返回进程命令行，首项为可执行文件名
///
/// Windows 上取自 `GetCommandLineW`，非 ASCII 参数不会丢失；仅在
/// `Application::run()` 未收到参数时使用。
/// @return 按 argv 布局排列的参数列表；平台无法提供时为空。
std::vector<std::string> commandLineArguments();

} // namespace jewel::platform
