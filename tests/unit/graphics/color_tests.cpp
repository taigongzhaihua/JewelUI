#include <catch_amalgamated.hpp>

#include <jewel/graphics/color.hpp>

namespace {

using jewel::Color;

} // namespace

TEST_CASE("Defaults are opaque black", "[color]") {
    const Color color;
    CHECK(color.r == 0.0f);
    CHECK(color.g == 0.0f);
    CHECK(color.b == 0.0f);
    CHECK(color.a == 1.0f);
}

TEST_CASE("sRGB input is stored linear", "[color]") {
    // IEC 61966-2-1: 0.5 sRGB encodes 0.21404114 linear.
    const Color mid = Color::fromSrgb(0.5f, 0.5f, 0.5f);
    CHECK(mid.r == Catch::Approx(0.21404114f).epsilon(0.0001));
    CHECK(mid.a == 1.0f);

    const Color white = Color::fromSrgb(1.0f, 1.0f, 1.0f);
    CHECK(white.r == Catch::Approx(1.0f));

    // The linear segment near black avoids the pow singularity.
    const Color dark = Color::fromSrgb(0.02f, 0.02f, 0.02f);
    CHECK(dark.r == Catch::Approx(0.02f / 12.92f).epsilon(0.0001));
}

TEST_CASE("Alpha is never gamma encoded", "[color]") {
    const Color color = Color::fromArgb(0x80408020u);
    CHECK(color.a == Catch::Approx(128.0f / 255.0f));
    CHECK(color.r == Catch::Approx(jewel::linearFromSrgb(0x40 / 255.0f)).epsilon(0.0001));
    CHECK(color.g == Catch::Approx(jewel::linearFromSrgb(0x80 / 255.0f)).epsilon(0.0001));
    CHECK(color.b == Catch::Approx(jewel::linearFromSrgb(0x20 / 255.0f)).epsilon(0.0001));
}

TEST_CASE("Hex colours are opaque sRGB", "[color]") {
    const Color red = Color::fromHex(0xFF0000u);
    CHECK(red.r == Catch::Approx(1.0f));
    CHECK(red.g == 0.0f);
    CHECK(red.b == 0.0f);
    CHECK(red.a == 1.0f);

    // The high byte of a hex literal must not leak into alpha.
    const Color white = Color::fromHex(0xFFFFFFu);
    CHECK(white.a == 1.0f);
    CHECK(white.r == Catch::Approx(1.0f));
}

TEST_CASE("withAlpha keeps the colour and replaces alpha", "[color]") {
    const Color base = Color::fromHex(0x3366CCu);
    const Color faded = base.withAlpha(0.25f);
    CHECK(faded.r == base.r);
    CHECK(faded.g == base.g);
    CHECK(faded.b == base.b);
    CHECK(faded.a == 0.25f);
}

TEST_CASE("Premultiplying round-trips", "[color]") {
    const Color base = Color::fromSrgb(0.8f, 0.4f, 0.2f, 0.5f);
    const Color premultiplied = base.premultiplied();
    CHECK(premultiplied.r == Catch::Approx(base.r * 0.5f));
    CHECK(premultiplied.g == Catch::Approx(base.g * 0.5f));
    CHECK(premultiplied.a == 0.5f);

    const Color restored = premultiplied.unpremultiplied();
    CHECK(restored.r == Catch::Approx(base.r).epsilon(0.0001));
    CHECK(restored.g == Catch::Approx(base.g).epsilon(0.0001));
    CHECK(restored.b == Catch::Approx(base.b).epsilon(0.0001));

    // Premultiplying a fully transparent colour zeroes its channels, so there is
    // nothing left to divide back out.
    const Color transparent{0.2f, 0.3f, 0.4f, 0.0f};
    CHECK(transparent.premultiplied() == Color{0.0f, 0.0f, 0.0f, 0.0f});
    CHECK(transparent.premultiplied().unpremultiplied() == Color{0.0f, 0.0f, 0.0f, 0.0f});
}

TEST_CASE("toSrgb undoes fromSrgb", "[color]") {
    for (const float channel : {0.0f, 0.05f, 0.25f, 0.5f, 0.75f, 1.0f}) {
        const Color linear = Color::fromSrgb(channel, channel * 0.5f, 1.0f - channel, 0.5f);
        const Color encoded = linear.toSrgb();
        CHECK(encoded.r == Catch::Approx(channel).margin(0.0002f));
        CHECK(encoded.g == Catch::Approx(channel * 0.5f).margin(0.0002f));
        CHECK(encoded.b == Catch::Approx(1.0f - channel).margin(0.0002f));
        CHECK(encoded.a == 0.5f);
    }
}

TEST_CASE("HDR values are not clamped", "[color]") {
    const Color bright{4.0f, 2.0f, 1.0f, 1.0f};
    CHECK(bright.toSrgb().r > 1.0f);
    CHECK(bright.premultiplied().r == 4.0f);
}
