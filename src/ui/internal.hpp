#pragma once

/// @file
/// @brief 应用运行期宿主服务与窗口注册表的内部接口。
///
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。

#include <cstdint>
#include <span>

#include <jewel/core/result.hpp>
#include <render/api/render_device.hpp>

/// @brief JewelUI 顶层命名空间
namespace jewel {

/// @brief 顶层窗口，定义在公开的 `ui` 模块
class Window;

/// @brief 平台后端抽象层
namespace platform {
/// @brief 平台后端，进程内只有一个实例
class IPlatform;
/// @brief 平台窗口与其消息循环
class IWindow;
} // namespace platform

/// @brief 应用运行期宿主的内部实现细节
namespace detail {

/// @brief 渲染线程与交换链管理，定义在 `render_service.cpp`
class RenderService;

/// @brief 运行期交给窗口的宿主服务集合
///
/// 汇总平台后端与渲染线程的入口；仅在 `Application::run()` 执行期间有效，
/// 不持有任何资源的所有权。
struct HostServices {
    platform::IPlatform* platform = nullptr; ///< 平台后端；由应用拥有，可为 `nullptr`。
    RenderService* render = nullptr; ///< 渲染服务；由应用拥有，可为 `nullptr`。
};

/// @brief 当前宿主服务
/// @return 服务指针；`Application::run()` 之外返回 `nullptr`。
HostServices* hostServices();

/// @brief 安装或清除宿主服务
/// @param[in] services 服务集合；`nullptr` 表示清除。
void setHostServices(HostServices* services);

/// @brief 注册窗口
///
/// 注册顺序即创建顺序。
/// @param[in] window 待注册的窗口。
void registerWindow(Window& window);

/// @brief 注销窗口
/// @param[in] window 已注册的窗口；未注册时无操作。
void unregisterWindow(Window& window);

/// @brief 当前打开的窗口
/// @return 按创建顺序排列的窗口视图，在下一次注册或注销前有效。
std::span<Window* const> openWindows();

/// @brief 当前打开的窗口中"独立窗口"的数量
///
/// 浮层（`WindowOptions::owner` 非空的窗口）不算：它们随归属窗口出现与消失，不该
/// 决定应用是否还活着。
/// @return 独立窗口数量。
std::size_t primaryWindowCount();

/// @brief 关闭归属某个窗口的所有浮层
///
/// 归属窗口结束时调用。浮层自己的 `close()` 会在这里被调，因此它们也会走一遍正常
/// 的注销与资源释放。
/// @param[in] owner 正在结束的归属窗口。
void closeOwnedWindows(Window& owner);

/// @brief 当前活动窗口
/// @return 活动窗口；没有窗口时返回 `nullptr`。
Window* activeWindow();

/// @brief 设置活动窗口
/// @param[in] window 新的活动窗口；`nullptr` 表示清空。
void setActiveWindow(Window* window);

/// @brief 通知窗口注册表某个窗口已关闭
///
/// `Application` 用它在最后一个窗口关闭后退出，退出开关见
/// `ApplicationOptions::exitWhenLastWindowClosed`。
void notifyWindowClosed();

} // namespace detail
} // namespace jewel
