#pragma once

/// @file
/// @brief 应用运行期宿主服务与窗口注册表的内部接口。
///
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。

#include <cstdint>
#include <functional>
#include <span>

#include <jewel/core/result.hpp>
#include <jewel/graphics/color.hpp>
#include <render/api/render_device.hpp>

/// @brief JewelUI 顶层命名空间
namespace jewel {

/// @brief 顶层窗口，定义在公开的 `ui` 模块
class Window;

/// @brief 提示条服务，定义在公开的 `ui` 模块
class TooltipService;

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
    TooltipService* tooltips = nullptr; ///< 提示条服务；由应用拥有，可为 `nullptr`。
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

/// @brief 消息派发嵌套深度
///
/// 平台窗口把输入/帧事件送进控件树时进入一层。深度大于 0 说明当前调用栈上有原生窗口
/// 的消息处理，此时不能销毁窗口的原生对象（它还在栈上）。
/// @return 当前嵌套层数。
int messageDispatchDepth() noexcept;

/// @brief 进入一层消息派发
void beginMessageDispatch() noexcept;

/// @brief 离开一层消息派发
void endMessageDispatch() noexcept;

/// @brief 把收尾动作推迟到当前消息派发结束之后执行
///
/// 平台消息循环在每条消息派发返回之后调用 `runDeferredUiTasks()`；不在消息派发里时
/// 立即执行。销毁窗口这类不能待在消息处理栈上的动作走这里。
/// @param[in] task 待执行的动作。
void postUiTask(std::function<void()> task);

/// @brief 执行排队中的收尾动作
///
/// 由平台消息循环（经 `Application` 安装的钩子）在每条消息派发之后调用。
void runDeferredUiTasks();

/// @brief 抽取 UI 调度器队列中的工作并刷新受影响的窗口
///
/// 由平台消息循环（经 `Application` 安装的钩子）在每条消息派发之后调用。一次抽取有
/// 数量预算，剩余工作由 `Dispatcher` 重新安排唤醒；执行后的属性变化让脏窗口补出一帧。
void pumpDispatcherTasks();

/// @brief 为带脏标记的可见窗口补出新一帧
///
/// 工作队列里的回调不在输入事件里，没有 `onPointerEvent` 的末尾呈现可借用，因此由
/// `pumpDispatcherTasks()` 统一检查。
void presentDirtyWindows();

/// @brief 窗口本色的清屏色
///
/// 普通窗口用主题表面色清屏，客户区里没有内容的地方因此仍然落在应用底色上。逐像素透明
/// 的分层窗口必须清成**全零**：离屏目标的 RGB 混合是 `SRC_ALPHA/ONE_MINUS_SRC_ALPHA`，
/// 只有底色为零时"没有画到的地方"才等于预乘表示里的完全透明。若照普通窗口那样拿表面色
/// 当底色、只把 alpha 清零，读回来的 RGB 就不是预乘值——系统按预乘合成时会把它**加**到
/// 底下的窗口上，浮层外围于是多出一圈发白的光晕（看着像窗口自带的边框），内容里的阴影
/// 也会变成亮的。
/// @param[in] surface 主题表面色。
/// @param[in] transparent 是否为逐像素透明的分层窗口。
/// @return 交给渲染线程的清屏色。
render::ClearColor clearColorFor(Color surface, bool transparent);

} // namespace detail
} // namespace jewel
