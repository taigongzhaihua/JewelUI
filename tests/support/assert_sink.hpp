#pragma once

#include <atomic>
#include <mutex>
#include <string>

#include "detail/assertion_hook.hpp"

namespace jewel_test {

// 收集断言失败，而不是中止测试进程。
struct AssertionRecorder {
    std::atomic<int> count{0};
    std::mutex mutex;
    std::string expression;
    std::string function;

    inline static AssertionRecorder* active = nullptr;

    static void sink(const char* expression, const char* /*file*/, int /*line*/,
                     const char* function) {
        AssertionRecorder* recorder = active;
        if (recorder == nullptr) {
            return;
        }
        const std::lock_guard<std::mutex> lock(recorder->mutex);
        ++recorder->count;
        recorder->expression = expression != nullptr ? expression : "";
        recorder->function = function != nullptr ? function : "";
    }
};

// 在对象生命周期内安装记录用的断言接收器。
class ScopedAssertionSink {
public:
    explicit ScopedAssertionSink(AssertionRecorder& recorder) {
        AssertionRecorder::active = &recorder;
        jewel::detail::setAssertionSink(&AssertionRecorder::sink);
    }

    ~ScopedAssertionSink() {
        jewel::detail::setAssertionSink(nullptr);
        AssertionRecorder::active = nullptr;
    }

    ScopedAssertionSink(const ScopedAssertionSink&) = delete;
    ScopedAssertionSink& operator=(const ScopedAssertionSink&) = delete;
    ScopedAssertionSink(ScopedAssertionSink&&) = delete;
    ScopedAssertionSink& operator=(ScopedAssertionSink&&) = delete;
};

} // namespace jewel_test
