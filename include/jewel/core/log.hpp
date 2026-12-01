#pragma once

// MSVC reports 199711L for __cplusplus unless /Zc:__cplusplus is passed.
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <exception>
#include <string_view>

#include <jewel/core/export.hpp>

namespace jewel {

enum class LogLevel { Trace, Debug, Info, Warning, Error, Critical };

JEWEL_API std::string_view toString(LogLevel level) noexcept;

/// Messages below this level are dropped. Defaults to LogLevel::Info.
JEWEL_API void setLogLevel(LogLevel level) noexcept;
JEWEL_API LogLevel logLevel() noexcept;

/// Writes to the debugger output (Windows) and stderr. Safe to call from any
/// thread.
JEWEL_API void log(LogLevel level, std::string_view message);

namespace detail {

/// Reports a failed assertion. The default implementation logs at Critical and
/// aborts; tests may replace it through the internal assertion hook.
JEWEL_API void assertionFailed(const char* expression, const char* file, int line,
                               const char* function) noexcept;

/// Reports an exception that escaped a user callback. Callback exceptions never
/// propagate to the caller of set(); the default implementation logs at Error
/// and Application::onUnhandledException replaces it.
JEWEL_API void reportUnhandledException(std::exception_ptr error) noexcept;

} // namespace detail

} // namespace jewel

// Contract checks that disappear in release builds; the condition is not
// evaluated there.
#if !defined(NDEBUG)
#define JEWEL_ASSERT(condition) \
    ((condition) ? static_cast<void>(0) \
                 : ::jewel::detail::assertionFailed(#condition, __FILE__, __LINE__, __func__))
#else
#define JEWEL_ASSERT(condition) static_cast<void>(0)
#endif

// Like JEWEL_ASSERT, but the condition is always evaluated.
#if !defined(NDEBUG)
#define JEWEL_VERIFY(condition) JEWEL_ASSERT(condition)
#else
#define JEWEL_VERIFY(condition) static_cast<void>((condition))
#endif
