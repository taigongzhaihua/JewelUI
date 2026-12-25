// 图像画刷的黄金图像检查。
//
// 位图以 sRGB 直通 alpha 上传，因此渲染结果的通道值应与源字节逐一对应；用例用它
// 验证拉伸、平铺、九宫格与色调四条换算链，而不是比对某一版着色器的舍入。
// 把 `JEWEL_GOLDEN_OUT` 设为目录即可将渲染目标导出为 BMP 以便查看。

#include <catch_amalgamated.hpp>

#include <jewel/graphics/image_brush.hpp>
#include <jewel/ui/controls/image.hpp>

#include "support/golden_fixture.hpp"
#include "ui/scene_builder.hpp"

#include <span>
#include <vector>

#include <array>
#include <render/api/scene_builder.hpp>

namespace {

using namespace jewel::golden;

using jewel::Bitmap;
using jewel::Color;
using jewel::Dispatcher;
using jewel::ImageBrush;
using jewel::Rect;
using jewel::Ref;
using jewel::Size;
using jewel::SolidBrush;
using jewel::Stretch;
using jewel::Thickness;
using jewel::TileMode;

// 按行优先铺开 `rgba` 得到位图；尺寸由像素个数推断成边长 `side` 的正方形。
Bitmap squareBitmap(int side, std::span<const std::uint8_t> rgba) {
    return Bitmap::fromPixels(Size{static_cast<float>(side), static_cast<float>(side)}, rgba);
}

SceneSnapshot imageScene(const ImageBrush& brush, Rect destination) {
    SceneSnapshot scene;
    scene.items.push_back(item(box(destination), brush));
    return scene;
}

} // namespace

TEST_CASE("An image brush stretches its bitmap over the destination", "[golden][ui]") {
    // 2x2：左上红、右上绿、左下蓝、右下白。
    const std::vector<std::uint8_t> pixels{255, 0, 0, 255, 0, 255, 0, 255,
                                           0, 0, 255, 255, 255, 255, 255, 255};
    ImageBrush brush;
    brush.image = squareBitmap(2, pixels);
    REQUIRE_FALSE(brush.image.isEmpty());

    const Image image =
        fixture().render(imageScene(brush, Rect{0.0f, 0.0f, 128.0f, 128.0f}));
    dump(image, "ui_image_stretch");

    CHECK(image.channel(16, 16, 0) > 240);
    CHECK(image.channel(16, 16, 1) < 15);
    CHECK(image.channel(112, 16, 0) < 15);
    CHECK(image.channel(112, 16, 1) > 240);
    CHECK(image.channel(16, 112, 2) > 240);
    CHECK(image.channel(16, 112, 0) < 15);
    for (int component = 0; component < 3; ++component) {
        CHECK(image.channel(112, 112, component) > 240);
    }
}

TEST_CASE("A tint scales every sampled pixel", "[golden][ui]") {
    const std::vector<std::uint8_t> pixels{255, 255, 255, 255};
    ImageBrush brush;
    brush.image = squareBitmap(1, pixels);
    brush.tint = SolidBrush{Color{1.0f, 1.0f, 1.0f, 0.5f}};

    const Image image = fixture().render(imageScene(brush, Rect{0.0f, 0.0f, 128.0f, 128.0f}));
    dump(image, "ui_image_tint");

    // 直通 alpha 的 50% 白色叠在黑色背景上：线性覆盖率正好是一半。
    checkChannel(image.channel(64, 64, 0), 0.5f, 3);
}

TEST_CASE("Stretch resolves to none keeps the natural size", "[golden][ui]") {
    const std::vector<std::uint8_t> pixels{255, 0, 0, 255, 0, 255, 0, 255,
                                           0, 0, 255, 255, 255, 255, 255, 255};
    ImageBrush brush;
    brush.image = squareBitmap(2, pixels);
    brush.stretch = Stretch::None;

    const Image image = fixture().render(imageScene(brush, Rect{0.0f, 0.0f, 128.0f, 128.0f}));
    dump(image, "ui_image_natural");

    // 图像以 2 DIP 的原始尺寸居中，其余目标区域必须透明而不是拉长边缘像素。
    CHECK(image.mask(0, 0) < 0.02);
    CHECK(image.mask(127, 127) < 0.02);
    CHECK(image.mask(63, 63) > 0.9);
}

TEST_CASE("Stretch resolves to auto fits oversized images without distortion", "[golden][ui]") {
    constexpr int width = 256;
    constexpr int height = 128;
    std::vector<std::uint8_t> pixels(static_cast<std::size_t>(width) * height * 4u);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const std::size_t index = (static_cast<std::size_t>(y) * width + x) * 4u;
            pixels[index + 0] = x < width / 2 ? 255 : 0;
            pixels[index + 1] = x < width / 2 ? 0 : 255;
            pixels[index + 2] = 0;
            pixels[index + 3] = 255;
        }
    }
    ImageBrush brush;
    brush.image = Bitmap::fromPixels(Size{256.0f, 128.0f}, pixels);
    brush.stretch = Stretch::Auto;

    const Image image = fixture().render(imageScene(brush, Rect{0.0f, 0.0f, 128.0f, 128.0f}));
    dump(image, "ui_image_auto_fit");

    // 256×128 放不进 128×128：等比缩成 128×64 居中，上下各 32 像素应透明。
    CHECK(image.mask(64, 16) < 0.02);
    CHECK(image.mask(64, 112) < 0.02);
    CHECK(image.mask(64, 64) > 0.9);
    CHECK(image.channel(32, 64, 0) > 200);
    CHECK(image.channel(32, 64, 1) < 40);
    CHECK(image.channel(96, 64, 0) < 40);
    CHECK(image.channel(96, 64, 1) > 200);
}

TEST_CASE("An image control clips to its outer border", "[golden][ui]") {
    constexpr int width = 256;
    constexpr int height = 128;
    const std::vector<std::uint8_t> pixels(
        static_cast<std::size_t>(width) * height * 4u, 255);
    const Bitmap bitmap =
        Bitmap::fromPixels(Size{static_cast<float>(width), static_cast<float>(height)}, pixels);

    Dispatcher dispatcher;
    Ref<jewel::Image> image(new jewel::Image(bitmap));
    image->cornerRadius(12.0f);
    jewel::detail::arrangeWidget(*image, Rect{0.0f, 0.0f, 168.0f, 96.0f});

    jewel::detail::SceneBuildOptions options;
    options.viewport = {168.0f, 96.0f};
    jewel::detail::SceneComposer composer;
    const SceneSnapshot scene = composer.build(*image, options);

    const Image rendered = fixture().render(scene, 192, 1.0f);
    dump(rendered, "ui_image_auto_rounded");

    // Auto 把 256×128 等比缩成 168×84 居中。外框圆角处要裁掉，而内容矩形四角
    // 只要还在控件外框以内就不另裁：一个控件只有外框这一条裁剪边界。
    CHECK(rendered.mask(0, 6) < 0.05);
    CHECK(rendered.mask(167, 6) < 0.05);
    CHECK(rendered.mask(0, 89) < 0.05);
    CHECK(rendered.mask(167, 89) < 0.05);
    CHECK(rendered.mask(12, 12) > 0.9);
    CHECK(rendered.mask(84, 48) > 0.9);
}

TEST_CASE("An auto image inside a rounded control keeps its content corners", "[golden][ui]") {
    const std::vector<std::uint8_t> pixels(64 * 64 * 4, 255);
    const Bitmap bitmap = Bitmap::fromPixels(Size{64.0f, 64.0f}, pixels);

    Dispatcher dispatcher;
    Ref<jewel::Image> image(new jewel::Image(bitmap));
    image->cornerRadius(12.0f);
    jewel::detail::arrangeWidget(*image, Rect{0.0f, 0.0f, 168.0f, 96.0f});

    jewel::detail::SceneBuildOptions options;
    options.viewport = {168.0f, 96.0f};
    jewel::detail::SceneComposer composer;
    const SceneSnapshot scene = composer.build(*image, options);

    const Image rendered = fixture().render(scene, 192, 1.0f);
    dump(rendered, "ui_image_auto_inside_rounded");

    // 64×64 原尺寸居中到 (52,16)，整体都在控件外框内：不按内容矩形再裁一层圆角。
    CHECK(rendered.mask(52, 16) > 0.9);
    CHECK(rendered.mask(115, 16) > 0.9);
    CHECK(rendered.mask(52, 79) > 0.9);
    CHECK(rendered.mask(115, 79) > 0.9);
    CHECK(rendered.mask(84, 48) > 0.9);
}

TEST_CASE("A tiled image repeats at its natural size", "[golden][ui]") {
    // 2x2 棋盘：同一行上相隔 2 像素的颜色应当周期重复。
    const std::vector<std::uint8_t> pixels{255, 0, 0, 255, 0, 255, 0, 255,
                                           0, 255, 0, 255, 255, 0, 0, 255};
    ImageBrush brush;
    brush.image = squareBitmap(2, pixels);
    brush.stretch = Stretch::None;
    brush.tile = TileMode::Tile;
    brush.interpolation = jewel::Interpolation::Nearest;

    const Image image = fixture().render(imageScene(brush, Rect{0.0f, 0.0f, 128.0f, 128.0f}));
    dump(image, "ui_image_tile");

    // 采样按 2 像素周期重复：相隔 2 像素的片元落在同一块棋盘格上。
    for (int x = 2; x < 120; x += 4) {
        CHECK(image.channel(x, 3, 0) == image.channel(x + 2, 3, 0));
        CHECK(image.channel(x, 3, 1) == image.channel(x + 2, 3, 1));
    }
    CHECK(image.channel(3, 3, 0) > 200);
    CHECK(image.channel(4, 3, 1) > 200);
}

TEST_CASE("A nine-slice keeps the corners and stretches the middle", "[golden][ui]") {
    // 3x3：四角红、中心白、四边黑。
    const std::vector<std::uint8_t> pixels{
        255, 0,   0,   255, 0,   0,   0,   255, 255, 0, 0, 255, // 红、黑、红
        0,   0,   0,   255, 255, 255, 255, 255, 0, 0, 0, 255, // 黑、白、黑
        255, 0,   0,   255, 0,   0,   0,   255, 255, 0, 0, 255, // 红、黑、红
    };
    ImageBrush brush;
    brush.image = squareBitmap(3, pixels);
    brush.nineSlice.insets = Thickness{8.0f, 8.0f, 8.0f, 8.0f};
    brush.interpolation = jewel::Interpolation::Nearest;

    const Image image = fixture().render(imageScene(brush, Rect{0.0f, 0.0f, 128.0f, 128.0f}));
    dump(image, "ui_image_nine_slice");

    // 四角保持源像素：左上与右下是红色，中心白色被拉伸到整块中间。
    CHECK(image.channel(4, 4, 0) > 200);
    CHECK(image.channel(4, 4, 1) < 40);
    CHECK(image.channel(123, 123, 0) > 200);
    CHECK(image.channel(123, 123, 1) < 40);
    for (int component = 0; component < 3; ++component) {
        CHECK(image.channel(64, 64, component) > 200);
    }
    // 上边被拉伸成一条黑带，宽度仍是八分之一的源像素带。
    CHECK(image.channel(64, 4, 0) < 40);
    CHECK(image.channel(64, 4, 1) < 40);
    CHECK(image.channel(64, 64, 0) > 200);
}

TEST_CASE("A frame samples far more than sixteen distinct images", "[golden][ui]") {
    // 图像槽是一段描述符数组的下标，不再是逐个槽位的描述符集：一帧能同时采样的
    // 位图数量因此不再受“每个槽一个描述符集”限制。这里画 24 张互不相同的位图，
    // 每一张都必须落到自己的颜色上。
    constexpr int kColumns = 6;
    constexpr int kRows = 4;
    constexpr int kTile = 20;
    constexpr int kCount = kColumns * kRows;

    std::vector<ImageBrush> brushes;
    std::vector<std::array<int, 3>> expected;
    brushes.reserve(kCount);
    expected.reserve(kCount);
    for (int index = 0; index < kCount; ++index) {
        const std::array<int, 3> color{20 + index * 9, 240 - index * 8, 40 + index * 4};
        const std::vector<std::uint8_t> pixel{static_cast<std::uint8_t>(color[0]),
                                              static_cast<std::uint8_t>(color[1]),
                                              static_cast<std::uint8_t>(color[2]), 255};
        ImageBrush brush;
        brush.image = squareBitmap(1, pixel);
        brushes.push_back(brush);
        expected.push_back(color);
    }

    SceneSnapshot scene;
    scene.viewport = {static_cast<float>(kColumns * kTile), static_cast<float>(kRows * kTile)};
    scene.dpiScale = 1.0f;
    for (int index = 0; index < kCount; ++index) {
        const int column = index % kColumns;
        const int row = index / kColumns;
        scene.items.push_back(item(
            box(Rect{static_cast<float>(column * kTile), static_cast<float>(row * kTile),
                     static_cast<float>(kTile), static_cast<float>(kTile)}),
            brushes[static_cast<std::size_t>(index)]));
    }
    // 24 张不同的位图都得占一个槽，没有一件因为槽位不足被丢掉。
    const jewel::render::BuiltScene built = jewel::render::buildScene(scene);
    REQUIRE(built.images.size() == static_cast<std::size_t>(kCount));
    REQUIRE(built.stats.dropped == 0);
    // 槽位不同仍是不同的绘制状态，因此每张图一批。
    CHECK(built.batches.size() == static_cast<std::size_t>(kCount));

    const Image image = fixture().render(scene);
    dump(image, "ui_image_many_slots");
    for (int index = 0; index < kCount; ++index) {
        const int column = index % kColumns;
        const int row = index / kColumns;
        const int x = column * kTile + kTile / 2;
        const int y = row * kTile + kTile / 2;
        for (int component = 0; component < 3; ++component) {
            CHECK(std::abs(static_cast<int>(image.channel(x, y, component)) -
                           expected[static_cast<std::size_t>(index)]
                                   [static_cast<std::size_t>(component)]) <= 3);
        }
    }
}
