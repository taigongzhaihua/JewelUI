#pragma once

/// @file
/// @brief 日志级别、日志输出与断言宏。

// MSVC 在未传入 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <exception>
#include <string_view>

#include <jewel/core/export.hpp>

namespace jewel {

/// @brief 日志级别，按严重程度递增。
enum class LogLevel {
    Trace,    ///< 最细粒度的跟踪信息。
    Debug,    ///< 调试信息。
    Info,     ///< 常规运行信息。
    Warning,  ///< 可恢复的异常情况。
    Error,    ///< 操作失败。
    Critical  ///< 致命错误，通常伴随终止。
};

/// @brief 日志级别的可读名称。
/// @param[in] level 目标级别。
/// @return 级别名称，例如 `"Warning"`；未知值返回 `"Unknown"`。
JEWEL_API std::string_view toString(LogLevel level) noexcept;

/// @brief 设置全局日志阈值。
///
/// 低于该级别的消息会被丢弃；默认级别为 `LogLevel::Info`。
/// @param[in] level 新的日志阈值。
/// @par 线程安全
/// 可在任意线程调用。
JEWEL_API void setLogLevel(LogLevel level) noexcept;

/// @brief 读取全局日志阈值。
/// @return 当前日志阈值。
/// @par 线程安全
/// 可在任意线程调用。
JEWEL_API LogLevel logLevel() noexcept;

/// @brief 写出一条日志。
///
/// 输出到调试器（Windows）与 `stderr`。
/// @param[in] level 消息级别。
/// @param[in] message 消息正文。
/// @par 线程安全
/// 可在任意线程调用。
JEWEL_API void log(LogLevel level, std::string_view message);

/// @brief 日志与断言钩子的内部支撑。
namespace detail {

/// @brief 报告一次断言失败。
///
/// 默认实现以 `Critical` 级别记录日志后终止进程；测试可通过内部断言
/// 钩子替换。
/// @param[in] expression 失败的断言表达式文本。
/// @param[in] file 断言所在的源文件路径。
/// @param[in] line 断言所在的源文件行号。
/// @param[in] function 断言所在的函数名。
JEWEL_API void assertionFailed(const char* expression, const char* file, int line,
                               const char* function) noexcept;

/// @brief 报告从用户回调中逃逸的异常。
///
/// 回调异常不会传播给 `set()` 的调用方；默认实现以 `Error` 级别记录，
/// `Application::onUnhandledException` 可替换该行为。
/// @param[in] error 捕获到的异常。
JEWEL_API void reportUnhandledException(std::exception_ptr error) noexcept;

} // namespace detail

} // namespace jewel

/// @brief 调试期契约检查；发布构建中不求值。
/// @param[in] condition 必须成立的条件。
#if !defined(NDEBUG)
#define JEWEL_ASSERT(condition) \
    ((condition) ? static_cast<void>(0) \
                 : ::jewel::detail::assertionFailed(#condition, __FILE__, __LINE__, __func__))
#else
#define JEWEL_ASSERT(condition) static_cast<void>(0)
#endif

/// @brief 与 `JEWEL_ASSERT` 类似，但条件始终求值。
/// @param[in] condition 必须成立的条件。
#if !defined(NDEBUG)
#define JEWEL_VERIFY(condition) JEWEL_ASSERT(condition)
#else
#define JEWEL_VERIFY(condition) static_cast<void>((condition))
#endif
