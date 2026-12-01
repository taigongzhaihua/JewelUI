#include <jewel/core/log.hpp>

#include <atomic>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <string>

#include "detail/assertion_hook.hpp"
#include "detail/exception_hook.hpp"

#if defined(_WIN32)
#if !defined(WIN32_LEAN_AND_MEAN)
#define WIN32_LEAN_AND_MEAN
#endif
#if !defined(NOMINMAX)
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace jewel {
namespace {

std::atomic<LogLevel> g_minLevel{LogLevel::Info};
std::atomic<detail::AssertionSink> g_assertionSink{nullptr};
std::atomic<detail::UnhandledExceptionHandler> g_exceptionHandler{nullptr};
std::mutex g_logMutex;

void writeLine(const char* text, std::size_t length) noexcept {
    const std::lock_guard<std::mutex> lock(g_logMutex);
    std::fwrite(text, 1, length, stderr);
    std::fflush(stderr);
#if defined(_WIN32)
    ::OutputDebugStringA(text);
#endif
}

} // namespace

std::string_view toString(LogLevel level) noexcept {
    switch (level) {
    case LogLevel::Trace:
        return "trace";
    case LogLevel::Debug:
        return "debug";
    case LogLevel::Info:
        return "info";
    case LogLevel::Warning:
        return "warning";
    case LogLevel::Error:
        return "error";
    case LogLevel::Critical:
        return "critical";
    }
    return "unknown";
}

void setLogLevel(LogLevel level) noexcept {
    g_minLevel.store(level, std::memory_order_relaxed);
}

LogLevel logLevel() noexcept {
    return g_minLevel.load(std::memory_order_relaxed);
}

void log(LogLevel level, std::string_view message) {
    if (static_cast<int>(level) < static_cast<int>(g_minLevel.load(std::memory_order_relaxed))) {
        return;
    }

    std::string line;
    line.reserve(message.size() + 16);
    line += '[';
    line += toString(level);
    line += "] ";
    line.append(message.data(), message.size());
    line += '\n';
    writeLine(line.c_str(), line.size());
}

namespace detail {

void assertionFailed(const char* expression, const char* file, int line,
                     const char* function) noexcept {
    if (const AssertionSink sink = g_assertionSink.load(std::memory_order_acquire);
        sink != nullptr) {
        sink(expression, file, line, function);
        return;
    }

    char buffer[1024];
    std::snprintf(buffer, sizeof(buffer), "[critical] assertion failed: %s\n  at %s:%d (%s)\n",
                  expression != nullptr ? expression : "", file != nullptr ? file : "", line,
                  function != nullptr ? function : "");
    writeLine(buffer, std::strlen(buffer));
    std::abort();
}

void setAssertionSink(AssertionSink sink) noexcept {
    g_assertionSink.store(sink, std::memory_order_release);
}

void reportUnhandledException(std::exception_ptr error) noexcept {
    if (const UnhandledExceptionHandler handler = g_exceptionHandler.load(std::memory_order_acquire);
        handler != nullptr) {
        handler(error);
        return;
    }

    const char* message = "unknown exception";
    try {
        if (error != nullptr) {
            std::rethrow_exception(error);
        }
    } catch (const std::exception& exception) {
        message = exception.what();
    } catch (...) {
    }

    try {
        log(LogLevel::Error, std::string("unhandled exception: ") + message);
    } catch (...) {
        // Reporting must never throw out of a noexcept callback boundary.
    }
}

void setUnhandledExceptionHandler(UnhandledExceptionHandler handler) noexcept {
    g_exceptionHandler.store(handler, std::memory_order_release);
}

} // namespace detail
} // namespace jewel
