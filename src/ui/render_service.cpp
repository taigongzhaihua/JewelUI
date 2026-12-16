#include "ui/render_service.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <deque>
#include <map>
#include <mutex>
#include <platform/api/window.hpp>
#include <thread>

#include <jewel/graphics/color.hpp>

#include "text/glyph_cache.hpp"

namespace jewel::detail {

namespace {

constexpr auto kReplyTimeout = std::chrono::seconds(5);

render::ClearColor defaultClearColor() {
    return render::SceneSnapshot{}.clearColor;
}

// 当前需要编码的场景：最新录制，并用表面刷新视口，使 resize 不会采样过期几何。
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

std::uint8_t premultipliedSrgbChannel(std::uint8_t encoded, std::uint8_t alpha) {
    if (alpha == 0) {
        return 0;
    }
    if (alpha == 255) {
        return encoded;
    }
    const float coverage = static_cast<float>(alpha) / 255.0f;
    const float linearPremultiplied =
        linearFromSrgb(static_cast<float>(encoded) / 255.0f);
    const float linearStraight = std::clamp(linearPremultiplied / coverage, 0.0f, 1.0f);
    const float srgbStraight = srgbFromLinear(linearStraight);
    return static_cast<std::uint8_t>(
        std::lround(std::clamp(srgbStraight * coverage, 0.0f, 1.0f) * 255.0f));
}

class RenderService::Impl {
public:
    struct Reply {
        bool done = false;
        bool ok = false;
        std::string error;
        std::uint64_t surface = 0;
        // 分层窗口的像素：预乘 BGRA，首行在上（见 `RenderLayer`）。
        std::vector<std::uint8_t> pixels;
    };

    struct Command {
        enum class Kind {
            CreateSurface,
            DestroySurface,
            RenderOnce,
            ResizeSurface,
            ClearColor,
            CreateLayer,
            DestroyLayer,
            RenderLayer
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
        // 表面所属的窗口，用来在呈现之后请求下一帧；销毁表面时清空。
        platform::IWindow* window = nullptr;
        render::ClearColor clearColor = defaultClearColor();
        // 场景坐标是 DIP；编码器用 `dpiScale` 转换。
        float dpiScale = 1.0f;
        jewel::Size dipSize{};
        // UI 线程产出的最新帧，呈现后仍留存，使按需重新呈现不会空白。
        render::SceneSnapshot scene;
    };

    // 逐像素透明的浮层表面：一块离屏目标，渲染完把像素读回内存。
    struct LayerEntry {
        std::unique_ptr<render::IOffscreenTarget> target;
        jewel::Size dipSize{};
        float dpiScale = 1.0f;
    };

    Result<void> start(const render::DeviceDesc& desc);
    void stop();

    Result<std::uint64_t>
    createSurface(platform::IWindow& window, std::uint32_t width, std::uint32_t height);
    void destroySurface(std::uint64_t surface);
    // 立即为表面编码 `scene` 并保存为表面的最新帧，使周期循环持续呈现内容而不是
    // 空清除。
    void renderOnce(std::uint64_t surface, const render::SceneSnapshot& scene);
    // 替换已保存的场景，不阻塞等待帧。
    void submitScene(std::uint64_t surface, const render::SceneSnapshot& scene);

    void
    resizeSurface(std::uint64_t surface, std::uint32_t width, std::uint32_t height, float dpiScale);
    void setClearColor(std::uint64_t surface, render::ClearColor color);

    // 建一块逐像素透明的浮层表面（离屏目标）。
    Result<std::uint64_t>
    createLayer(std::uint32_t width, std::uint32_t height, float dpiScale);
    void destroyLayer(std::uint64_t layer);
    // 渲染浮层并取回预乘 BGRA 像素（同步，等渲染线程答完）。
    Result<std::vector<std::uint8_t>>
    renderLayer(std::uint64_t layer, const render::SceneSnapshot& scene);

    std::string deviceName() const;
    std::uint32_t validationErrorCount() const;

    // 全进程共用的字形图集（`RenderService::glyphs()` 的入口）。
    GlyphCache& glyphs() noexcept { return glyphCache_; }

private:
    void run(render::DeviceDesc desc);
    // 为所有表面各呈现一帧；返回 `false` 表示设备丢失。
    bool presentSurfaces(render::IRenderDevice& device);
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
    // 待呈现的场景，按表面合并：UI 连续提交时只保留最新的那一份，队列不会堆积。
    std::map<std::uint64_t, render::SceneSnapshot> pendingScenes_;

    // Render thread only.
    std::map<std::uint64_t, SurfaceEntry> surfaces_;
    std::map<std::uint64_t, LayerEntry> layers_;
    std::uint64_t nextSurface_ = 1;

    // 全进程共用的字形图集：设备端只有一套图集纹理与页账本，页分配因此也只能有一份。
    // 容量取设备图层的上限（一页一层），再多也放不进纹理数组。
    GlyphCache glyphCache_{1024U, render::kMaxAtlasLayers};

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
        std::map<std::uint64_t, render::SceneSnapshot> scenes;
        {
            std::unique_lock lock(mutex_);
            // 只在有新命令、新场景或停止时醒来：帧率由交换链的 vsync 决定，渲染线程
            // 不自己定一个「每 16 ms 出一次」的节拍。
            wake_.wait(lock, [this] {
                return !queue_.empty() || !pendingScenes_.empty() ||
                       stopping_.load(std::memory_order_acquire);
            });
            pending.swap(queue_);
            scenes.swap(pendingScenes_);
        }

        bool sceneChanged = !scenes.empty();
        for (Command& command : pending) {
            if (command.kind == Command::Kind::ResizeSurface) {
                sceneChanged = true;
            }
            handle(*device, command);
        }
        // 合并过的场景直接换掉表面上的那一份，不需要走一遍命令队列。
        for (auto& [surface, scene] : scenes) {
            if (const auto found = surfaces_.find(surface); found != surfaces_.end()) {
                found->second.scene = std::move(scene);
            }
        }
        if (stopping_.load(std::memory_order_acquire)) {
            break;
        }

        // `RenderOnce` 命令本身已经编码并呈现过，别再为了同一批命令多阻塞一个 vblank。
        if (sceneChanged && !presentSurfaces(*device)) {
            break;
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

bool RenderService::Impl::presentSurfaces(render::IRenderDevice& device) {
    bool ok = true;
    for (auto& [id, entry] : surfaces_) {
        if (entry.swapchain == nullptr) {
            continue;
        }
        render::SceneSnapshot scene =
            frameScene(entry.scene, entry.clearColor, entry.dipSize, entry.dpiScale);
        scene.epoch = id;
        const Result<void> encoded = device.encodeFrame(*entry.swapchain, scene);
        if (!encoded) {
            if (encoded.error().code == ErrorCode::DeviceLost) {
                jewel::log(jewel::LogLevel::Critical, encoded.error().message);
                stopping_.store(true, std::memory_order_release);
                ok = false;
            } else {
                jewel::log(jewel::LogLevel::Warning, encoded.error().message);
            }
        }
        // 呈现之后回头问 UI 线程要不要下一帧：要，才有新场景提交进来；不要，循环就
        // 停在等命令上。节拍由 `encodeFrame` 阻塞到 vblank 决定，没有定时器。
        if (entry.window != nullptr) {
            entry.window->requestFrame();
        }
    }
    return ok;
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
        entry.window = command.window;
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
    case Command::Kind::CreateLayer: {
        auto created = device.createOffscreenTarget(render::OffscreenDesc{command.width,
                                                                         command.height});
        if (!created) {
            complete(command, false, created.error().message);
            return;
        }
        const std::uint64_t id = nextSurface_++;
        LayerEntry entry;
        entry.target = std::move(created).value();
        entry.dpiScale = command.dpiScale > 0.0f ? command.dpiScale : 1.0f;
        entry.dipSize = {static_cast<float>(command.width) / entry.dpiScale,
                         static_cast<float>(command.height) / entry.dpiScale};
        layers_.emplace(id, std::move(entry));
        complete(command, true, {}, id);
        return;
    }
    case Command::Kind::DestroyLayer: {
        layers_.erase(command.surface);
        complete(command, true, {});
        return;
    }
    case Command::Kind::RenderLayer: {
        const auto found = layers_.find(command.surface);
        if (found == layers_.end() || found->second.target == nullptr) {
            complete(command, false, "the layer is gone");
            return;
        }
        // 浮层的清除色来自场景本身（alpha 为 0 表示完全透明），这里是唯一不改写它的路径：
        // 剪影由内容画出来，窗口没有自己的底色。
        render::SceneSnapshot scene =
            frameScene(command.scene, command.scene.clearColor, found->second.dipSize,
                       found->second.dpiScale);
        const Result<void> encoded = device.encodeOffscreen(*found->second.target, scene);
        if (!encoded) {
            complete(command, false, encoded.error().message);
            return;
        }
        std::vector<std::uint8_t> pixels(static_cast<std::size_t>(found->second.target->width()) *
                                         found->second.target->height() * 4U);
        const Result<void> read = found->second.target->readPixels(pixels);
        if (!read) {
            complete(command, false, read.error().message);
            return;
        }
        // RGBA → BGRA：离屏读回的是线性预乘色的 sRGB 编码，先换算成 sRGB 字节空间的
        // 预乘色（见 premultipliedSrgbChannel），再交换红蓝通道交给分层窗口。
        for (std::size_t index = 0; index + 3 < pixels.size(); index += 4) {
            const std::uint8_t alpha = pixels[index + 3];
            pixels[index] = premultipliedSrgbChannel(pixels[index], alpha);
            pixels[index + 1] = premultipliedSrgbChannel(pixels[index + 1], alpha);
            pixels[index + 2] = premultipliedSrgbChannel(pixels[index + 2], alpha);
            std::swap(pixels[index], pixels[index + 2]);
        }
        {
            std::lock_guard lock(mutex_);
            if (command.reply) {
                command.reply->pixels = std::move(pixels);
            }
        }
        complete(command, true, {});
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
    {
        std::lock_guard lock(mutex_);
        if (!running_ || stopping_.load(std::memory_order_acquire)) {
            return;
        }
        // 只保留最新的那一份：UI 线程连续提交时渲染线程不会排队，也就不会反压它。
        pendingScenes_[surface] = scene;
    }
    wake_.notify_one();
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

Result<std::uint64_t>
RenderService::Impl::createLayer(std::uint32_t width, std::uint32_t height, float dpiScale) {
    Command command;
    command.kind = Command::Kind::CreateLayer;
    command.width = width;
    command.height = height;
    command.dpiScale = dpiScale;
    return submit(std::move(command));
}

void RenderService::Impl::destroyLayer(std::uint64_t layer) {
    Command command;
    command.kind = Command::Kind::DestroyLayer;
    command.surface = layer;
    if (const Result<std::uint64_t> done = submit(std::move(command)); !done) {
        jewel::log(jewel::LogLevel::Warning, done.error().message);
    }
}

Result<std::vector<std::uint8_t>>
RenderService::Impl::renderLayer(std::uint64_t layer, const render::SceneSnapshot& scene) {
    auto reply = std::make_shared<Reply>();
    Command command;
    command.kind = Command::Kind::RenderLayer;
    command.surface = layer;
    command.scene = scene;
    command.reply = reply;
    {
        std::lock_guard lock(mutex_);
        if (!running_ || stopping_.load(std::memory_order_acquire)) {
            return Error{ErrorCode::InvalidHandle, "the render thread is not running"};
        }
        queue_.push_back(std::move(command));
    }
    wake_.notify_one();

    std::unique_lock lock(mutex_);
    if (!replyCv_.wait_for(lock, kReplyTimeout, [&reply] { return reply->done; })) {
        return Error{ErrorCode::Internal, "the render thread did not answer in time"};
    }
    if (!reply->ok) {
        return Error{ErrorCode::Internal, reply->error};
    }
    return std::move(reply->pixels);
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

GlyphCache& RenderService::glyphs() {
    return impl_->glyphs();
}

Result<std::uint64_t> RenderService::createLayer(std::uint32_t width,
                                                 std::uint32_t height,
                                                 float dpiScale) {
    return impl_->createLayer(width, height, dpiScale);
}

void RenderService::destroyLayer(std::uint64_t layer) {
    impl_->destroyLayer(layer);
}

Result<std::vector<std::uint8_t>>
RenderService::renderLayer(std::uint64_t layer, const render::SceneSnapshot& scene) {
    return impl_->renderLayer(layer, scene);
}

} // namespace jewel::detail
