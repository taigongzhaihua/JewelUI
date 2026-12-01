#include <catch_amalgamated.hpp>

#include <jewel/graphics/bitmap.hpp>
#include <jewel/graphics/brush.hpp>
#include <jewel/graphics/image_brush.hpp>
#include <jewel/graphics/solid_brush.hpp>

#include <array>
#include <cstddef>
#include <vector>

namespace {

using jewel::Bitmap;
using jewel::Brush;
using jewel::BrushType;
using jewel::Color;
using jewel::ImageBrush;
using jewel::Interpolation;
using jewel::NineSlice;
using jewel::Rect;
using jewel::Size;
using jewel::SolidBrush;
using jewel::Stretch;
using jewel::Thickness;
using jewel::TileMode;
using jewel::Transform2D;

/// 2x2 checkerboard in RGBA8.
std::vector<std::uint8_t> checkerPixels() {
    return {
        255, 0,   0,   255, 0,   255, 0,   255,  //
        0,   0,   255, 255, 255, 255, 255, 255,  //
    };
}

Bitmap makeBitmap() {
    const std::vector<std::uint8_t> pixels = checkerPixels();
    return Bitmap::fromPixels(Size{2.0f, 2.0f}, pixels);
}

} // namespace

TEST_CASE("Bitmaps hold tightly packed RGBA8", "[bitmap]") {
    const Bitmap bitmap = makeBitmap();
    REQUIRE_FALSE(bitmap.isEmpty());
    CHECK(bitmap.pixelSize() == Size{2.0f, 2.0f});
    CHECK_FALSE(bitmap.isPremultiplied());
    CHECK(bitmap.pixels().size() == 16);
    CHECK(bitmap.pixels()[0] == 255);
    CHECK(bitmap.pixels()[3] == 255);

    const std::vector<std::uint8_t> pixels = checkerPixels();
    const Bitmap opaque = Bitmap::fromPixels(Size{2.0f, 2.0f}, pixels, true);
    CHECK(opaque.isPremultiplied());
}

TEST_CASE("Mismatched or empty pixel buffers are rejected", "[bitmap]") {
    const std::vector<std::uint8_t> pixels = checkerPixels();

    CHECK(Bitmap::fromPixels(Size{3.0f, 2.0f}, pixels).isEmpty());
    CHECK(Bitmap::fromPixels(Size{0.0f, 0.0f}, {}).isEmpty());
    CHECK(Bitmap::fromPixels(Size{-1.0f, 2.0f}, pixels).isEmpty());
}

TEST_CASE("Bitmap equality is identity, matching the upload cache", "[bitmap]") {
    const Bitmap first = makeBitmap();
    const Bitmap copy = first;
    const Bitmap second = makeBitmap();

    CHECK(first == copy);
    CHECK(first.hash() == copy.hash());
    // Two decodes of the same bytes are different uploads.
    CHECK(first != second);
    CHECK(first.pixels().data() != second.pixels().data());

    const Bitmap empty;
    CHECK(empty.isEmpty());
    CHECK(empty != first);
}

TEST_CASE("Decoding is not available yet", "[bitmap]") {
    const auto decoded = Bitmap::decode({});
    REQUIRE_FALSE(decoded);
    CHECK(decoded.error().code == jewel::ErrorCode::Unsupported);

    const auto loaded = Bitmap::loadFromFile("assets/icon.png");
    REQUIRE_FALSE(loaded);
    CHECK(loaded.error().code == jewel::ErrorCode::Unsupported);
    CHECK(loaded.error().message.find("icon.png") != std::string::npos);
}

TEST_CASE("An image brush defaults to the whole image", "[imagebrush]") {
    const ImageBrush image{.image = makeBitmap()};
    CHECK(image.sourceRect == Rect{0.0f, 0.0f, 1.0f, 1.0f});
    CHECK(image.stretch == Stretch::Fill);
    CHECK(image.tile == TileMode::None);
    CHECK(image.interpolation == Interpolation::Linear);
    CHECK(image.transform == Transform2D::identity());
    REQUIRE(image.tint.asSolid() != nullptr);
    CHECK(image.tint.asSolid()->color == Color::fromArgb(0xFFFFFFFF));

    const Brush brush = image;
    CHECK(brush.type() == BrushType::Image);
    REQUIRE(brush.asImage() != nullptr);
    CHECK(brush.asImage()->image == image.image);
    CHECK(brush.asSolid() == nullptr);
    CHECK(brush.asLinearGradient() == nullptr);
}

TEST_CASE("The source rectangle is clamped into the image", "[imagebrush]") {
    ImageBrush image{.image = makeBitmap()};
    image.sourceRect = Rect{-0.5f, 0.25f, 2.0f, 2.0f};

    const Brush brush = image;
    REQUIRE(brush.asImage() != nullptr);
    const Rect& rect = brush.asImage()->sourceRect;
    CHECK(rect.x == 0.0f);
    CHECK(rect.y == 0.25f);
    CHECK(rect.width == 1.0f);
    CHECK(rect.height == Catch::Approx(0.75f));
}

TEST_CASE("Image brush state participates in equality and hashing", "[imagebrush]") {
    const ImageBrush base{.image = makeBitmap()};
    const Brush baseBrush = base;
    // The same content built twice compares equal.
    const ImageBrush same{.image = base.image};
    CHECK(static_cast<Brush>(same) == baseBrush);
    CHECK(static_cast<Brush>(same).hash() == baseBrush.hash());

    ImageBrush stretched = base;
    stretched.stretch = Stretch::Uniform;
    CHECK(static_cast<Brush>(stretched) != baseBrush);

    ImageBrush tiled = base;
    tiled.tile = TileMode::Mirror;
    CHECK(static_cast<Brush>(tiled) != baseBrush);
    CHECK(static_cast<Brush>(tiled).hash() != baseBrush.hash());

    ImageBrush tinted = base;
    tinted.tint = SolidBrush{Color::fromArgb(0x80FF0000)};
    CHECK(static_cast<Brush>(tinted) != baseBrush);

    ImageBrush sliced = base;
    sliced.nineSlice = NineSlice{Thickness::all(8.0f)};
    CHECK(static_cast<Brush>(sliced) != baseBrush);

    ImageBrush sampled = base;
    sampled.interpolation = Interpolation::Nearest;
    CHECK(static_cast<Brush>(sampled) != baseBrush);
}

TEST_CASE("Image brushes support UV transforms", "[imagebrush]") {
    ImageBrush mirrored{.image = makeBitmap()};
    mirrored.transform = Transform2D::reflection(true, false);

    const Brush brush = mirrored;
    REQUIRE(brush.asImage() != nullptr);
    CHECK(brush.asImage()->transform == Transform2D::reflection(true, false));
    CHECK_FALSE(brush.hasDegenerateTransform());

    const Brush shifted = brush.transformed(Transform2D::translation(jewel::Point{0.25f, 0.0f}));
    REQUIRE(shifted.asImage() != nullptr);
    CHECK(shifted.asImage()->transform ==
          Transform2D::reflection(true, false).then(Transform2D::translation(jewel::Point{0.25f, 0.0f})));

    const Brush collapsed = brush.transformed(Transform2D::scale(0.0f, 1.0f));
    CHECK(collapsed.hasDegenerateTransform());
}

TEST_CASE("An empty bitmap is visible from the brush", "[imagebrush]") {
    const ImageBrush image;
    const Brush brush = image;
    CHECK(brush.type() == BrushType::Image);
    REQUIRE(brush.asImage() != nullptr);
    CHECK(brush.asImage()->image.isEmpty());
}
