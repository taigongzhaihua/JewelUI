#include <catch_amalgamated.hpp>

#include <jewel/graphics/acrylic_brush.hpp>
#include <jewel/graphics/blur_brush.hpp>
#include <jewel/graphics/brush.hpp>
#include <jewel/graphics/gradient_brush.hpp>
#include <jewel/graphics/image_brush.hpp>
#include <jewel/graphics/solid_brush.hpp>

#include <type_traits>
#include <unordered_set>
#include <vector>

namespace {

using jewel::AcrylicBrush;
using jewel::BlurBrush;
using jewel::Brush;
using jewel::BrushType;
using jewel::Color;
using jewel::GradientSpread;
using jewel::GradientStop;
using jewel::ImageBrush;
using jewel::LinearGradientBrush;
using jewel::Point;
using jewel::RadialGradientBrush;
using jewel::SolidBrush;
using jewel::SweepGradientBrush;
using jewel::Transform2D;

std::vector<GradientStop> twoStops() {
    return {GradientStop{0.0f, Color::fromHex(0xFF0000)},
            GradientStop{1.0f, Color::fromHex(0x0000FF)}};
}

} // namespace

TEST_CASE("Brushes are the only painting entry point", "[brush]") {
    // 具体画刷可以隐式转换，裸颜色和位图不可以；这样任何绘制 API
    // 都无法悄悄接受 `Color` 或 `Bitmap`。
    static_assert(std::is_convertible_v<SolidBrush, Brush>);
    static_assert(std::is_convertible_v<LinearGradientBrush, Brush>);
    static_assert(std::is_convertible_v<BlurBrush, Brush>);
    static_assert(!std::is_convertible_v<Color, Brush>);
    static_assert(!std::is_constructible_v<Brush, Color>);
    CHECK(true);
}

TEST_CASE("The default brush paints nothing", "[brush]") {
    const Brush brush;
    CHECK(brush.isNone());
    CHECK(brush.type() == BrushType::None);
    CHECK(brush.asSolid() == nullptr);
    CHECK_FALSE(brush.hasDegenerateTransform());

    CHECK(Brush::none() == brush);
    CHECK(Brush::none().withOpacity(0.5f).isNone());
    CHECK(Brush::none().transformed(Transform2D::rotation(1.0f)).isNone());
}

TEST_CASE("A solid brush keeps its colour", "[brush]") {
    const Brush brush = SolidBrush{Color::fromArgb(0xFF3366CC)};
    CHECK(brush.type() == BrushType::Solid);
    REQUIRE(brush.asSolid() != nullptr);
    CHECK(brush.asSolid()->color == Color::fromArgb(0xFF3366CC));
    CHECK(brush.asSolid()->color.a == 1.0f);
    CHECK(brush.opacity() == 1.0f);
}

TEST_CASE("Copies share one immutable payload", "[brush]") {
    const Brush brush = SolidBrush{Color::fromHex(0x123456)};
    const Brush copy = brush;
    CHECK(copy == brush);
    CHECK(copy.asSolid() == brush.asSolid());

    // 变换与不透明度生成新的载荷，而不是就地修改。
    const Brush faded = brush.withOpacity(0.5f);
    CHECK(faded != brush);
    CHECK(brush.opacity() == 1.0f);
    CHECK(faded.asSolid()->color == brush.asSolid()->color);
}

TEST_CASE("Equality and hashing follow content", "[brush]") {
    const Brush red = SolidBrush{Color::fromHex(0xFF0000)};
    const Brush redAgain = SolidBrush{Color::fromHex(0xFF0000)};
    const Brush blue = SolidBrush{Color::fromHex(0x0000FF)};

    CHECK(red == redAgain);
    CHECK(red != blue);
    CHECK(red.hash() == redAgain.hash());
    CHECK(red.hash() != blue.hash());

    std::unordered_set<std::size_t> keys{red.hash(), redAgain.hash(), blue.hash()};
    CHECK(keys.size() == 2);

    // 内容相同的渐变即使分别构造，哈希值也相同。
    LinearGradientBrush linear;
    linear.stops = twoStops();
    const Brush first = linear;
    const Brush second = linear;
    CHECK(first == second);
    CHECK(first.hash() == second.hash());
}

TEST_CASE("Gradient stops are normalised when a brush is built", "[brush]") {
    LinearGradientBrush linear;
    linear.stops = {GradientStop{0.9f, Color::fromHex(0xFF0000)},
                    GradientStop{-1.0f, Color::fromHex(0x00FF00)},
                    GradientStop{0.4f, Color::fromHex(0x0000FF)},
                    GradientStop{2.0f, Color::fromHex(0xFFFFFF)}};

    const Brush brush = linear;
    REQUIRE(brush.asLinearGradient() != nullptr);
    const std::vector<GradientStop>& stops = brush.asLinearGradient()->stops;
    REQUIRE(stops.size() == 4);
    CHECK(stops[0].offset == 0.0f);  // 由 -1 钳制而来
    CHECK(stops[1].offset == 0.4f);
    CHECK(stops[2].offset == 0.9f);
    CHECK(stops[3].offset == 1.0f);  // 由 2 钳制而来

    // 单调性要求：位于较大偏移之后的较小偏移会被抬高。
    LinearGradientBrush descending;
    descending.stops = {GradientStop{0.8f, Color::fromHex(0xFF0000)},
                        GradientStop{0.2f, Color::fromHex(0x00FF00)}};
    const Brush monotonic = descending;
    REQUIRE(monotonic.asLinearGradient() != nullptr);
    CHECK(monotonic.asLinearGradient()->stops[1].offset == 0.8f);
}

TEST_CASE("Degenerate gradients collapse to simpler brushes", "[brush]") {
    LinearGradientBrush empty;
    CHECK(static_cast<Brush>(empty).isNone());

    LinearGradientBrush single;
    single.stops = {GradientStop{0.5f, Color::fromHex(0x336699)}};
    const Brush solid = single;
    CHECK(solid.type() == BrushType::Solid);
    REQUIRE(solid.asSolid() != nullptr);
    CHECK(solid.asSolid()->color == Color::fromHex(0x336699));

    // 所有色标共用同一颜色时等价于纯色填充。
    LinearGradientBrush flat;
    flat.stops = {GradientStop{0.0f, Color::fromHex(0x112233)},
                  GradientStop{1.0f, Color::fromHex(0x112233)}};
    CHECK(static_cast<Brush>(flat).type() == BrushType::Solid);

    // 两个相同的色标即使位置不同，仍然退化为纯色。
    RadialGradientBrush radial;
    radial.stops = {GradientStop{0.25f, Color::fromHex(0x445566)}};
    CHECK(static_cast<Brush>(radial).type() == BrushType::Solid);
}

TEST_CASE("flatColor reports the single colour a brush paints with", "[brush]") {
    CHECK(Brush{SolidBrush{Color::fromHex(0x336699)}}.flatColor() == Color::fromHex(0x336699));

    // 真正的渐变没有单一颜色。只能画纯色的调用方（字形批次、单色着色）
    // 取第一个色标，也就是渐变的起点，因此得到的近似仍然合理。
    LinearGradientBrush linear;
    linear.stops = {GradientStop{0.2f, Color::fromHex(0xFF8800)},
                    GradientStop{1.0f, Color::fromHex(0x0088FF)}};
    CHECK(Brush{linear}.flatColor() == Color::fromHex(0xFF8800));

    RadialGradientBrush radial;
    radial.stops = {GradientStop{0.0f, Color::fromHex(0x112233)},
                    GradientStop{1.0f, Color::fromHex(0x445566)}};
    CHECK(Brush{radial}.flatColor() == Color::fromHex(0x112233));

    SweepGradientBrush sweep;
    sweep.stops = {GradientStop{0.0f, Color::fromHex(0xAA0011)},
                   GradientStop{1.0f, Color::fromHex(0x00AA11)}};
    CHECK(Brush{sweep}.flatColor() == Color::fromHex(0xAA0011));

    // 需要绑定资源的画刷，或者什么都不画的画刷，都没有单一颜色。
    CHECK_FALSE(Brush{}.flatColor().has_value());
    CHECK_FALSE(Brush::none().flatColor().has_value());
    CHECK_FALSE(Brush{BlurBrush{}}.flatColor().has_value());
    CHECK_FALSE(Brush{AcrylicBrush{}}.flatColor().has_value());
    CHECK_FALSE(Brush{ImageBrush{}}.flatColor().has_value());
}

TEST_CASE("Gradient brushes expose their geometry", "[brush]") {
    LinearGradientBrush linear;
    linear.start = Point{0.0f, 0.0f};
    linear.end = Point{0.0f, 1.0f};
    linear.stops = twoStops();
    linear.spread = GradientSpread::Mirror;

    const Brush brush = linear;
    REQUIRE(brush.asLinearGradient() != nullptr);
    CHECK(brush.asLinearGradient()->end.y == 1.0f);
    CHECK(brush.asLinearGradient()->spread == GradientSpread::Mirror);
    CHECK(brush.asRadialGradient() == nullptr);

    RadialGradientBrush radial;
    radial.stops = twoStops();
    CHECK(static_cast<Brush>(radial).type() == BrushType::Radial);

    SweepGradientBrush sweep;
    sweep.stops = twoStops();
    CHECK(static_cast<Brush>(sweep).type() == BrushType::Sweep);
    REQUIRE(static_cast<Brush>(sweep).asSweepGradient() != nullptr);
    CHECK(static_cast<Brush>(sweep).asSweepGradient()->endAngle > 6.0f);
}

TEST_CASE("Opacity multiplies and composes", "[brush]") {
    const Brush base = SolidBrush{Color::fromArgb(0xFFFFFFFF)};
    const Brush half = base.withOpacity(0.5f);
    CHECK(half.opacity() == 0.5f);

    const Brush quarter = half.withOpacity(0.5f);
    CHECK(quarter.opacity() == Catch::Approx(0.25f));

    // 不透明度会被钳制，且不改动载荷。
    CHECK(base.withOpacity(4.0f).opacity() == 1.0f);
    CHECK(half.asSolid()->color == base.asSolid()->color);
    CHECK(half != base);
    CHECK(quarter.hash() != half.hash());

    LinearGradientBrush linear;
    linear.stops = twoStops();
    const Brush gradient = static_cast<Brush>(linear).withOpacity(0.3f);
    REQUIRE(gradient.asLinearGradient() != nullptr);
    CHECK(gradient.opacity() == 0.3f);
}

TEST_CASE("transformed stacks onto the brush's own transform", "[brush]") {
    LinearGradientBrush linear;
    linear.stops = twoStops();
    linear.transform = Transform2D::translation(Point{2.0f, 0.0f});

    const Transform2D extra = Transform2D::scale(3.0f, 3.0f);
    const Brush brush = static_cast<Brush>(linear).transformed(extra);
    REQUIRE(brush.asLinearGradient() != nullptr);
    CHECK(brush.asLinearGradient()->transform == linear.transform.then(extra));

    // 纯色与背景画刷没有可供变换的空间。
    const Brush solid = SolidBrush{Color::fromHex(0xFFFFFF)};
    CHECK(solid.transformed(extra) == solid);

    const Brush blur = BlurBrush{.radius = 8.0f};
    CHECK(blur.transformed(extra) == blur);

    const Brush acrylic = AcrylicBrush{};
    CHECK(acrylic.transformed(extra) == acrylic);
}

TEST_CASE("Degenerate brush transforms are reported", "[brush]") {
    LinearGradientBrush collapsed;
    collapsed.stops = twoStops();
    collapsed.transform = Transform2D::scale(0.0f, 1.0f);
    CHECK(static_cast<Brush>(collapsed).hasDegenerateTransform());

    LinearGradientBrush healthy;
    healthy.stops = twoStops();
    healthy.transform = Transform2D::rotation(0.4f);
    CHECK_FALSE(static_cast<Brush>(healthy).hasDegenerateTransform());

    // 之后施加的变换同样可能让画刷退化。
    const Brush broken = static_cast<Brush>(healthy).transformed(Transform2D::scale(0.0f, 2.0f));
    CHECK(broken.hasDegenerateTransform());
}

TEST_CASE("Background brushes carry their parameters", "[brush]") {
    const BlurBrush blur{.radius = 24.0f, .edge = jewel::EdgeMode::Mirror};
    const Brush brush = blur;
    CHECK(brush.type() == BrushType::Blur);
    REQUIRE(brush.asBlur() != nullptr);
    CHECK(brush.asBlur()->radius == 24.0f);
    CHECK(brush.asBlur()->edge == jewel::EdgeMode::Mirror);

    const AcrylicBrush acrylic{.tint = Color::fromArgb(0xCC202020), .blurRadius = 30.0f};
    const Brush acrylicBrush = acrylic;
    CHECK(acrylicBrush.type() == BrushType::Acrylic);
    REQUIRE(acrylicBrush.asAcrylic() != nullptr);
    CHECK(acrylicBrush.asAcrylic()->blurRadius == 30.0f);
    CHECK(acrylicBrush.asAcrylic()->tint == Color::fromArgb(0xCC202020));
    CHECK(acrylicBrush != brush);
}
