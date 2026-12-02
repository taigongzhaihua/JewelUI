#pragma once

// Shared scaffolding for the golden image tests: platform, device, off-screen
// target, pixel helpers and the analytic checks they compare against.

#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/color.hpp>
#include <jewel/graphics/solid_brush.hpp>

#include <algorithm>
#include <catch_amalgamated.hpp>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <memory>
#include <platform/api/platform.hpp>
#include <render/api/render_device.hpp>
#include <string>
#include <vector>

namespace jewel::golden {

inline constexpr std::uint32_t kTargetSize = 128;

// Names the tests use unqualified once they pull in this namespace.
using ::jewel::BoxShape;
using ::jewel::Brush;
using ::jewel::Color;
using ::jewel::CornerRadii;
using ::jewel::Rect;
using ::jewel::rectShape;
using ::jewel::Shape;
using ::jewel::SolidBrush;
using ::jewel::Transform2D;
using render::SceneSnapshot;
using render::ShapeItem;
using render::ShapePaint;

struct Image {
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    std::vector<std::uint8_t> pixels;

    std::size_t index(int x, int y) const {
        return (static_cast<std::size_t>(y) * width + static_cast<std::size_t>(x)) * 4u;
    }

    std::uint8_t channel(int x, int y, int component) const {
        return pixels[index(x, y) + static_cast<std::size_t>(component)];
    }

    /// Linear coverage of a white shape painted over a black background.
    double coverage(int x, int y) const {
        return linearFromSrgb(static_cast<float>(channel(x, y, 0)) / 255.0f);
    }

    /// Total covered area in pixels.
    double area() const {
        double total = 0.0;
        for (std::uint32_t y = 0; y < height; ++y) {
            for (std::uint32_t x = 0; x < width; ++x) {
                total += coverage(static_cast<int>(x), static_cast<int>(y));
            }
        }
        return total;
    }

    /// Linear coverage of an opaque shape of any colour over a black background:
    /// the brightest channel is the coverage signal whatever hue was painted.
    double mask(int x, int y) const {
        float value = 0.0f;
        for (int component = 0; component < 3; ++component) {
            value = std::max(value,
                             linearFromSrgb(static_cast<float>(channel(x, y, component)) / 255.0f));
        }
        return value;
    }
};

inline void writeBmp(const Image& image, const std::string& path) {
    std::ofstream file(path, std::ios::binary);
    if (!file) {
        return;
    }
    const std::uint32_t pixelBytes = image.width * 4u * image.height;
    const std::uint32_t fileSize = 54 + pixelBytes;
    const std::uint8_t header[54] = {'B',
                                     'M',
                                     static_cast<std::uint8_t>(fileSize),
                                     static_cast<std::uint8_t>(fileSize >> 8),
                                     static_cast<std::uint8_t>(fileSize >> 16),
                                     static_cast<std::uint8_t>(fileSize >> 24),
                                     0,
                                     0,
                                     0,
                                     0,
                                     54,
                                     0,
                                     0,
                                     0,
                                     40,
                                     0,
                                     0,
                                     0,
                                     static_cast<std::uint8_t>(image.width),
                                     static_cast<std::uint8_t>(image.width >> 8),
                                     static_cast<std::uint8_t>(image.width >> 16),
                                     static_cast<std::uint8_t>(image.width >> 24),
                                     static_cast<std::uint8_t>(image.height),
                                     static_cast<std::uint8_t>(image.height >> 8),
                                     static_cast<std::uint8_t>(image.height >> 16),
                                     static_cast<std::uint8_t>(image.height >> 24),
                                     1,
                                     0,
                                     32,
                                     0,
                                     0,
                                     0,
                                     0,
                                     0,
                                     static_cast<std::uint8_t>(pixelBytes),
                                     static_cast<std::uint8_t>(pixelBytes >> 8),
                                     static_cast<std::uint8_t>(pixelBytes >> 16),
                                     static_cast<std::uint8_t>(pixelBytes >> 24),
                                     0,
                                     0,
                                     0,
                                     0,
                                     0,
                                     0,
                                     0,
                                     0,
                                     0,
                                     0,
                                     0,
                                     0};
    file.write(reinterpret_cast<const char*>(header), sizeof(header));
    // BMP rows run bottom to top and store BGRA.
    std::vector<std::uint8_t> row(static_cast<std::size_t>(image.width) * 4u);
    for (std::uint32_t y = 0; y < image.height; ++y) {
        const int source = static_cast<int>(image.height - 1 - y);
        for (std::uint32_t x = 0; x < image.width; ++x) {
            row[x * 4u + 0u] = image.channel(static_cast<int>(x), source, 2);
            row[x * 4u + 1u] = image.channel(static_cast<int>(x), source, 1);
            row[x * 4u + 2u] = image.channel(static_cast<int>(x), source, 0);
            row[x * 4u + 3u] = 255;
        }
        file.write(reinterpret_cast<const char*>(row.data()),
                   static_cast<std::streamsize>(row.size()));
    }
}

/// Reads JEWEL_GOLDEN_OUT without tripping the MSVC deprecation of getenv.
inline std::string outputDirectory() {
#if defined(_MSC_VER)
    char* value = nullptr;
    std::size_t length = 0;
    if (_dupenv_s(&value, &length, "JEWEL_GOLDEN_OUT") != 0 || value == nullptr) {
        return {};
    }
    std::string directory(value);
    std::free(value);
    return directory;
#else
    const char* value = std::getenv("JEWEL_GOLDEN_OUT");
    return value != nullptr ? std::string(value) : std::string{};
#endif
}

/// Platform, device, swapchain and off-screen target. Skips the test when the
/// machine has no Vulkan device.
struct Fixture {
    Fixture() {
        platform = platform::createPlatform();
        if (!platform || !platform->initialize({})) {
            failure = "platform initialization failed";
            return;
        }
        platform::WindowDesc windowDesc;
        windowDesc.title = "JewelUI golden tests";
        windowDesc.size = {160.0f, 160.0f};
        window = platform->createWindow(windowDesc);
        if (!window) {
            failure = "window creation failed";
            return;
        }
        device = render::createRenderDevice();
        if (!device) {
            failure = "no render backend";
            return;
        }
        if (const Result<void> initialized = device->initialize({}); !initialized) {
            failure = initialized.error().message;
            device.reset();
            return;
        }
        // The physical device is only chosen once a surface exists.
        window->show();
        render::SwapchainDesc swapchainDesc;
        swapchainDesc.window = window.get();
        swapchainDesc.width = static_cast<std::uint32_t>(window->clientSize().width);
        swapchainDesc.height = static_cast<std::uint32_t>(window->clientSize().height);
        auto createdSwapchain = device->createSwapchain(swapchainDesc);
        if (!createdSwapchain) {
            failure = createdSwapchain.error().message;
            device.reset();
            return;
        }
        swapchain = std::move(createdSwapchain).value();

        render::OffscreenDesc offscreenDesc;
        offscreenDesc.width = kTargetSize;
        offscreenDesc.height = kTargetSize;
        auto createdTarget = device->createOffscreenTarget(offscreenDesc);
        if (!createdTarget) {
            failure = createdTarget.error().message;
            device.reset();
            return;
        }
        target = std::move(createdTarget).value();
    }

    ~Fixture() {
        target.reset();
        swapchain.reset();
        if (device) {
            device->shutdown();
        }
        window.reset();
        if (platform) {
            platform->shutdown();
        }
    }

    Fixture(const Fixture&) = delete;
    Fixture& operator=(const Fixture&) = delete;

    bool ready() const { return device != nullptr && target != nullptr; }

    Image render(render::SceneSnapshot scene) {
        return render(std::move(scene), kTargetSize, 1.0f);
    }

    /// Renders into a fresh square target of `size` device pixels. `dpiScale`
    /// converts scene DIP to device pixels, so a 128 pixel target at 2x covers
    /// 64 DIP and every length in the scene keeps its physical size.
    Image render(render::SceneSnapshot scene, std::uint32_t size, float dpiScale) {
        render::OffscreenDesc offscreenDesc;
        offscreenDesc.width = size;
        offscreenDesc.height = size;
        auto created = device->createOffscreenTarget(offscreenDesc);
        REQUIRE(created.hasValue());
        auto offscreen = std::move(created).value();

        const float scale = dpiScale > 0.0f ? dpiScale : 1.0f;
        scene.viewport = {static_cast<float>(size) / scale, static_cast<float>(size) / scale};
        scene.dpiScale = scale;
        scene.clearColor = {0.0f, 0.0f, 0.0f, 1.0f};
        REQUIRE(device->encodeOffscreen(*offscreen, scene));

        Image image;
        image.width = offscreen->width();
        image.height = offscreen->height();
        image.pixels.resize(static_cast<std::size_t>(image.width) * image.height * 4u);
        REQUIRE(offscreen->readPixels(image.pixels));
        return image;
    }

    std::unique_ptr<platform::IPlatform> platform;
    std::unique_ptr<platform::IWindow> window;
    std::unique_ptr<render::IRenderDevice> device;
    std::unique_ptr<render::ISwapchain> swapchain;
    std::unique_ptr<render::IOffscreenTarget> target;
    std::string failure;
};

inline Fixture& fixture() {
    static Fixture instance;
    if (!instance.ready()) {
        static bool warned = false;
        if (!warned) {
            warned = true;
            WARN("render device unavailable: " << instance.failure);
        }
    }
    return instance;
}

inline void dump(const Image& image, const std::string& label) {
    const std::string directory = outputDirectory();
    if (directory.empty()) {
        return;
    }
    writeBmp(image, directory + "\\" + label + ".bmp");
}

inline Shape box(const Rect& bounds, float radius = 0.0f) {
    return rectShape(bounds, CornerRadii::uniform(radius));
}

inline render::ShapeItem
item(Shape shape, Brush brush, Transform2D transform = Transform2D::identity()) {
    render::ShapeItem shapeItem;
    shapeItem.shape = std::move(shape);
    shapeItem.brush = std::move(brush);
    shapeItem.transform = transform;
    return shapeItem;
}

/// Compares a rendered channel with the sRGB encoding of a linear value.
inline void checkChannel(std::uint8_t actual, float expectedLinear, int tolerance = 2) {
    const float expected = srgbFromLinear(expectedLinear) * 255.0f;
    CHECK(std::abs(static_cast<int>(actual) - static_cast<int>(std::lround(expected))) <=
          tolerance);
}

} // namespace jewel::golden
