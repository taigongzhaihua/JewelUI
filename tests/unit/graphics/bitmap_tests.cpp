#include <catch_amalgamated.hpp>

#include <jewel/graphics/bitmap.hpp>

#include <array>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace {

using jewel::Bitmap;
using jewel::Size;

/// 3x2 PNG generated once and embedded so the test needs no asset files.
/// Row 0: red, green, blue. Row 1: yellow, cyan, magenta.
constexpr std::array<std::uint8_t, 131> kTestPng{
    0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A, 0x00, 0x00, 0x00, 0x0D, 0x49, 0x48, 0x44, 0x52,
    0x00, 0x00, 0x00, 0x03, 0x00, 0x00, 0x00, 0x02, 0x08, 0x06, 0x00, 0x00, 0x00, 0x9D, 0x74, 0x66,
    0x1A, 0x00, 0x00, 0x00, 0x01, 0x73, 0x52, 0x47, 0x42, 0x00, 0xAE, 0xCE, 0x1C, 0xE9, 0x00, 0x00,
    0x00, 0x04, 0x67, 0x41, 0x4D, 0x41, 0x00, 0x00, 0xB1, 0x8F, 0x0B, 0xFC, 0x61, 0x05, 0x00, 0x00,
    0x00, 0x09, 0x70, 0x48, 0x59, 0x73, 0x00, 0x00, 0x0E, 0xC3, 0x00, 0x00, 0x0E, 0xC3, 0x01, 0xC7,
    0x6F, 0xA8, 0x64, 0x00, 0x00, 0x00, 0x18, 0x49, 0x44, 0x41, 0x54, 0x18, 0x57, 0x63, 0xF8, 0xCF,
    0x00, 0x44, 0x20, 0xC8, 0xF0, 0x1F, 0x48, 0x82, 0x99, 0x40, 0xC0, 0xF0, 0xFF, 0x3F, 0x00, 0xAA,
    0x6F, 0x0E, 0xF2, 0x9D, 0xC1, 0x1F, 0xDA, 0x00, 0x00, 0x00, 0x00, 0x49, 0x45, 0x4E, 0x44, 0xAE,
    0x42, 0x60, 0x82,
};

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

std::span<const std::byte> asBytes() {
    return {reinterpret_cast<const std::byte*>(kTestPng.data()), kTestPng.size()};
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

TEST_CASE("PNG bytes decode to RGBA8 pixels", "[bitmap][decode]") {
    const auto decoded = Bitmap::decode(asBytes());
    REQUIRE(decoded);
    const Bitmap& bitmap = *decoded;

    CHECK(bitmap.pixelSize() == Size{3.0f, 2.0f});
    CHECK(bitmap.pixels().size() == 24);
    // Straight RGBA, row major: the decoder never premultiplies.
    CHECK_FALSE(bitmap.isPremultiplied());

    const auto pixel = [&bitmap](std::size_t x, std::size_t y, std::size_t channel) {
        return bitmap.pixels()[(y * 3 + x) * 4 + channel];
    };
    CHECK(pixel(0, 0, 0) == 255);  // red
    CHECK(pixel(0, 0, 1) == 0);
    CHECK(pixel(1, 0, 1) == 255);  // green
    CHECK(pixel(2, 0, 2) == 255);  // blue
    CHECK(pixel(0, 1, 0) == 255);  // yellow
    CHECK(pixel(0, 1, 1) == 255);
    CHECK(pixel(1, 1, 2) == 255);  // cyan
    CHECK(pixel(2, 1, 0) == 255);  // magenta
    CHECK(pixel(2, 1, 2) == 255);
    for (std::size_t index = 0; index < 6; ++index) {
        CHECK(pixel(index % 3, index / 3, 3) == 255);  // opaque
    }
}

TEST_CASE("PNG files decode the same way as memory buffers", "[bitmap][decode]") {
    const std::filesystem::path path =
        std::filesystem::temp_directory_path() / "jewel-bitmap-decode-test.png";
    {
        std::ofstream file(path, std::ios::binary);
        REQUIRE(file.good());
        file.write(reinterpret_cast<const char*>(kTestPng.data()),
                   static_cast<std::streamsize>(kTestPng.size()));
    }

    const auto loaded = Bitmap::loadFromFile(path.string());
    std::filesystem::remove(path);

    REQUIRE(loaded);
    CHECK(loaded->pixelSize() == Size{3.0f, 2.0f});
    CHECK(loaded->pixels().size() == 24);
    CHECK(loaded->pixels()[0] == 255);
}

TEST_CASE("Undecodable input is reported, not guessed", "[bitmap][decode]") {
    const std::array<std::uint8_t, 6> garbage{0x00, 0x01, 0x02, 0x03, 0x04, 0x05};
    const auto garbageResult = Bitmap::decode(
        {reinterpret_cast<const std::byte*>(garbage.data()), garbage.size()});
    REQUIRE_FALSE(garbageResult);
    CHECK(garbageResult.error().code != jewel::ErrorCode::Internal);

    const auto emptyResult = Bitmap::decode({});
    REQUIRE_FALSE(emptyResult);
    CHECK(emptyResult.error().code == jewel::ErrorCode::InvalidArgument);

    const auto missing = Bitmap::loadFromFile("this-file-does-not-exist.png");
    REQUIRE_FALSE(missing);
    CHECK(missing.error().code == jewel::ErrorCode::IoError);
}

TEST_CASE("A truncated image fails instead of producing partial pixels", "[bitmap][decode]") {
    const auto truncated = Bitmap::decode({asBytes().data(), kTestPng.size() / 2});
    REQUIRE_FALSE(truncated);
    CHECK(truncated.error().code != jewel::ErrorCode::Internal);
}
