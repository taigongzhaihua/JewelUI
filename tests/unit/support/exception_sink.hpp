#pragma once

#include <atomic>
#include <exception>

#include "detail/exception_hook.hpp"

namespace jewel_test {

/// Counts exceptions reported through the unhandled-exception hook.
struct ExceptionRecorder {
    std::atomic<int> count{0};

    inline static ExceptionRecorder* active = nullptr;

    static void handler(std::exception_ptr) noexcept {
        if (ExceptionRecorder* recorder = active) {
            recorder->count.fetch_add(1, std::memory_order_relaxed);
        }
    }
};

/// Installs the counting handler for the lifetime of the object.
class ScopedExceptionHandler {
public:
    explicit ScopedExceptionHandler(ExceptionRecorder& recorder) {
        ExceptionRecorder::active = &recorder;
        jewel::detail::setUnhandledExceptionHandler(&ExceptionRecorder::handler);
    }

    ~ScopedExceptionHandler() {
        jewel::detail::setUnhandledExceptionHandler(nullptr);
        ExceptionRecorder::active = nullptr;
    }

    ScopedExceptionHandler(const ScopedExceptionHandler&) = delete;
    ScopedExceptionHandler& operator=(const ScopedExceptionHandler&) = delete;
    ScopedExceptionHandler(ScopedExceptionHandler&&) = delete;
    ScopedExceptionHandler& operator=(ScopedExceptionHandler&&) = delete;
};

} // namespace jewel_test
