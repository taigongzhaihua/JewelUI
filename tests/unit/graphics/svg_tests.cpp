// SVG 文档解析（设计 02 §4，S5.7）：图元、样式继承、变换、视口与安全限制。
//
// 断言尽量用可手算的量：元素数量、包围盒、描边宽度与放置变换的采样点。

#include <catch_amalgamated.hpp>

#include <array>

#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/ellipse_shape.hpp>
#include <jewel/graphics/path.hpp>
#include <jewel/graphics/svg_document.hpp>

#include <string>
#include <vector>

namespace {

using jewel::Color;
using jewel::Point;
using jewel::Rect;
using jewel::Result;
using jewel::Shape;
using jewel::Size;
using jewel::SvgAlign;
using jewel::SvgDocument;
using jewel::SvgPalette;
using jewel::SvgPaint;
using jewel::SvgShape;
using jewel::Transform2D;

SvgDocument parseOk(std::string_view source) {
    const Result<SvgDocument> parsed = SvgDocument::parse(source);
    REQUIRE(parsed.hasValue());
    return parsed.value();
}

} // namespace

TEST_CASE("A document compiles its shapes onto the shared geometry family", "[svg]") {
    const SvgDocument document = parseOk(R"svg(
        <svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24">
          <rect x="2" y="2" width="8" height="6" fill="#ff0000"/>
          <circle cx="18" cy="6" r="4" fill="none" stroke="#00ff00" stroke-width="2"/>
          <path d="M2 18 L10 18 L6 22 Z" fill="currentColor"/>
        </svg>)svg");

    REQUIRE(document.itemCount() == 3);
    CHECK(document.viewBox() == (Rect{0.0f, 0.0f, 24.0f, 24.0f}));
    CHECK(document.size() == (Size{24.0f, 24.0f}));

    // 矩形落在自己的 x/y 上，宽高与属性一致。
    const Rect rectBounds = document.items()[0].shape.bounds();
    CHECK(rectBounds.x == Catch::Approx(2.0f));
    CHECK(rectBounds.y == Catch::Approx(2.0f));
    CHECK(rectBounds.width == Catch::Approx(8.0f));
    CHECK(rectBounds.height == Catch::Approx(6.0f));
    CHECK(document.items()[0].fill.kind == SvgPaint::Kind::Solid);

    // 圆只有描边：填充是 none，描边宽度进入 StrokeStyle。
    const jewel::SvgItem& circle = document.items()[1];
    CHECK(circle.fill.isNone());
    CHECK_FALSE(circle.stroke.isNone());
    CHECK(circle.strokeStyle.width == Catch::Approx(2.0f));
    const Rect circleBounds = circle.shape.bounds();
    CHECK(circleBounds.width == Catch::Approx(8.0f));
    CHECK(circleBounds.height == Catch::Approx(8.0f));

    // currentColor 保留成引用，等绘制前再解析。
    CHECK(document.items()[2].fill.kind == SvgPaint::Kind::CurrentColor);
}

TEST_CASE("Style inheritance and inline style follow the SVG cascade", "[svg]") {
    const SvgDocument document = parseOk(R"svg(
        <svg viewBox="0 0 10 10">
          <g fill="#112233" stroke="#445566" stroke-width="3" opacity="0.5">
            <rect width="4" height="4"/>
            <rect width="4" height="4" style="fill:#abcdef; stroke-width:1"/>
            <rect width="4" height="4" fill="#000000"/>
          </g>
        </svg>)svg");

    REQUIRE(document.itemCount() == 3);
    // 子元素继承组的填充与描边，并乘上组的不透明度。
    CHECK(document.items()[0].fill.color.g > 0.0f);
    CHECK(document.items()[0].strokeStyle.width == Catch::Approx(3.0f));
    CHECK(document.items()[0].opacity == Catch::Approx(0.5f));

    // 行内样式覆盖继承来的宽度。
    CHECK(document.items()[1].strokeStyle.width == Catch::Approx(1.0f));

    // 呈现属性覆盖继承值。
    CHECK(document.items()[2].fill.color.r < 0.01f);
    CHECK(document.items()[2].fill.color.g < 0.01f);
}

TEST_CASE("The palette resolves currentColor without re-parsing geometry", "[svg]") {
    const SvgDocument document = parseOk(R"svg(
        <svg viewBox="0 0 10 10">
          <rect width="10" height="10" fill="currentColor" fill-opacity="0.5"/>
        </svg>)svg");

    REQUIRE(document.itemCount() == 1);
    // 未指定调色板时解析成默认的黑色。
    const std::vector<SvgShape> black = document.toShapes();
    REQUIRE(black.size() == 1);
    REQUIRE_FALSE(black[0].fill.isNone());
    const Color defaultColor = black[0].fill.flatColor().value_or(Color{});
    CHECK(defaultColor.r < 0.01f);
    CHECK(defaultColor.a == Catch::Approx(0.5f));

    // 换一套调色板只改颜色，几何与条目数量不变。
    SvgPalette palette;
    palette.currentColor = Color::fromArgb(0xFF3366FF);
    const std::vector<SvgShape> blue = document.toShapes(palette);
    REQUIRE(blue.size() == 1);
    const Color blueColor = blue[0].fill.flatColor().value_or(Color{});
    CHECK(blueColor.b > 0.9f);
    CHECK(blue[0].shape.bounds() == black[0].shape.bounds());
}

TEST_CASE("The transform grammar accepts every SVG function", "[svg]") {
    const std::array<const char*, 6> transforms{"translate(10,0)",
                                                "scale(2)",
                                                "matrix(1,0,0,1,5,5)",
                                                "rotate(45)",
                                                "skewX(10)",
                                                "translate(10,0) scale(2)"};
    for (const char* transform : transforms) {
        const std::string source =
            std::string(R"svg(<svg viewBox="0 0 10 10"><g transform=")svg") + transform +
            R"svg("><rect width="1" height="1" fill="#000000"/></g></svg>)svg";
        const Result<SvgDocument> parsed = SvgDocument::parse(source);
        INFO(transform);
        REQUIRE(parsed.hasValue());
        INFO(parsed.value().warnings().size() << " warnings");
        CHECK(parsed.value().itemCount() == 1);
        CHECK(parsed.value().warnings().empty());
    }
}

TEST_CASE("Transforms compose right to left and scale the stroke width", "[svg]") {
    const SvgDocument document = parseOk(R"svg(
        <svg viewBox="0 0 100 100">
          <g transform="translate(10,0) scale(2)">
            <rect width="10" height="10" fill="none" stroke="#000000" stroke-width="1"/>
            <rect width="10" height="10" fill="none" stroke="#000000" stroke-width="1"
                  vector-effect="non-scaling-stroke"/>
          </g>
        </svg>)svg");

    REQUIRE(document.itemCount() == 2);
    // translate(10) scale(2)：先缩放再平移，因此局部原点落在 (10, 0)、宽度是 20。
    const Rect bounds = document.items()[0].shape.bounds();
    CHECK(bounds.x == Catch::Approx(10.0f));
    CHECK(bounds.y == Catch::Approx(0.0f));
    CHECK(bounds.width == Catch::Approx(20.0f));
    CHECK(bounds.height == Catch::Approx(20.0f));

    // 普通描边随变换放大，non-scaling-stroke 保持屏幕宽度。
    CHECK(document.items()[0].strokeStyle.width == Catch::Approx(2.0f));
    CHECK(document.items()[1].strokeStyle.width == Catch::Approx(1.0f));
    CHECK(document.items()[1].strokeStyle.scaling == jewel::StrokeScaling::NonScaling);
}

TEST_CASE("Applying a placement transform scales strokes and dashes with the geometry", "[svg]") {
    const SvgDocument document = parseOk(R"svg(
        <svg viewBox="0 0 10 10">
          <path d="M1 5 L9 5" fill="none" stroke="#000000" stroke-width="2"
                stroke-dasharray="2 4" stroke-dashoffset="1"/>
          <path d="M1 5 L9 5" fill="none" stroke="#000000" stroke-width="2"
                vector-effect="non-scaling-stroke"/>
        </svg>)svg");

    const std::vector<SvgShape> shapes = document.toShapes();
    REQUIRE(shapes.size() == 2);
    const SvgShape scaled = shapes[0].transformed(Transform2D::scale(2.0f, 2.0f));
    CHECK(scaled.shape.bounds().width == Catch::Approx(16.0f));
    CHECK(scaled.stroke.width == Catch::Approx(4.0f));
    CHECK(scaled.stroke.dash.offset == Catch::Approx(2.0f));
    REQUIRE(scaled.stroke.dash.pattern.size() == 2);
    CHECK(scaled.stroke.dash.pattern[0] == Catch::Approx(4.0f));
    CHECK(scaled.stroke.dash.pattern[1] == Catch::Approx(8.0f));

    const SvgShape fixed = shapes[1].transformed(Transform2D::scale(2.0f, 2.0f));
    CHECK(fixed.shape.bounds().width == Catch::Approx(16.0f));
    CHECK(fixed.stroke.width == Catch::Approx(2.0f));
}

TEST_CASE("placement maps the view box with preserveAspectRatio", "[svg]") {
    const SvgDocument document = parseOk(
        R"svg(<svg viewBox="0 0 24 24"><rect width="24" height="24" fill="#000000"/></svg>)svg");
    // 默认 xMidYMid meet：等比缩放到 1，水平居中偏移 12。
    const Transform2D centered = document.placement(Size{48.0f, 24.0f});
    CHECK(centered.transformPoint(Point{0.0f, 0.0f}).x == Catch::Approx(12.0f));
    CHECK(centered.transformPoint(Point{24.0f, 24.0f}).x == Catch::Approx(36.0f));
    CHECK(centered.transformPoint(Point{24.0f, 24.0f}).y == Catch::Approx(24.0f));

    // preserveAspectRatio="none"：两个轴独立拉伸。
    const SvgDocument stretched = parseOk(
        R"svg(<svg viewBox="0 0 24 24" preserveAspectRatio="none">)svg"
        R"svg(<rect width="24" height="24" fill="#000000"/></svg>)svg");
    const Transform2D none = stretched.placement(Size{48.0f, 24.0f});
    CHECK(none.transformPoint(Point{0.0f, 0.0f}).x == Catch::Approx(0.0f));
    CHECK(none.transformPoint(Point{24.0f, 24.0f}).x == Catch::Approx(48.0f));
    CHECK(none.transformPoint(Point{24.0f, 24.0f}).y == Catch::Approx(24.0f));
    CHECK(stretched.aspectRatio().align == SvgAlign::None);

    // xMaxYMax meet：贴右下角。
    const SvgDocument corner = parseOk(
        R"svg(<svg viewBox="0 0 24 24" preserveAspectRatio="xMaxYMax meet">)svg"
        R"svg(<rect width="24" height="24" fill="#000000"/></svg>)svg");
    const Transform2D maxMax = corner.placement(Size{48.0f, 24.0f});
    CHECK(maxMax.transformPoint(Point{0.0f, 0.0f}).x == Catch::Approx(24.0f));
    CHECK(corner.aspectRatio().align == SvgAlign::MaxMax);
}

TEST_CASE("Every primitive maps to a shape with the right bounds", "[svg]") {
    const SvgDocument document = parseOk(R"svg(
        <svg viewBox="0 0 100 100">
          <rect x="10" y="20" width="30" height="40" rx="4" fill="#000000"/>
          <ellipse cx="50" cy="50" rx="10" ry="5" fill="#000000"/>
          <line x1="0" y1="0" x2="20" y2="10" stroke="#000000"/>
          <polyline points="0,0 10,10 20,0" fill="none" stroke="#000000"/>
          <polygon points="30,30 40,30 35,40" fill="#000000"/>
        </svg>)svg");

    REQUIRE(document.itemCount() == 5);
    CHECK(document.items()[0].shape.bounds() == (Rect{10.0f, 20.0f, 30.0f, 40.0f}));
    const Rect ellipse = document.items()[1].shape.bounds();
    CHECK(ellipse.x == Catch::Approx(40.0f));
    CHECK(ellipse.width == Catch::Approx(20.0f));
    CHECK(ellipse.height == Catch::Approx(10.0f));
    const Rect line = document.items()[2].shape.bounds();
    CHECK(line.width == Catch::Approx(20.0f));
    CHECK(line.height == Catch::Approx(10.0f));
    CHECK(document.items()[3].fill.isNone());
    CHECK(document.items()[4].shape.bounds() == (Rect{30.0f, 30.0f, 10.0f, 10.0f}));
}

TEST_CASE("fill-rule reaches the geometry", "[svg]") {
    const SvgDocument document = parseOk(R"svg(
        <svg viewBox="0 0 10 10">
          <path d="M0,0 H10 V10 H0 Z M2,2 H8 V8 H2 Z" fill="#000000" fill-rule="evenodd"/>
        </svg>)svg");

    REQUIRE(document.itemCount() == 1);
    const Shape shape = document.items()[0].shape;
    // 中间被挖空：evenodd 生效。
    CHECK_FALSE(shape.contains(Point{5.0f, 5.0f}));
    CHECK(shape.contains(Point{1.0f, 5.0f}));
}

TEST_CASE("Malformed input is rejected without throwing", "[svg]") {
    CHECK_FALSE(SvgDocument::parse("").hasValue());
    CHECK_FALSE(SvgDocument::parse("not xml").hasValue());
    CHECK_FALSE(SvgDocument::parse("<svg><rect></svg>").hasValue());
    CHECK_FALSE(SvgDocument::parse("<svg><rect width='1' height='1'></svg>").hasValue());
    // DTD 被禁用：既防实体展开，也防 billion laughs。
    CHECK_FALSE(SvgDocument::parse(
                    R"svg(<!DOCTYPE svg [<!ENTITY a "aaaaaaaaaa">]><svg></svg>)svg")
                    .hasValue());
    // 未知实体不展开。
    CHECK_FALSE(SvgDocument::parse(R"svg(<svg><rect width="&foo;" height="1"/></svg>)svg")
                    .hasValue());
}

TEST_CASE("Linear and radial gradients resolve into gradient brushes", "[svg]") {
    const SvgDocument document = parseOk(R"svg(
        <svg viewBox="0 0 10 10">
          <defs>
            <linearGradient id="g" x1="0" y1="0" x2="0" y2="1">
              <stop offset="0" stop-color="#ff0000"/>
              <stop offset="100%" stop-color="#0000ff" stop-opacity="0.5"/>
            </linearGradient>
            <radialGradient id="r" cx="0.5" cy="0.5" r="0.5">
              <stop offset="0" stop-color="#ffffff"/>
              <stop offset="1" stop-color="#000000"/>
            </radialGradient>
          </defs>
          <rect width="10" height="10" fill="url(#g)"/>
          <circle cx="5" cy="5" r="4" fill="url(#r)"/>
        </svg>)svg");

    REQUIRE(document.itemCount() == 2);
    const std::vector<SvgShape> shapes = document.toShapes();
    REQUIRE(shapes.size() == 2);

    const jewel::LinearGradientBrush* linear = shapes[0].fill.asLinearGradient();
    REQUIRE(linear != nullptr);
    CHECK(linear->start.y == Catch::Approx(0.0f));
    CHECK(linear->end.y == Catch::Approx(1.0f));
    REQUIRE(linear->stops.size() == 2);
    CHECK(linear->stops[0].color.r > 0.9f);
    CHECK(linear->stops[1].color.b > 0.9f);
    CHECK(linear->stops[1].color.a == Catch::Approx(0.5f));

    CHECK(shapes[1].fill.asRadialGradient() != nullptr);
}

TEST_CASE("A clip path intersects the element and its group", "[svg]") {
    const SvgDocument document = parseOk(R"svg(
        <svg viewBox="0 0 10 10">
          <defs>
            <clipPath id="half"><rect width="5" height="10"/></clipPath>
          </defs>
          <g clip-path="url(#half)">
            <rect width="10" height="10" fill="#000000"/>
          </g>
        </svg>)svg");

    REQUIRE(document.itemCount() == 1);
    const Shape clip = document.items()[0].clip;
    REQUIRE_FALSE(clip.isEmpty());
    CHECK(clip.contains(Point{2.0f, 5.0f}));
    CHECK_FALSE(clip.contains(Point{8.0f, 5.0f}));
}

TEST_CASE("objectBoundingBox clip paths scale to the element bounds", "[svg]") {
    const SvgDocument document = parseOk(R"svg(
        <svg viewBox="0 0 10 10">
          <defs>
            <clipPath id="leftHalf" clipPathUnits="objectBoundingBox">
              <rect width="0.5" height="1"/>
            </clipPath>
          </defs>
          <rect x="2" y="2" width="8" height="8" fill="#000000"
                clip-path="url(#leftHalf)"/>
        </svg>)svg");

    REQUIRE(document.itemCount() == 1);
    const Shape clip = document.items()[0].clip;
    REQUIRE_FALSE(clip.isEmpty());
    CHECK(clip.contains(Point{3.0f, 5.0f}));
    CHECK_FALSE(clip.contains(Point{8.0f, 5.0f}));
}

TEST_CASE("A scaled ellipse and a rect intersect into a disc", "[svg]") {
    jewel::EllipseShape circle;
    circle.bounds = jewel::Rect{4.0f, 4.0f, 24.0f, 24.0f};
    const Shape scaled =
        static_cast<Shape>(circle).transformed(jewel::Transform2D::scale(4.0f, 4.0f));
    const Shape frame = jewel::rectShape(jewel::Rect{0.0f, 0.0f, 128.0f, 128.0f});
    const Shape intersection = scaled & frame;
    CHECK(intersection.contains(jewel::Point{64.0f, 64.0f}));
    CHECK_FALSE(intersection.contains(jewel::Point{4.0f, 4.0f}));
    // 渲染走的是路径布尔，而不是形状层的 SDF 组合，因此这一步必须单独成立。
    const jewel::Path flattened = intersection.toPath();
    CHECK(flattened.contains(jewel::Point{64.0f, 64.0f}));
    CHECK_FALSE(flattened.contains(jewel::Point{4.0f, 4.0f}));
}

TEST_CASE("Unsupported content degrades to warnings instead of failures", "[svg]") {
    const SvgDocument document = parseOk(R"svg(
        <svg viewBox="0 0 10 10">
          <text x="0" y="5">hi</text>
          <rect width="10" height="10" fill="#000000"/>
          <path d="M0,0 L" fill="#000000"/>
          <mystery width="5"/>
          <defs><marker id="m"/></defs>
        </svg>)svg");

    // 只有合法的矩形被画出来，其余内容各自留下一条告警。
    CHECK(document.itemCount() == 1);
    CHECK(document.warnings().size() >= 3);
}
