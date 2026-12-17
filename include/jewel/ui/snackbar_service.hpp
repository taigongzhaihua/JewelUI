#pragma once

/// @file
/// @brief 消息条服务 `SnackbarService`：窗口级队列、存留策略与结果通知。

// MSVC 未启用 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/core/frame_clock.hpp>
#include <jewel/ui/command.hpp>
#include <jewel/ui/controls/snackbar_result.hpp>

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>

namespace jewel {

/// @brief 前向声明窗口类型；服务按窗口维护各自的队列。
class Window;

/// @brief 消息条的存留策略（设计 05 §7.1.16）。
enum class SnackbarTimeout : std::uint8_t {
    Auto,      ///< 按内容推导：有动作时不自动收起，长消息用 `Long`，其余用 `Short`。
    Short,     ///< 自动收起，默认 4 秒。
    Long,      ///< 自动收起，默认 10 秒。
    Indefinite ///< 不自动收起，必须由动作、关闭按钮、`Esc` 或 `dismiss()` 结束。
};

/// @brief 新消息与当前/排队消息冲突时的策略。
enum class SnackbarPolicy : std::uint8_t {
    Queue,   ///< 排队等待，按优先级与到达顺序显示。
    Replace, ///< 清掉排队项并收起当前消息，然后立即显示新消息。
    Coalesce ///< 按 `key` 合并：更新尚未显示的同键项，或原地刷新正在显示的同键项。
};

/// @brief 排队与抢占优先级：数值越大越先显示。
enum class SnackbarPriority : std::uint8_t {
    Low = 0,    ///< 低优先级：队列满时最先被丢弃。
    Normal = 1, ///< 默认优先级。
    High = 2    ///< 高优先级：插到普通消息前面。
};

/// @brief 一条消息条的凭据：用于 `dismiss()` 或查询。
struct SnackbarTicket {
    std::uint64_t id = 0; ///< 服务内部编号；0 表示无效凭据。

    /// @brief 是否持有有效凭据。
    /// @return 编号非零时为 `true`。
    explicit operator bool() const noexcept { return id != 0; }

    /// @brief 比较两张凭据。
    /// @param[in] other 另一张凭据。
    /// @return 编号相同时为 `true`。
    bool operator==(const SnackbarTicket& other) const noexcept = default;
};

/// @brief 一次消息条显示的请求（内容、动作与存留策略）。
struct SnackbarRequest {
    std::string message;       ///< 消息文字，UTF-8 编码。
    std::string actionLabel;   ///< 动作按钮文字；空表示没有动作按钮。
    Command onAction;          ///< 用户激活动作按钮时执行；空表示无动作。
    bool closeIcon = false;    ///< 是否显式显示关闭图标按钮。
    SnackbarTimeout timeout = SnackbarTimeout::Auto;      ///< 存留策略。
    std::optional<std::chrono::milliseconds> duration;    ///< 精确覆盖时长；0 表示不自动收起。
    SnackbarPolicy policy = SnackbarPolicy::Queue;        ///< 与当前/排队消息冲突时的策略。
    SnackbarPriority priority = SnackbarPriority::Normal; ///< 排队优先级。
    std::string key;                                      ///< `Coalesce` 使用的合并键。
    std::function<void(SnackbarResult)> onClosed;         ///< 结束时调用一次的回调。
};

/// @brief 窗口级消息条服务：管理每个窗口的消息条队列、存留计时与结果通知。
///
/// 同一窗口同一时刻只显示一条消息条，其余按优先级与到达顺序排队；当前一条的退出
/// 过渡结束后才显示下一条。`Window::showSnackbar()` 仍是底层逃生口，本服务在其上
/// 负责策略：存留时间解析、超时与手动关闭、替换与合并、窗口关闭时的清理。
///
/// @par 存留时间
/// 时长在消息条真正显示、出现过渡完成之后才开始计时；指针停在消息条上或键盘焦点
/// 在消息条上时暂停，离开后从剩余时间继续。`SnackbarTimeout::Auto` 在带动作时解析
/// 为不自动收起（MD3 要求可操作的消息条不自动消失），长文本或多行文本解析为 10 秒，
/// 其余解析为 4 秒。解析为不自动收起且没有动作的消息条会自动显示关闭按钮。超时以
/// `SnackbarResult::TimedOut` 结束。
///
/// @par 线程安全
/// 仅限 UI 线程。服务不拥有窗口：窗口关闭时队列随之清理，回调以 `Cancelled` 结束。
class JEWEL_API SnackbarService {
public:
    /// @brief 短消息的默认驻留时间（4 秒）。
    static constexpr std::chrono::milliseconds kShortTimeout{4000};

    /// @brief 长消息的默认驻留时间（10 秒）。
    static constexpr std::chrono::milliseconds kLongTimeout{10000};

    /// @brief 构造空服务。
    SnackbarService();

    /// @brief 销毁服务；仍绑定的窗口会被解除绑定，不再回调。
    ~SnackbarService();

    /// @brief 禁止复制：服务独占队列与计时状态。
    SnackbarService(const SnackbarService&) = delete;

    /// @brief 禁止复制赋值：服务独占队列与计时状态。
    SnackbarService& operator=(const SnackbarService&) = delete;

    /// @brief 请求显示一条消息条。
    /// @param[in] request 消息内容、动作与存留策略。
    /// @param[in] target 目标窗口；传入 `nullptr` 时使用 `Application::activeWindow()`。
    /// @return 请求凭据。非零编号不保证请求仍在队列中；被淘汰时回调收到 `Cancelled`。
    /// @throws jewel::Error 目标窗口已关闭，或没有可用的窗口时。
    SnackbarTicket show(SnackbarRequest request, Window* target = nullptr);

    /// @brief 取消或收起一张凭据对应的消息条。
    ///
    /// 正在显示的会触发收起过渡并以 `result` 结束；仍在排队的直接从队列移除并回调
    /// `onClosed(result)`。凭据已无效时无操作。
    /// @param[in] ticket 凭据。
    /// @param[in] result 结束结果；默认是 `SnackbarResult::Dismissed`。
    void dismiss(SnackbarTicket ticket, SnackbarResult result = SnackbarResult::Dismissed);

    /// @brief 收起某个窗口正在显示的消息条，排队项保留。
    /// @param[in] window 目标窗口。
    /// @param[in] result 结束结果。
    void dismissCurrent(Window& window, SnackbarResult result = SnackbarResult::Dismissed);

    /// @brief 清空某个窗口的消息条：当前项以 `result` 收起，排队项立即以 `result` 结束。
    /// @param[in] window 目标窗口。
    /// @param[in] result 结束结果。
    void dismissAll(Window& window, SnackbarResult result = SnackbarResult::Dismissed);

    /// @brief 清空所有窗口的消息条。
    /// @param[in] result 结束结果。
    void dismissAll(SnackbarResult result = SnackbarResult::Dismissed);

    /// @brief 某个窗口当前是否显示着消息条。
    /// @param[in] window 目标窗口。
    /// @return 有正在显示（未开始收起）的消息条时为 `true`。
    bool isShowing(const Window& window) const noexcept;

    /// @brief 某个窗口正在排队（尚未显示）的消息条数量。
    /// @param[in] window 目标窗口。
    /// @return 排队数量。
    std::size_t queuedCount(const Window& window) const noexcept;

    /// @brief 某个窗口正在显示的消息条凭据。
    /// @param[in] window 目标窗口。
    /// @return 当前项的凭据，收起过渡期间仍可取得；没有当前项时编号为 0。
    SnackbarTicket currentTicket(const Window& window) const noexcept;

    /// @brief 单个窗口允许排队的最大条数。
    /// @return 队列上限；默认 16。
    std::size_t maxQueued() const noexcept;

    /// @brief 设置单个窗口允许排队的最大条数。
    /// @param[in] value 队列上限；0 表示不排队（新消息在队列满时立即丢弃）。
    void maxQueued(std::size_t value) noexcept;

    /// @brief 推进所有窗口的存留计时。
    ///
    /// 由窗口的帧循环与输入事件自动调用；独立宿主也可以自己节拍调用。测试可以传入
    /// 受控时间点。
    /// @param[in] now 当前单调时间。
    void tick(FrameTimePoint now = FrameClock::now());

private:
    friend class Window;

    void tickWindow(Window& window, FrameTimePoint now);
    void windowClosing(Window& window);
    void bindWindow(Window& window, bool bind);
    void requestWindowFrame(Window& window, std::chrono::milliseconds delay);
    std::optional<std::chrono::milliseconds> nextWake(const Window& window) const;

    class Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace jewel
