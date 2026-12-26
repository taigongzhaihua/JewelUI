#include <jewel/core/dispatcher.hpp>

#include <algorithm>
#include <condition_variable>
#include <exception>
#include <iterator>
#include <mutex>
#include <utility>
#include <vector>

#include <jewel/core/log.hpp>
#include <jewel/core/result.hpp>

namespace jewel {
namespace {

thread_local Dispatcher* t_currentDispatcher = nullptr;

} // namespace

struct Dispatcher::Impl {
    std::mutex mutex;
    std::vector<std::function<void()>> queue;
    std::function<void()> wake;
    bool wakeScheduled = false;

    // 调用方必须持有 mutex。队列非空、已注册唤醒且当前没有未消费的唤醒时，取出一次
    // 唤醒回调并置位；调用方在释放锁后执行它，避免在锁内回调宿主。
    std::function<void()> takeWakeLocked() {
        if (wakeScheduled || queue.empty() || !wake) {
            return {};
        }
        wakeScheduled = true;
        return wake;
    }
};

Dispatcher::Dispatcher() noexcept
    : impl_(std::make_shared<Impl>()), threadId_(std::this_thread::get_id()) {
    JEWEL_ASSERT(t_currentDispatcher == nullptr);
    t_currentDispatcher = this;
}

Dispatcher::~Dispatcher() {
    if (t_currentDispatcher == this) {
        t_currentDispatcher = nullptr;
    }
}

Dispatcher& Dispatcher::current() {
    JEWEL_ASSERT(t_currentDispatcher != nullptr);
    if (t_currentDispatcher == nullptr) {
        throw LogicError("Dispatcher::current() called on a thread without a dispatcher");
    }
    return *t_currentDispatcher;
}

Dispatcher* Dispatcher::tryCurrent() noexcept {
    return t_currentDispatcher;
}

bool Dispatcher::checkAccess() const noexcept {
    return std::this_thread::get_id() == threadId_;
}

void Dispatcher::verifyAccess() const {
#if !defined(NDEBUG)
    if (!checkAccess()) {
        detail::assertionFailed("checkAccess()", __FILE__, __LINE__, __func__);
    }
#endif
}

std::thread::id Dispatcher::threadId() const noexcept {
    return threadId_;
}

void Dispatcher::post(std::function<void()> fn) {
    if (!fn) {
        return;
    }
    std::function<void()> wake;
    {
        const std::lock_guard<std::mutex> lock(impl_->mutex);
        impl_->queue.push_back(std::move(fn));
        wake = impl_->takeWakeLocked();
    }
    if (wake) {
        wake();
    }
}

void Dispatcher::setWakeHandler(std::function<void()> handler) {
    std::function<void()> wake;
    {
        const std::lock_guard<std::mutex> lock(impl_->mutex);
        impl_->wake = std::move(handler);
        if (!impl_->wake) {
            impl_->wakeScheduled = false;
        } else {
            wake = impl_->takeWakeLocked();
        }
    }
    if (wake) {
        wake();
    }
}

std::size_t Dispatcher::runPending(std::size_t maxCount) {
    JEWEL_ASSERT(checkAccess());

    std::vector<std::function<void()>> batch;
    {
        const std::lock_guard<std::mutex> lock(impl_->mutex);
        if (maxCount == 0 || impl_->queue.empty()) {
            return 0;
        }
        // 本轮抽取消费掉此前安排的唤醒；执行期间新投递的工作会重新安排一次。
        impl_->wakeScheduled = false;
        const std::size_t count = std::min(maxCount, impl_->queue.size());
        batch.reserve(count);
        std::move(impl_->queue.begin(), impl_->queue.begin() + static_cast<std::ptrdiff_t>(count),
                  std::back_inserter(batch));
        impl_->queue.erase(impl_->queue.begin(),
                           impl_->queue.begin() + static_cast<std::ptrdiff_t>(count));
    }

    for (const std::function<void()>& job : batch) {
        try {
            job();
        } catch (...) {
            detail::reportUnhandledException(std::current_exception());
        }
    }

    std::function<void()> wake;
    {
        const std::lock_guard<std::mutex> lock(impl_->mutex);
        // 预算用尽仍有剩余，或执行期间排队了新工作：让宿主下一轮再回来。
        wake = impl_->takeWakeLocked();
    }
    if (wake) {
        wake();
    }
    return batch.size();
}

std::size_t Dispatcher::pendingCount() const noexcept {
    const std::lock_guard<std::mutex> lock(impl_->mutex);
    return impl_->queue.size();
}

void Dispatcher::invoke(std::function<void()> fn) {
    invoke(std::move(fn), std::chrono::milliseconds(5000));
}

void Dispatcher::invoke(std::function<void()> fn, std::chrono::milliseconds timeout) {
    if (checkAccess()) {
        fn();
        return;
    }

    struct Latch {
        std::mutex mutex;
        std::condition_variable cv;
        bool done = false;
        std::exception_ptr error;
    };

    auto latch = std::make_shared<Latch>();
    post([latch, fn = std::move(fn)]() mutable {
        std::exception_ptr error;
        try {
            fn();
        } catch (...) {
            error = std::current_exception();
        }
        {
            const std::lock_guard<std::mutex> lock(latch->mutex);
            latch->error = error;
            latch->done = true;
        }
        latch->cv.notify_all();
    });

    std::unique_lock<std::mutex> lock(latch->mutex);
    const bool completed = latch->cv.wait_for(lock, timeout, [&latch] { return latch->done; });
    if (!completed) {
        lock.unlock();
        detail::assertionFailed("Dispatcher::invoke() timed out waiting for the owning thread",
                                __FILE__, __LINE__, __func__);
        throw LogicError("Dispatcher::invoke() timed out waiting for the owning thread");
    }

    const std::exception_ptr error = latch->error;
    lock.unlock();
    if (error != nullptr) {
        std::rethrow_exception(error);
    }
}

} // namespace jewel
