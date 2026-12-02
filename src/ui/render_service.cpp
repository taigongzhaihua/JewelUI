#include "ui/render_service.hpp"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <map>
#include <mutex>
#include <platform/api/window.hpp>
#include <thread>

namespace jewel::detail {

namespace {

constexpr auto kFrameInterval = std::chrono::milliseconds(16);
constexpr auto kReplyTimeout = std::chrono::seconds(5);

render::ClearColor defaultClearColor() {
    return render::SceneSnapshot{}.clearColor;
}

/// The scene as it has to be encoded now: the latest recording, with the viewport
/// refreshed from the surface so a resize never samples stale geometry.
render::SceneSnapshot frameScene(const render::SceneSnapshot& latest,
                                 const render::ClearColor& clearColor,
                                 jewel::Size dipSize,
                                 float dpiScale) {
    render::SceneSnapshot scene = latest;
    scene.clearColor = clearColor;
    scene.viewport = dipSize;
    scene.dpiScale = dpiScale > 0.0f ? dpiScale : 1.0f;
    scene.damage.entireTarget = true;
    return scene;
}

} // namespace

class RenderService::Impl {
public:
    struct Reply {
        bool done = false;
        bool ok = false;
        std::string error;
        std::uint64_t surface = 0;
    };

    struct Command {
        enum class Kind {
            CreateSurface,
            DestroySurface,
            RenderOnce,
            SetScene,
            ResizeSurface,
            ClearColor
        };

        Kind kind = Kind::CreateSurface;
        platform::IWindow* window = nullptr;
        std::uint32_t width = 0;
        std::uint32_t height = 0;
        float dpiScale = 1.0f;
        std::uint64_t surface = 0;
        render::ClearColor color{};
        render::SceneSnapshot scene;
        std::shared_ptr<Reply> reply;
    };

    struct SurfaceEntry {
        std::unique_ptr<render::ISwapchain> swapchain;
        render::ClearColor clearColor = defaultClearColor();
        /// Scene coordinates are DIP; the encoder converts with dpiScale.
        float dpiScale = 1.0f;
        jewel::Size dipSize{};
        /// Latest frame the UI thread produced; the periodic loop keeps presenting
        /// it so a resized or uncovered window is never left blank.
        render::SceneSnapshot scene;
    };

    Result<void> start(const render::DeviceDesc& desc);
    void stop();

    Result<std::uint64_t>
    createSurface(platform::IWindow& window, std::uint32_t width, std::uint32_t height);
    void destroySurface(std::uint64_t surface);
    /// Encodes `scene` for the surface right away and keeps it as the surface's
    /// latest frame, so the periodic loop keeps presenting content instead of an
    /// empty clear.
    void renderOnce(std::uint64_t surface, const render::SceneSnapshot& scene);
    /// Replaces the stored scene without blocking on a frame.
    void submitScene(std::uint64_t surface, const render::SceneSnapshot& scene);

    void
    resizeSurface(std::uint64_t surface, std::uint32_t width, std::uint32_t height, float dpiScale);
    void setClearColor(std::uint64_t surface, render::ClearColor color);

    std::string deviceName() const;
    std::uint32_t validationErrorCount() const;

private:
    void run(render::DeviceDesc desc);
    void handle(render::IRenderDevice& device, Command& command);
    void complete(const Command& command, bool ok, std::string error, std::uint64_t surface = 0);
    Result<std::uint64_t> submit(Command command);
    void enqueue(Command command);

    std::thread thread_;
    mutable std::mutex mutex_;
    std::condition_variable wake_;
    std::condition_variable replyCv_;
    std::condition_variable startCv_;
    std::deque<Command> queue_;

    // Render thread only.
    std::map<std::uint64_t, SurfaceEntry> surfaces_;
    std::uint64_t nextSurface_ = 1;

    bool ready_ = false;
    bool running_ = false;
    std::atomic<bool> stopping_{false};
    std::string startupError_;
    std::string deviceName_;
    std::uint32_t validationErrors_ = 0;
};

Result<void> RenderService::Impl::start(const render::DeviceDesc& desc) {
    {
        std::lock_guard lock(mutex_);
        if (running_) {
            return {};
        }
        ready_ = false;
        startupError_.clear();
        stopping_.store(false, std::memory_order_release);
    }

    thread_ = std::thread([this, desc] { run(desc); });

    std::unique_lock lock(mutex_);
    startCv_.wait(lock, [this] { return ready_; });
    if (!startupError_.empty()) {
        const std::string error = startupError_;
        lock.unlock();
        if (thread_.joinable()) {
            thread_.join();
        }
        return Error{ErrorCode::Unsupported, error};
    }
    running_ = true;
    return {};
}

void RenderService::Impl::stop() {
    if (!thread_.joinable()) {
        return;
    }
    {
        std::lock_guard lock(mutex_);
        stopping_.store(true, std::memory_order_release);
    }
    wake_.notify_all();
    thread_.join();

    std::lock_guard lock(mutex_);
    running_ = false;
    ready_ = false;
    queue_.clear();
    replyCv_.notify_all();
}

void RenderService::Impl::run(render::DeviceDesc desc) {
    std::unique_ptr<render::IRenderDevice> device = render::createRenderDevice();
    std::string error;
    if (!device) {
        error = "no render backend is available";
    } else if (const Result<void> initialized = device->initialize(desc); !initialized) {
        error = initialized.error().message;
    }

    {
        std::lock_guard lock(mutex_);
        ready_ = true;
        startupError_ = error;
    }
    startCv_.notify_all();
    if (!error.empty()) {
        return;
    }

    jewel::log(jewel::LogLevel::Info, "render thread started");

    while (true) {
        std::deque<Command> pending;
        {
            std::unique_lock lock(mutex_);
            wake_.wait_for(lock, kFrameInterval, [this] {
                return !queue_.empty() || stopping_.load(std::memory_order_acquire);
            });
            pending.swap(queue_);
        }

        for (Command& command : pending) {
            handle(*device, command);
        }
        if (stopping_.load(std::memory_order_acquire)) {
            break;
        }

        for (auto& [id, entry] : surfaces_) {
            if (entry.swapchain == nullptr) {
                continue;
            }
            // Re-presenting the last recording every tick is temporary: the frame
            // loop proper (M5) only encodes when the UI thread submitted a frame.
            render::SceneSnapshot scene =
                frameScene(entry.scene, entry.clearColor, entry.dipSize, entry.dpiScale);
            scene.epoch = id;
            if (const Result<void> encoded = device->encodeFrame(*entry.swapchain, scene);
                !encoded) {
                if (encoded.error().code == ErrorCode::DeviceLost) {
                    jewel::log(jewel::LogLevel::Critical, encoded.error().message);
                    stopping_.store(true, std::memory_order_release);
                    break;
                }
                jewel::log(jewel::LogLevel::Warning, encoded.error().message);
            }
        }

        std::lock_guard lock(mutex_);
        deviceName_ = device->info().name;
        validationErrors_ = device->validationErrorCount();
    }

    device->waitIdle();
    surfaces_.clear();
    device->shutdown();
    jewel::log(jewel::LogLevel::Info, "render thread stopped");
}

void RenderService::Impl::handle(render::IRenderDevice& device, Command& command) {
    switch (command.kind) {
    case Command::Kind::CreateSurface: {
        render::SwapchainDesc desc;
        desc.window = command.window;
        desc.width = command.width;
        desc.height = command.height;
        auto created = device.createSwapchain(desc);
        if (!created) {
            complete(command, false, created.error().message);
            return;
        }
        const std::uint64_t id = nextSurface_++;
        SurfaceEntry entry;
        entry.swapchain = std::move(created).value();
        entry.dpiScale = command.dpiScale > 0.0f ? command.dpiScale : 1.0f;
        entry.dipSize = {static_cast<float>(command.width) / entry.dpiScale,
                         static_cast<float>(command.height) / entry.dpiScale};
        surfaces_.emplace(id, std::move(entry));
        {
            std::lock_guard lock(mutex_);
            deviceName_ = device.info().name;
        }
        complete(command, true, {}, id);
        return;
    }
    case Command::Kind::DestroySurface: {
        surfaces_.erase(command.surface);
        complete(command, true, {});
        return;
    }
    case Command::Kind::RenderOnce: {
        const auto found = surfaces_.find(command.surface);
        if (found == surfaces_.end() || found->second.swapchain == nullptr) {
            complete(command, false, "the surface is gone");
            return;
        }
        found->second.scene = std::move(command.scene);
        render::SceneSnapshot scene = frameScene(found->second.scene,
                                                 found->second.clearColor,
                                                 found->second.dipSize,
                                                 found->second.dpiScale);
        scene.epoch = command.surface;
        const Result<void> encoded = device.encodeFrame(*found->second.swapchain, scene);
        if (!encoded) {
            complete(command, false, encoded.error().message);
            return;
        }
        complete(command, true, {});
        return;
    }
    case Command::Kind::SetScene: {
        if (const auto found = surfaces_.find(command.surface); found != surfaces_.end()) {
            found->second.scene = std::move(command.scene);
        }
        return;
    }
    case Command::Kind::ResizeSurface: {
        if (const auto found = surfaces_.find(command.surface); found != surfaces_.end()) {
            found->second.swapchain->requestResize(command.width, command.height);
            if (command.dpiScale > 0.0f) {
                found->second.dpiScale = command.dpiScale;
            }
            found->second.dipSize = {static_cast<float>(command.width) / found->second.dpiScale,
                                     static_cast<float>(command.height) / found->second.dpiScale};
        }
        return;
    }
    case Command::Kind::ClearColor: {
        if (const auto found = surfaces_.find(command.surface); found != surfaces_.end()) {
            found->second.clearColor = command.color;
        }
        return;
    }
    }
}

void RenderService::Impl::complete(const Command& command,
                                   bool ok,
                                   std::string error,
                                   std::uint64_t surface) {
    if (!command.reply) {
        return;
    }
    {
        std::lock_guard lock(mutex_);
        command.reply->done = true;
        command.reply->ok = ok;
        command.reply->error = std::move(error);
        command.reply->surface = surface;
    }
    replyCv_.notify_all();
}

void RenderService::Impl::enqueue(Command command) {
    {
        std::lock_guard lock(mutex_);
        if (!running_ || stopping_.load(std::memory_order_acquire)) {
            return;
        }
        queue_.push_back(std::move(command));
    }
    wake_.notify_one();
}

Result<std::uint64_t> RenderService::Impl::submit(Command command) {
    auto reply = std::make_shared<Reply>();
    command.reply = reply;
    {
        std::lock_guard lock(mutex_);
        if (!running_ || stopping_.load(std::memory_order_acquire)) {
            return Error{ErrorCode::InvalidHandle, "the render thread is not running"};
        }
        queue_.push_back(command);
    }
    wake_.notify_one();

    std::unique_lock lock(mutex_);
    if (!replyCv_.wait_for(lock, kReplyTimeout, [&reply] { return reply->done; })) {
        return Error{ErrorCode::Internal, "the render thread did not answer in time"};
    }
    if (!reply->ok) {
        return Error{ErrorCode::Internal, reply->error};
    }
    return reply->surface;
}

Result<std::uint64_t> RenderService::Impl::createSurface(platform::IWindow& window,
                                                         std::uint32_t width,
                                                         std::uint32_t height) {
    Command command;
    command.kind = Command::Kind::CreateSurface;
    command.window = &window;
    command.width = width;
    command.height = height;
    command.dpiScale = window.dpiScale();
    return submit(command);
}

void RenderService::Impl::destroySurface(std::uint64_t surface) {
    Command command;
    command.kind = Command::Kind::DestroySurface;
    command.surface = surface;
    if (const Result<std::uint64_t> done = submit(command); !done) {
        jewel::log(jewel::LogLevel::Warning, done.error().message);
    }
}

void RenderService::Impl::renderOnce(std::uint64_t surface, const render::SceneSnapshot& scene) {
    Command command;
    command.kind = Command::Kind::RenderOnce;
    command.surface = surface;
    command.scene = scene;
    if (const Result<std::uint64_t> done = submit(std::move(command)); !done) {
        jewel::log(jewel::LogLevel::Warning, done.error().message);
    }
}

void RenderService::Impl::submitScene(std::uint64_t surface, const render::SceneSnapshot& scene) {
    Command command;
    command.kind = Command::Kind::SetScene;
    command.surface = surface;
    command.scene = scene;
    enqueue(std::move(command));
}

void RenderService::Impl::resizeSurface(std::uint64_t surface,
                                        std::uint32_t width,
                                        std::uint32_t height,
                                        float dpiScale) {
    Command command;
    command.kind = Command::Kind::ResizeSurface;
    command.surface = surface;
    command.width = width;
    command.height = height;
    command.dpiScale = dpiScale;
    enqueue(std::move(command));
}

void RenderService::Impl::setClearColor(std::uint64_t surface, render::ClearColor color) {
    Command command;
    command.kind = Command::Kind::ClearColor;
    command.surface = surface;
    command.color = color;
    enqueue(std::move(command));
}

std::string RenderService::Impl::deviceName() const {
    std::lock_guard lock(mutex_);
    return deviceName_;
}

std::uint32_t RenderService::Impl::validationErrorCount() const {
    std::lock_guard lock(mutex_);
    return validationErrors_;
}

// --- RenderService ----------------------------------------------------------

RenderService::RenderService() : impl_(std::make_unique<Impl>()) {}

RenderService::~RenderService() {
    impl_->stop();
}

Result<void> RenderService::start(const render::DeviceDesc& desc) {
    return impl_->start(desc);
}

void RenderService::stop() {
    impl_->stop();
}

Result<std::uint64_t>
RenderService::createSurface(platform::IWindow& window, std::uint32_t width, std::uint32_t height) {
    return impl_->createSurface(window, width, height);
}

void RenderService::destroySurface(std::uint64_t surface) {
    impl_->destroySurface(surface);
}

void RenderService::renderOnce(std::uint64_t surface, const render::SceneSnapshot& scene) {
    impl_->renderOnce(surface, scene);
}

void RenderService::submitScene(std::uint64_t surface, const render::SceneSnapshot& scene) {
    impl_->submitScene(surface, scene);
}

void RenderService::resizeSurface(std::uint64_t surface,
                                  std::uint32_t width,
                                  std::uint32_t height,
                                  float dpiScale) {
    impl_->resizeSurface(surface, width, height, dpiScale);
}

void RenderService::setClearColor(std::uint64_t surface, render::ClearColor color) {
    impl_->setClearColor(surface, color);
}

std::string RenderService::deviceName() const {
    return impl_->deviceName();
}

std::uint32_t RenderService::validationErrorCount() const {
    return impl_->validationErrorCount();
}

} // namespace jewel::detail
