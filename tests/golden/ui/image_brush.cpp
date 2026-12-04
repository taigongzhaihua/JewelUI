// 图像画刷的黄金图像检查。
//
// 位图以 sRGB 直通 alpha 上传，因此渲染结果的通道值应与源字节逐一对应；用例用它
// 验证拉伸、平铺、九宫格与色调四条换算链，而不是比对某一版着色器的舍入。
// 把 `JEWEL_GOLDEN_OUT` 设为目录即可将渲染目标导出为 BMP 以便查看。

#include <catch_amalgamated.hpp>

#include <jewel/graphics/image_brush.hpp>

#include "support/golden_fixture.hpp"

#include <span>
#include <vector>

namespace {

using namespace jewel::golden;

using jewel::Bitmap;
using jewel::Color;
using jewel::ImageBrush;
using jewel::Rect;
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
