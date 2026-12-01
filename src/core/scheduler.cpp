#include <jewel/core/scheduler.hpp>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <deque>
#include <memory>
#include <mutex>
#include <optional>
#include <thread>
#include <utility>
#include <vector>

#include <jewel/core/log.hpp>

namespace jewel {
namespace {

thread_local std::stop_token t_currentStopToken{};

std::size_t computeWorkerCount() noexcept {
    const unsigned hardware = std::thread::hardware_concurrency();
    const unsigned workers = hardware > 2 ? std::min(4u, hardware - 2) : 1u;
    return std::max(1u, workers);
}

std::size_t ioWorkerCount() noexcept {
    return std::max(2u, std::thread::hardware_concurrency() / 2);
}

/// Per-lane worker pool with per-worker deques and stealing from idle workers.
class WorkerPool {
public:
    explicit WorkerPool(std::size_t workerCount) {
        workers_.reserve(workerCount);
        for (std::size_t index = 0; index < workerCount; ++index) {
            workers_.push_back(std::make_unique<Worker>());
        }
        for (const std::unique_ptr<Worker>& worker : workers_) {
            worker->thread = std::thread([this, raw = worker.get()] { runWorker(*raw); });
        }
    }

    WorkerPool(const WorkerPool&) = delete;
    WorkerPool& operator=(const WorkerPool&) = delete;

    ~WorkerPool() { shutdown(); }

    void submit(std::function<void()> fn, std::stop_token token) {
        if (stopping_.load(std::memory_order_acquire)) {
            return;
        }
        const std::lock_guard<std::mutex> gate(gateMutex_);
        Worker& target = leastLoaded();
        target.queue.push_back(Job{std::move(fn), token});
        gateCv_.notify_all();
    }

    void shutdown() noexcept {
        if (stopping_.exchange(true, std::memory_order_acq_rel)) {
            return;
        }
        {
            const std::lock_guard<std::mutex> gate(gateMutex_);
            for (const std::unique_ptr<Worker>& worker : workers_) {
                worker->queue.clear();
            }
        }
        gateCv_.notify_all();
        for (const std::unique_ptr<Worker>& worker : workers_) {
            if (worker->thread.joinable()) {
                worker->thread.join();
            }
        }
    }

    std::size_t size() const noexcept { return workers_.size(); }

private:
    struct Job {
        std::function<void()> fn;
        std::stop_token token;
    };

    struct Worker {
        std::deque<Job> queue;
        std::thread thread;
    };

    Worker& leastLoaded() {
        Worker* best = workers_.front().get();
        std::size_t bestSize = best->queue.size();
        for (const std::unique_ptr<Worker>& worker : workers_) {
            const std::size_t size = worker->queue.size();
            if (size < bestSize) {
                best = worker.get();
                bestSize = size;
            }
        }
        return *best;
    }

    /// Takes a job from the worker's own deque (LIFO keeps caches warm).
    std::optional<Job> takeOwn(Worker& self) {
        const std::lock_guard<std::mutex> gate(gateMutex_);
        if (self.queue.empty()) {
            return std::nullopt;
        }
        Job job = std::move(self.queue.back());
        self.queue.pop_back();
        return job;
    }

    /// Steals the oldest job of another worker.
    std::optional<Job> steal(Worker& self) {
        const std::lock_guard<std::mutex> gate(gateMutex_);
        for (const std::unique_ptr<Worker>& worker : workers_) {
            Worker& other = *worker;
            if (&other == &self || other.queue.empty()) {
                continue;
            }
            Job job = std::move(other.queue.front());
            other.queue.pop_front();
            return job;
        }
        return std::nullopt;
    }

    bool hasWork() const noexcept {
        for (const std::unique_ptr<Worker>& worker : workers_) {
            if (!worker->queue.empty()) {
                return true;
            }
        }
        return false;
    }

    void runWorker(Worker& self) {
        for (;;) {
            if (auto job = takeOwn(self)) {
                execute(*job);
                continue;
            }
            if (auto job = steal(self)) {
                execute(*job);
                continue;
            }

            std::unique_lock<std::mutex> gate(gateMutex_);
            gateCv_.wait(gate, [this] {
                return stopping_.load(std::memory_order_acquire) || hasWork();
            });
            if (stopping_.load(std::memory_order_acquire)) {
                return;
            }
        }
    }

    void execute(Job& job) noexcept {
        const std::stop_token previous = t_currentStopToken;
        t_currentStopToken = job.token;
        try {
            job.fn();
        } catch (...) {
            detail::reportUnhandledException(std::current_exception());
        }
        t_currentStopToken = previous;
    }

    std::vector<std::unique_ptr<Worker>> workers_;
    std::atomic<bool> stopping_{false};

    // Guards every worker queue and gates the workers' idle wait.
    mutable std::mutex gateMutex_;
    std::condition_variable gateCv_;
};

} // namespace

std::stop_token currentStopToken() noexcept {
    return t_currentStopToken;
}

struct Scheduler::Impl {
    explicit Impl(std::size_t backgroundWorkers)
        : compute(computeWorkerCount()), io(ioWorkerCount()), background(backgroundWorkers) {}

    WorkerPool compute;
    WorkerPool io;
    WorkerPool background;
};

Scheduler::Scheduler() : impl_(std::make_unique<Impl>(1)) {}

Scheduler::~Scheduler() {
    if (impl_) {
        impl_->compute.shutdown();
        impl_->io.shutdown();
        impl_->background.shutdown();
    }
}

Scheduler& Scheduler::instance() {
    static Scheduler scheduler;
    return scheduler;
}

void Scheduler::post(Lane lane, std::function<void()> fn) {
    post(lane, std::move(fn), std::stop_token{});
}

void Scheduler::post(Lane lane, std::function<void()> fn, std::stop_token token) {
    if (!fn) {
        return;
    }
    switch (lane) {
    case Lane::Compute:
        impl_->compute.submit(std::move(fn), token);
        break;
    case Lane::IO:
        impl_->io.submit(std::move(fn), token);
        break;
    case Lane::Background:
        impl_->background.submit(std::move(fn), token);
        break;
    }
}

void Scheduler::shutdown() {
    if (!impl_) {
        return;
    }
    impl_->compute.shutdown();
    impl_->io.shutdown();
    impl_->background.shutdown();
}

std::size_t Scheduler::workerCount(Lane lane) const noexcept {
    switch (lane) {
    case Lane::Compute:
        return impl_->compute.size();
    case Lane::IO:
        return impl_->io.size();
    case Lane::Background:
        return impl_->background.size();
    }
    return 0;
}

} // namespace jewel
