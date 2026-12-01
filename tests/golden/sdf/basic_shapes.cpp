// Golden image checks for the SDF pipeline.
//
// The reference here is analytic rather than a checked-in image: every case
// compares the rendered coverage against the shape's exact area, and interior
// pixels against the exact expected colour. That catches the failures a stored
// image would catch (wrong winding, wrong SDF, broken AA, wrong blend) without
// pinning the result to one GPU's rounding. Set JEWEL_GOLDEN_OUT to a directory
// to dump the rendered targets as BMP for inspection.

#include <catch_amalgamated.hpp>

#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/color.hpp>
#include <jewel/graphics/ellipse_shape.hpp>
#include <jewel/graphics/gradient_brush.hpp>
#include <jewel/graphics/polygon_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <platform/api/platform.hpp>
#include <render/api/render_device.hpp>

#include <cmath>
#include <cstdlib>
#include <fstream>
#include <memory>
#include <numbers>
#include <string>
#include <vector>

namespace {

using jewel::BoxShape;
using jewel::Brush;
using jewel::Color;
using jewel::CornerRadii;
using jewel::EllipseShape;
using jewel::GradientStop;
using jewel::LinearGradientBrush;
using jewel::PolygonShape;
using jewel::RadialGradientBrush;
using jewel::Rect;
using jewel::Shape;
using jewel::SolidBrush;
using jewel::Transform2D;
using jewel::platform::IWindow;
using jewel::render::IOffscreenTarget;
using jewel::render::IRenderDevice;
using jewel::render::ISwapchain;
using jewel::render::SceneSnapshot;
using jewel::render::ShapeItem;
using jewel::render::SwapchainDesc;

constexpr std::uint32_t kTargetSize = 128;
const Color kBlack = Color::fromHex(0x000000);
const Color kWhite = Color::fromHex(0xFFFFFF);
const Color kAccent = Color::fromHex(0x3366CC);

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
        return jewel::linearFromSrgb(static_cast<float>(channel(x, y, 0)) / 255.0f);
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
};

/// Bounds of the partially covered pixels, where anti-aliasing shows up.
jewel::Rect softBand(const Image& image) {
    int left = static_cast<int>(image.width);
    int top = static_cast<int>(image.height);
    int right = -1;
    int bottom = -1;
    for (std::uint32_t y = 0; y < image.height; ++y) {
        for (std::uint32_t x = 0; x < image.width; ++x) {
            const double value = image.coverage(static_cast<int>(x), static_cast<int>(y));
            if (value > 0.02 && value < 0.98) {
                left = std::min(left, static_cast<int>(x));
                top = std::min(top, static_cast<int>(y));
                right = std::max(right, static_cast<int>(x));
                bottom = std::max(bottom, static_cast<int>(y));
            }
        }
    }
    if (right < 0) {
        return {};
    }
    return jewel::Rect{static_cast<float>(left), static_cast<float>(top),
                       static_cast<float>(right - left + 1), static_cast<float>(bottom - top + 1)};
}

void writeBmp(const Image& image, const std::string& path) {
    std::ofstream file(path, std::ios::binary);
    if (!file) {
        return;
    }
    const std::uint32_t pixelBytes = image.width * 4u * image.height;
    const std::uint32_t fileSize = 54 + pixelBytes;
    const std::uint8_t header[54] = {
        'B', 'M',
        static_cast<std::uint8_t>(fileSize), static_cast<std::uint8_t>(fileSize >> 8),
        static_cast<std::uint8_t>(fileSize >> 16), static_cast<std::uint8_t>(fileSize >> 24),
        0, 0, 0, 0, 54, 0, 0, 0, 40, 0, 0, 0,
        static_cast<std::uint8_t>(image.width), static_cast<std::uint8_t>(image.width >> 8),
        static_cast<std::uint8_t>(image.width >> 16), static_cast<std::uint8_t>(image.width >> 24),
        static_cast<std::uint8_t>(image.height), static_cast<std::uint8_t>(image.height >> 8),
        static_cast<std::uint8_t>(image.height >> 16), static_cast<std::uint8_t>(image.height >> 24),
        1, 0, 32, 0, 0, 0, 0, 0,
        static_cast<std::uint8_t>(pixelBytes), static_cast<std::uint8_t>(pixelBytes >> 8),
        static_cast<std::uint8_t>(pixelBytes >> 16), static_cast<std::uint8_t>(pixelBytes >> 24),
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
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
std::string outputDirectory() {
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
struct GoldenFixture {
    GoldenFixture() {
        platform = jewel::platform::createPlatform();
        if (!platform || !platform->initialize({})) {
            failure = "platform initialization failed";
            return;
        }
        jewel::platform::WindowDesc windowDesc;
        windowDesc.title = "JewelUI golden tests";
        windowDesc.size = {160.0f, 160.0f};
        window = platform->createWindow(windowDesc);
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
        // The physical device is only chosen once a surface exists.
        window->show();
        SwapchainDesc swapchainDesc;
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

        jewel::render::OffscreenDesc offscreenDesc;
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

    ~GoldenFixture() {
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

    GoldenFixture(const GoldenFixture&) = delete;
    GoldenFixture& operator=(const GoldenFixture&) = delete;

    bool ready() const { return device != nullptr && target != nullptr; }

    Image render(SceneSnapshot scene) {
        scene.viewport = {static_cast<float>(kTargetSize), static_cast<float>(kTargetSize)};
        scene.dpiScale = 1.0f;
        scene.clearColor = {0.0f, 0.0f, 0.0f, 1.0f};
        REQUIRE(device->encodeOffscreen(*target, scene));

        Image image;
        image.width = target->width();
        image.height = target->height();
        image.pixels.resize(static_cast<std::size_t>(image.width) * image.height * 4u);
        REQUIRE(target->readPixels(image.pixels));
        return image;
    }

    std::unique_ptr<jewel::platform::IPlatform> platform;
    std::unique_ptr<IWindow> window;
    std::unique_ptr<IRenderDevice> device;
    std::unique_ptr<ISwapchain> swapchain;
    std::unique_ptr<IOffscreenTarget> target;
    std::string failure;
};

GoldenFixture& fixture() {
    static GoldenFixture instance;
    if (!instance.ready()) {
        static bool warned = false;
        if (!warned) {
            warned = true;
            WARN("render device unavailable: " << instance.failure);
        }
    }
    return instance;
}

void dump(const Image& image, const std::string& label) {
    const std::string directory = outputDirectory();
    if (directory.empty()) {
        return;
    }
    writeBmp(image, directory + "\\" + label + ".bmp");
}

ShapeItem item(Shape shape, Brush brush, Transform2D transform = Transform2D::identity()) {
    ShapeItem shapeItem;
    shapeItem.shape = std::move(shape);
    shapeItem.brush = std::move(brush);
    shapeItem.transform = transform;
    return shapeItem;
}

/// A box that occupies `bounds` in its local space: the box's own size reaches the
/// far edge and the insets push its near edge to the requested origin.
Shape box(const Rect& bounds, float radius = 0.0f) {
    BoxShape shape;
    shape.size = {bounds.x + bounds.width, bounds.y + bounds.height};
    shape.edgeInsets = {bounds.x, bounds.y, 0.0f, 0.0f};
    shape.corners = CornerRadii::uniform(radius);
    return static_cast<Shape>(shape);
}

/// Compares a rendered channel with the sRGB encoding of a linear value.
void checkChannel(std::uint8_t actual, float expectedLinear, int tolerance = 2) {
    const float expected = jewel::srgbFromLinear(expectedLinear) * 255.0f;
    CHECK(std::abs(static_cast<int>(actual) - static_cast<int>(std::lround(expected))) <= tolerance);
}

} // namespace

TEST_CASE("A solid box covers its analytic area", "[golden][sdf]") {
    GoldenFixture& g = fixture();
    if (!g.ready()) {
        return;
    }

    SceneSnapshot scene;
    // Half pixel offsets put the edges mid pixel, where anti-aliasing shows.
    scene.items.push_back(item(box({20.5f, 20.5f, 68.0f, 68.0f}), SolidBrush{kWhite}));
    const Image image = g.render(scene);
    dump(image, "solid_box");

    CHECK(image.area() == Catch::Approx(68.0 * 68.0).epsilon(0.005));
    // Outside stays at the clear colour.
    CHECK(image.channel(4, 4, 0) == 0);
    CHECK(image.channel(120, 120, 2) == 0);
    // The half covered border columns average to half coverage.
    CHECK(image.coverage(20, 64) == Catch::Approx(0.5).margin(0.05));
    CHECK(image.coverage(88, 64) == Catch::Approx(0.5).margin(0.05));
    // Anti-aliasing is one pixel wide, not a gradient smear: the partial band is
    // the box plus one pixel on each half-covered edge column.
    const jewel::Rect band = softBand(image);
    CHECK(band.width == 69.0f);
    CHECK(band.height == 69.0f);

    // The interior keeps the requested colour, alpha included.
    SceneSnapshot coloured;
    coloured.items.push_back(item(box({20.5f, 20.5f, 68.0f, 68.0f}), SolidBrush{kAccent}));
    const Image accent = g.render(coloured);
    checkChannel(accent.channel(64, 64, 0), kAccent.r, 1);
    checkChannel(accent.channel(64, 64, 1), kAccent.g, 1);
    checkChannel(accent.channel(64, 64, 2), kAccent.b, 1);
    checkChannel(accent.channel(64, 64, 3), 1.0f, 1);
}

TEST_CASE("A rounded box keeps circular corners", "[golden][sdf]") {
    GoldenFixture& g = fixture();
    if (!g.ready()) {
        return;
    }

    SceneSnapshot scene;
    scene.items.push_back(item(box({20.0f, 20.0f, 68.0f, 68.0f}, 16.0f), SolidBrush{kWhite}));
    const Image image = g.render(scene);
    dump(image, "rounded_box");

    const double expected = 68.0 * 68.0 - (4.0 - std::numbers::pi) * 16.0 * 16.0;
    CHECK(image.area() == Catch::Approx(expected).epsilon(0.01));
    // The corner of the box is cut away, the middle of each side is not.
    CHECK(image.coverage(22, 22) < 0.1);
    CHECK(image.coverage(54, 22) == Catch::Approx(1.0).margin(0.02));
    CHECK(image.coverage(54, 54) == Catch::Approx(1.0).margin(0.02));
}

TEST_CASE("A circle covers pi r squared and stays symmetric", "[golden][sdf]") {
    GoldenFixture& g = fixture();
    if (!g.ready()) {
        return;
    }

    SceneSnapshot scene;
    EllipseShape circle;
    circle.bounds = {14.0f, 14.0f, 100.0f, 100.0f};
    scene.items.push_back(item(static_cast<Shape>(circle), SolidBrush{kWhite}));
    const Image image = g.render(scene);
    dump(image, "circle");

    CHECK(image.area() == Catch::Approx(std::numbers::pi * 50.0 * 50.0).epsilon(0.01));
    // Symmetry: mirrored samples agree.
    CHECK(image.coverage(64, 20) == Catch::Approx(image.coverage(64, 107)).margin(0.02));
    CHECK(image.coverage(20, 64) == Catch::Approx(image.coverage(107, 64)).margin(0.02));
    CHECK(image.coverage(4, 4) < 0.02);
    CHECK(image.coverage(64, 64) == Catch::Approx(1.0).margin(0.02));
}

TEST_CASE("A convex polygon covers its analytic area", "[golden][sdf]") {
    GoldenFixture& g = fixture();
    if (!g.ready()) {
        return;
    }

    SceneSnapshot scene;
    PolygonShape diamond;
    diamond.points = {{64.0f, 14.0f}, {114.0f, 64.0f}, {64.0f, 114.0f}, {14.0f, 64.0f}};
    scene.items.push_back(item(static_cast<Shape>(diamond), SolidBrush{kWhite}));
    const Image image = g.render(scene);
    dump(image, "polygon");

    CHECK(image.area() == Catch::Approx(5000.0).epsilon(0.01));
    CHECK(image.coverage(64, 64) == Catch::Approx(1.0).margin(0.02));
    // Inside the bounding box but outside the diamond.
    CHECK(image.coverage(24, 24) < 0.02);
    CHECK(image.coverage(104, 104) < 0.02);
}

TEST_CASE("Rotation keeps the AA band on the true boundary", "[golden][sdf]") {
    GoldenFixture& g = fixture();
    if (!g.ready()) {
        return;
    }

    BoxShape rect;
    rect.size = {60.0f, 20.0f};
    const Shape shape = static_cast<Shape>(rect);
    const Transform2D transform =
        Transform2D::around({30.0f, 10.0f}, Transform2D::rotation(0.5235988f))
            .then(Transform2D::translation({34.0f, 44.0f}));

    SceneSnapshot scene;
    scene.items.push_back(item(shape, SolidBrush{kWhite}, transform));
    const Image image = g.render(scene);
    dump(image, "rotated_box");

    // Rotated by 30 degrees the covered area is still the rectangle's area, so
    // the anti-aliasing did not smear the boundary.
    CHECK(image.area() == Catch::Approx(60.0 * 20.0).epsilon(0.02));

    // Every partially covered pixel must sit within one pixel of the boundary the
    // CPU shape reports for the same transform.
    const Shape placed = shape.transformed(transform);
    int partial = 0;
    int misplaced = 0;
    for (int y = 0; y < static_cast<int>(image.height); ++y) {
        for (int x = 0; x < static_cast<int>(image.width); ++x) {
            const double value = image.coverage(x, y);
            if (value <= 0.02 || value >= 0.98) {
                continue;
            }
            ++partial;
            const float distance =
                placed.distance({static_cast<float>(x) + 0.5f, static_cast<float>(y) + 0.5f});
            if (std::abs(distance) > 1.5f) {
                ++misplaced;
            }
        }
    }
    CHECK(partial > 100);
    CHECK(misplaced == 0);
}

TEST_CASE("Non-uniform scale keeps the boundary and the coverage area", "[golden][sdf]") {
    GoldenFixture& g = fixture();
    if (!g.ready()) {
        return;
    }

    BoxShape rect;
    rect.size = {40.0f, 20.0f};
    const Shape shape = static_cast<Shape>(rect);
    const Transform2D transform =
        Transform2D::scale(2.0f, 1.5f).then(Transform2D::translation({24.0f, 49.0f}));

    SceneSnapshot scene;
    scene.items.push_back(item(shape, SolidBrush{kWhite}, transform));
    const Image image = g.render(scene);
    dump(image, "non_uniform_scale");

    CHECK(image.area() == Catch::Approx(80.0 * 30.0).epsilon(0.01));

    const Shape placed = shape.transformed(transform);
    int misplaced = 0;
    for (int y = 0; y < static_cast<int>(image.height); ++y) {
        for (int x = 0; x < static_cast<int>(image.width); ++x) {
            const double value = image.coverage(x, y);
            if (value <= 0.02 || value >= 0.98) {
                continue;
            }
            // A non-uniform scale stretches the distance field by at most the
            // larger factor, so allow the wider band here.
            const float distance =
                placed.distance({static_cast<float>(x) + 0.5f, static_cast<float>(y) + 0.5f});
            if (std::abs(distance) > 3.0f) {
                ++misplaced;
            }
        }
    }
    CHECK(misplaced == 0);
}

TEST_CASE("A linear gradient interpolates in linear space", "[golden][sdf]") {
    GoldenFixture& g = fixture();
    if (!g.ready()) {
        return;
    }

    LinearGradientBrush gradient;
    gradient.start = {0.0f, 0.0f};
    gradient.end = {1.0f, 0.0f};
    gradient.stops = {GradientStop{0.0f, kBlack}, GradientStop{1.0f, kWhite}};

    SceneSnapshot scene;
    scene.items.push_back(item(box({20.0f, 20.0f, 88.0f, 88.0f}), gradient));
    const Image image = g.render(scene);
    dump(image, "linear_gradient");

    // Pixel centres map to 0, 0.25, 0.5 and ~0.75 across the box.
    const auto position = [](int x) { return (static_cast<float>(x) + 0.5f - 20.0f) / 88.0f; };
    for (const int x : {20, 42, 64, 86}) {
        checkChannel(image.channel(x, 64, 0), position(x), 3);
    }
    checkChannel(image.channel(64, 64, 0), 0.5f, 3);
}

TEST_CASE("A radial gradient starts at the focal point and ends at the radius", "[golden][sdf]") {
    GoldenFixture& g = fixture();
    if (!g.ready()) {
        return;
    }

    RadialGradientBrush gradient;
    gradient.center = {0.5f, 0.5f};
    gradient.radius = {0.5f, 0.5f};
    gradient.origin = {0.5f, 0.5f};
    gradient.stops = {GradientStop{0.0f, kWhite}, GradientStop{1.0f, kBlack}};

    SceneSnapshot scene;
    scene.items.push_back(item(box({14.0f, 14.0f, 100.0f, 100.0f}), gradient));
    const Image image = g.render(scene);
    dump(image, "radial_gradient");

    // Around the centre the first stop dominates, near the rim the last one does.
    CHECK(image.coverage(64, 64) > 0.9);
    CHECK(image.coverage(64, 16) < 0.1);
    CHECK(image.coverage(16, 64) < 0.1);
    CHECK(image.coverage(64, 111) < 0.1);
    // The mid radius sits near the middle of the ramp.
    CHECK(image.coverage(64, 40) == Catch::Approx(0.5).margin(0.15));
}

TEST_CASE("Overlapping translucent shapes blend source over", "[golden][sdf]") {
    GoldenFixture& g = fixture();
    if (!g.ready()) {
        return;
    }

    SceneSnapshot scene;
    scene.items.push_back(
        item(box({10.0f, 10.0f, 80.0f, 80.0f}), SolidBrush{kWhite.withAlpha(0.5f)}));
    scene.items.push_back(
        item(box({40.0f, 40.0f, 80.0f, 80.0f}), SolidBrush{kWhite.withAlpha(0.5f)}));
    const Image image = g.render(scene);
    dump(image, "blend");

    // Single coverage of 0.5, then the second shape over the first.
    checkChannel(image.channel(20, 20, 0), 0.5f, 2);
    checkChannel(image.channel(100, 100, 0), 0.5f, 2);
    checkChannel(image.channel(70, 70, 0), 0.75f, 2);
}

TEST_CASE("A clip rectangle limits drawing without breaking the batch", "[golden][sdf]") {
    GoldenFixture& g = fixture();
    if (!g.ready()) {
        return;
    }

    SceneSnapshot scene;
    ShapeItem clipped = item(box({10.0f, 10.0f, 108.0f, 108.0f}), SolidBrush{kWhite});
    clipped.clip = Rect{0.0f, 0.0f, 64.0f, 64.0f};
    scene.items.push_back(clipped);
    scene.items.push_back(item(box({10.0f, 66.0f, 108.0f, 52.0f}), SolidBrush{kWhite}));
    const Image image = g.render(scene);
    dump(image, "clip");

    // Inside the clip.
    CHECK(image.coverage(30, 30) == Catch::Approx(1.0).margin(0.02));
    // The same shape outside the clip is clipped away.
    CHECK(image.channel(100, 30, 0) == 0);
    // The unclipped item below draws everywhere.
    CHECK(image.coverage(100, 100) == Catch::Approx(1.0).margin(0.02));
}

TEST_CASE("Off-screen rendering reports no validation errors", "[golden][device]") {
    GoldenFixture& g = fixture();
    if (!g.ready()) {
        return;
    }

    SceneSnapshot scene;
    scene.items.push_back(item(box({0.0f, 0.0f, 128.0f, 128.0f}), SolidBrush{kWhite}));
    const Image image = g.render(scene);
    CHECK(image.coverage(64, 64) == Catch::Approx(1.0).margin(0.01));

    REQUIRE(g.device->waitIdle());
    CHECK(g.device->validationErrorCount() == 0);
}
