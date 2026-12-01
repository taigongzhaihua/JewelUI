#include <jewel/jewel.hpp>
#include <platform/api/platform.hpp>
#include <render/api/render_device.hpp>

#include <atomic>
#include <chrono>
#include <cstdint>
#include <functional>
#include <iostream>
#include <memory>
#include <thread>

namespace {

/// Single-producer/single-consumer size hand-off: the UI thread publishes the
/// client area in pixels, the render thread picks up the latest value.
class WindowSizeMailbox {
public:
    void publish(std::uint32_t width, std::uint32_t height) {
        width_.store(width, std::memory_order_relaxed);
        height_.store(height, std::memory_order_relaxed);
        pending_.store(true, std::memory_order_release);
    }

    bool consume(std::uint32_t& width, std::uint32_t& height) {
        if (!pending_.exchange(false, std::memory_order_acquire)) {
            return false;
        }
        width = width_.load(std::memory_order_relaxed);
        height = height_.load(std::memory_order_relaxed);
        return true;
    }

private:
    std::atomic<std::uint32_t> width_{0};
    std::atomic<std::uint32_t> height_{0};
    std::atomic<bool> pending_{false};
};

/// Window events that matter to the render loop. onCloseRequested runs before
/// the HWND is destroyed, which is where the GPU resources are released.
class WindowEvents final : public jewel::platform::IInputSink {
public:
    void onPointerEvent(const jewel::platform::PointerEvent&) override {}
    void onKeyEvent(const jewel::platform::KeyEvent&) override {}
    void onTextEvent(const jewel::platform::TextEvent&) override {}
    void onFocusEvent(const jewel::platform::FocusEvent&) override {}
    void onDpiChanged(float) override {
        if (onResize) {
            onResize();
        }
    }
    void onResized(jewel::platform::Size) override {
        if (onResize) {
            onResize();
        }
    }

    void onCloseRequested() override {
        if (!closing.exchange(true)) {
            if (onClose) {
                onClose();
            }
        }
    }

    std::atomic<bool> closing{false};
    std::function<void()> onResize;
    std::function<void()> onClose;
};

int runRenderLoop(jewel::platform::IWindow& window, WindowSizeMailbox& size,
                  const std::atomic<bool>& stop) {
    auto device = jewel::render::createRenderDevice();
    if (!device) {
        jewel::log(jewel::LogLevel::Error, "no render backend is available");
        return 1;
    }
    if (const jewel::Result<void> initialized = device->initialize({}); !initialized) {
        jewel::log(jewel::LogLevel::Error, initialized.error().message);
        return 1;
    }

    jewel::render::SwapchainDesc desc;
    desc.window = &window;
    if (!size.consume(desc.width, desc.height)) {
        jewel::log(jewel::LogLevel::Error, "the window size never arrived");
        return 1;
    }

    auto created = device->createSwapchain(desc);
    if (!created) {
        jewel::log(jewel::LogLevel::Error, created.error().message);
        device->shutdown();
        return 1;
    }
    const std::unique_ptr<jewel::render::ISwapchain> swapchain = std::move(created).value();

    jewel::log(jewel::LogLevel::Info, "rendering with " + device->info().name + " into a " +
                                          swapchain->info().format + " swapchain (" +
                                          std::to_string(swapchain->info().imageCount) +
                                          " images)");

    jewel::render::SceneSnapshot scene;
    scene.clearColor = {0.11f, 0.42f, 0.35f, 1.0f};

    int result = 0;
    auto nextFrame = std::chrono::steady_clock::now();
    while (!stop.load(std::memory_order_acquire)) {
        if (std::uint32_t width = 0, height = 0; size.consume(width, height)) {
            swapchain->requestResize(width, height);
        }
        if (const jewel::Result<void> encoded = device->encodeFrame(*swapchain, scene);
            !encoded) {
            // A surface that went away during shutdown is expected; anything else is not.
            if (encoded.error().code != jewel::ErrorCode::DeviceLost) {
                jewel::log(jewel::LogLevel::Warning, encoded.error().message);
            }
            break;
        }
        nextFrame += std::chrono::milliseconds(16);
        std::this_thread::sleep_until(nextFrame);
    }

    device->waitIdle();
    return result;
}

} // namespace

int main() {
    std::cout << "JewelUI " << jewel::versionString() << '\n';

    // S0.6 drives the platform and render layers directly; Application takes this
    // over in S0.7 once the UI and window layers exist.
    auto platform = jewel::platform::createPlatform();
    if (!platform) {
        jewel::log(jewel::LogLevel::Error, "no platform backend is available");
        return 1;
    }
    if (const jewel::Result<void> initialized = platform->initialize({}); !initialized) {
        jewel::log(jewel::LogLevel::Error, initialized.error().message);
        return 1;
    }

    jewel::platform::WindowDesc desc;
    desc.title = "JewelUI";
    desc.size = {960.0f, 640.0f};

    const std::unique_ptr<jewel::platform::IWindow> window = platform->createWindow(desc);
    if (!window) {
        platform->shutdown();
        return 1;
    }

    WindowSizeMailbox size;
    const auto publishSize = [&window, &size] {
        const jewel::platform::Size client = window->clientSize();
        const float scale = window->dpiScale();
        size.publish(static_cast<std::uint32_t>(client.width * scale),
                     static_cast<std::uint32_t>(client.height * scale));
    };

    std::atomic<bool> stop{false};
    std::thread renderThread;
    int renderResult = 0;

    WindowEvents events;
    events.onResize = publishSize;
    events.onClose = [&] {
        stop.store(true, std::memory_order_release);
        if (renderThread.joinable()) {
            renderThread.join();
        }
    };
    window->setInputSink(&events);

    window->show();
    publishSize();
    renderThread = std::thread([&] { renderResult = runRenderLoop(*window, size, stop); });

    platform->runMessageLoop();

    window->setInputSink(nullptr);
    stop.store(true, std::memory_order_release);
    if (renderThread.joinable()) {
        renderThread.join();
    }

    platform->shutdown();
    return renderResult;
}
