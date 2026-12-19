#include <catch_amalgamated.hpp>

#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/ellipse_shape.hpp>
#include <jewel/graphics/gradient_brush.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <platform/api/platform.hpp>
#include <render/api/render_device.hpp>

#include <atomic>
#include <memory>
#include <thread>

namespace {

using jewel::platform::IWindow;
using jewel::render::ISwapchain;
using jewel::render::IRenderDevice;
using jewel::render::SceneSnapshot;
using jewel::render::SwapchainDesc;

// 窗口加渲染设备；本机没有 Vulkan 设备时跳过测试（CI 容器、无头会话）。
struct RenderFixture {
    RenderFixture() {
        platform = jewel::platform::createPlatform();
        if (!platform || !platform->initialize({})) {
            failure = "platform initialization failed";
            return;
        }
        jewel::platform::WindowDesc desc;
        desc.title = "JewelUI render tests";
        desc.size = {480.0f, 320.0f};
        window = platform->createWindow(desc);
        if (!window) {
            failure = "window creation failed";
            return;
        }

        device = jewel::render::createRenderDevice();
        if (!device) {
            failure = "no render backend";
            return;
        }
        if (const jewel::Result<void> initialized = device->initialize({}); !initialized) {
            failure = initialized.error().message;
            device.reset();
            return;
        }
        deviceReady = true;
    }

    ~RenderFixture() {
        if (swapchain) {
            swapchain.reset();
        }
        if (device) {
            device->shutdown();
        }
        window.reset();
        if (platform) {
            platform->shutdown();
        }
    }

    RenderFixture(const RenderFixture&) = delete;
    RenderFixture& operator=(const RenderFixture&) = delete;

    bool createSwapchain(bool vsync = true) {
        if (!deviceReady) {
            return false;
        }
        window->show();
        clientWidth = static_cast<std::uint32_t>(window->clientSize().width * window->dpiScale());
        clientHeight = static_cast<std::uint32_t>(window->clientSize().height * window->dpiScale());
        SwapchainDesc desc;
        desc.window = window.get();
        desc.width = clientWidth;
        desc.height = clientHeight;
        desc.vsync = vsync;
        auto created = device->createSwapchain(desc);
        if (!created) {
            return false;
        }
        swapchain = std::move(created).value();
        return true;
    }

    std::unique_ptr<jewel::platform::IPlatform> platform;
    std::unique_ptr<IWindow> window;
    std::unique_ptr<IRenderDevice> device;
    std::unique_ptr<ISwapchain> swapchain;
    std::uint32_t clientWidth = 0;
    std::uint32_t clientHeight = 0;
    bool deviceReady = false;
    std::string failure;
};

} // namespace

TEST_CASE("A render device reports the adapter it selected", "[render][device]") {
    RenderFixture fixture;
    if (!fixture.deviceReady) {
        WARN("render device unavailable: " << fixture.failure);
        return;
    }
    REQUIRE(fixture.createSwapchain());

    const jewel::render::DeviceInfo& info = fixture.device->info();
    CHECK_FALSE(info.name.empty());
    CHECK(info.apiVersion != 0);
    CHECK_FALSE(fixture.device->isDeviceLost());
    CHECK(fixture.device->validationErrorCount() == 0);
}

TEST_CASE("Frames present a stable clear colour", "[render][frames]") {
    RenderFixture fixture;
    if (!fixture.deviceReady) {
        WARN("render device unavailable: " << fixture.failure);
        return;
    }
    REQUIRE(fixture.createSwapchain());

    SceneSnapshot scene;
    scene.clearColor = {0.12f, 0.55f, 0.35f, 1.0f};
    for (int frame = 0; frame < 8; ++frame) {
        scene.epoch = static_cast<std::uint64_t>(frame);
        const jewel::Result<void> encoded = fixture.device->encodeFrame(*fixture.swapchain, scene);
        REQUIRE(encoded);
        CHECK(fixture.swapchain->info().imageCount >= 2);
        CHECK(fixture.swapchain->info().width == fixture.clientWidth);
        CHECK(fixture.swapchain->info().height == fixture.clientHeight);
    }
    REQUIRE(fixture.device->waitIdle());
    CHECK(fixture.device->validationErrorCount() == 0);
}

TEST_CASE("Scene items render into the swapchain without validation errors", "[render][frames]") {
    RenderFixture fixture;
    if (!fixture.deviceReady) {
        WARN("render device unavailable: " << fixture.failure);
        return;
    }
    REQUIRE(fixture.createSwapchain());

    jewel::BoxShape panel;
    panel.size = {200.0f, 120.0f};
    panel.corners = jewel::CornerRadii::uniform(12.0f);

    jewel::EllipseShape dot;
    dot.bounds = {32.0f, 32.0f, 64.0f, 64.0f};

    jewel::LinearGradientBrush gradient;
    gradient.stops = {jewel::GradientStop{0.0f, jewel::Color::fromHex(0x3366CC)},
                      jewel::GradientStop{1.0f, jewel::Color::fromHex(0xCC6633)}};

    SceneSnapshot scene;
    scene.viewport = {fixture.window->clientSize().width, fixture.window->clientSize().height};
    scene.dpiScale = fixture.window->dpiScale();

    jewel::render::ShapeItem background;
    background.shape = panel;
    background.brush = gradient;
    background.transform = jewel::Transform2D::translation({16.0f, 16.0f});
    scene.items.push_back(background);

    jewel::render::ShapeItem circle;
    circle.shape = dot;
    circle.brush = jewel::SolidBrush{jewel::Color::fromHex(0xFFFFFF)};
    scene.items.push_back(circle);

    for (int frame = 0; frame < 6; ++frame) {
        scene.epoch = static_cast<std::uint64_t>(frame);
        REQUIRE(fixture.device->encodeFrame(*fixture.swapchain, scene));
    }
    scene.damage.entireTarget = false;
    scene.damage.add(dot.bounds);
    REQUIRE(fixture.device->encodeFrame(*fixture.swapchain, scene));
    scene.damage = {};
    scene.damage.entireTarget = false;
    REQUIRE(fixture.device->encodeFrame(*fixture.swapchain, scene));
    REQUIRE(fixture.device->waitIdle());
    CHECK(fixture.device->validationErrorCount() == 0);
}

TEST_CASE("Resizing the window rebuilds the swapchain", "[render][frames]") {
    RenderFixture fixture;
    if (!fixture.deviceReady) {
        WARN("render device unavailable: " << fixture.failure);
        return;
    }
    REQUIRE(fixture.createSwapchain());

    SceneSnapshot scene;
    REQUIRE(fixture.device->encodeFrame(*fixture.swapchain, scene));
    const std::uint32_t before = fixture.swapchain->info().width;

    fixture.window->setSize({720.0f, 480.0f});
    const std::uint32_t width =
        static_cast<std::uint32_t>(fixture.window->clientSize().width * fixture.window->dpiScale());
    const std::uint32_t height = static_cast<std::uint32_t>(fixture.window->clientSize().height *
                                                            fixture.window->dpiScale());
    fixture.swapchain->requestResize(width, height);
    CHECK(fixture.swapchain->isResizePending());

    REQUIRE(fixture.device->encodeFrame(*fixture.swapchain, scene));
    CHECK_FALSE(fixture.swapchain->isResizePending());
    CHECK(fixture.swapchain->info().width != before);
    CHECK(fixture.swapchain->info().width == width);
    CHECK(fixture.swapchain->info().height == height);
    REQUIRE(fixture.device->waitIdle());
    CHECK(fixture.device->validationErrorCount() == 0);
}

TEST_CASE("GPU work from another thread is rejected", "[render][threading]") {
    RenderFixture fixture;
    if (!fixture.deviceReady) {
        WARN("render device unavailable: " << fixture.failure);
        return;
    }
    REQUIRE(fixture.createSwapchain());

    std::atomic<bool> threw{false};
    std::thread worker([&fixture, &threw] {
        try {
            fixture.device->waitIdle();
        } catch (const jewel::LogicError&) {
            threw.store(true, std::memory_order_release);
        }
    });
    worker.join();

    CHECK(threw.load(std::memory_order_acquire));
    CHECK(fixture.device->validationErrorCount() == 0);
}

TEST_CASE("Swapchain creation validates its inputs", "[render][swapchain]") {
    RenderFixture fixture;
    if (!fixture.deviceReady) {
        WARN("render device unavailable: " << fixture.failure);
        return;
    }

    jewel::render::SwapchainDesc noWindow;
    noWindow.width = 64;
    noWindow.height = 64;
    const auto missingWindow = fixture.device->createSwapchain(noWindow);
    REQUIRE_FALSE(missingWindow);
    CHECK(missingWindow.error().code == jewel::ErrorCode::InvalidArgument);

    jewel::render::SwapchainDesc empty;
    empty.window = fixture.window.get();
    const auto emptySize = fixture.device->createSwapchain(empty);
    REQUIRE_FALSE(emptySize);
    CHECK(emptySize.error().code == jewel::ErrorCode::InvalidArgument);
}
