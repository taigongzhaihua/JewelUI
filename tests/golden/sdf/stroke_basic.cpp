// 描边、虚线与四边边框的黄金图像检查。
//
// 参照值来自解析计算：居中描边恰好覆盖 `perimeter * width`，虚线覆盖其中的实线
// 比例，边框覆盖外框减去内缩框的面积。这些检查都能发现缝隙、重复混合与断裂的
// 弧长，且无需存储参考图。

#include <catch_amalgamated.hpp>

#include <jewel/graphics/border_style.hpp>
#include <jewel/graphics/dash_style.hpp>
#include <jewel/graphics/stroke_style.hpp>

#include "support/golden_fixture.hpp"

#include <cmath>
#include <numbers>

namespace {

using namespace jewel::golden;

using jewel::BorderStyle;
using jewel::Color;
using jewel::DashStyle;
using jewel::EdgeStroke;
using jewel::Rect;
using jewel::Shape;
using jewel::SolidBrush;
using jewel::StrokeScaling;
using jewel::StrokeStyle;
using jewel::Transform2D;

const Color kWhite = Color::fromHex(0xFFFFFF);
const Color kRed = Color::fromHex(0xCC2222);
const Color kGreen = Color::fromHex(0x22CC44);
const Color kBlue = Color::fromHex(0x2244CC);
const Color kYellow = Color::fromHex(0xEECC22);

// 构造描边条目：用 `width` DIP 绘制形状轮廓，不带虚线。
ShapeItem strokeItem(Shape shape, Color color, float width,
                     Transform2D transform = Transform2D::identity()) {
    ShapeItem shapeItem = item(std::move(shape), Brush{}, transform);
    shapeItem.paint = ShapePaint::Stroke;
    shapeItem.stroke.width = width;
    shapeItem.stroke.brush = SolidBrush{color};
    return shapeItem;
}

// 统计某一行上被覆盖的像素数，用于度量横跨该行的覆盖带宽度。
int coveredAlongRow(const Image& image, int y, double threshold = 0.5) {
    int count = 0;
    for (int x = 0; x < static_cast<int>(image.width); ++x) {
        if (image.coverage(x, y) > threshold) {
            ++count;
        }
    }
    return count;
}

} // namespace

TEST_CASE("A solid stroke covers perimeter times width", "[golden][stroke]") {
    Fixture& g = fixture();
    if (!g.ready()) {
        return;
    }

    // 88x88 的圆角盒，半径 12：周长 = 2*(64+64) + 2*pi*12。
    const double radius = 12.0;
    const double perimeter = 2.0 * (88.0 - 2.0 * radius) * 2.0 + 2.0 * std::numbers::pi * radius;
    const double width = 8.0;

    SceneSnapshot scene;
    scene.items.push_back(strokeItem(box({20.0f, 20.0f, 88.0f, 88.0f}, 12.0f), kWhite, 8.0f));
    const Image image = g.render(scene);
    dump(image, "stroke_solid");

    // 居中覆盖带是外偏移与内偏移之间的面积，因此恰好等于中心线周长乘以宽度。
    CHECK(image.area() == Catch::Approx(perimeter * width).epsilon(0.02));
    // 内外两侧都保持空白。
    CHECK(image.coverage(64, 64) < 0.02);
    CHECK(image.coverage(2, 2) < 0.02);
    // 覆盖带横跨轮廓：左边缘位于 16..24。
    CHECK(image.coverage(18, 64) == Catch::Approx(1.0).margin(0.02));
    CHECK(image.coverage(23, 64) == Catch::Approx(1.0).margin(0.02));
    CHECK(image.coverage(15, 64) < 0.02);
    CHECK(image.coverage(26, 64) < 0.02);
    CHECK(coveredAlongRow(image, 64) == Catch::Approx(16.0).margin(1.5));
}

TEST_CASE("Dashes follow the outline and the offset shifts them", "[golden][stroke]") {
    Fixture& g = fixture();
    if (!g.ready()) {
        return;
    }

    // 没有圆角，轮廓从左上角开始沿上边缘向右：从该点起 16 实、16 虚。
    ShapeItem dashed = strokeItem(box({20.0f, 20.0f, 88.0f, 88.0f}), kWhite, 8.0f);
    dashed.stroke.dash.pattern = {16.0f, 16.0f};

    SceneSnapshot scene;
    scene.items.push_back(dashed);
    const Image first = g.render(scene);
    dump(first, "stroke_dash");

    // 上边缘的覆盖带位于 y 属于 [16, 24]，取其居中一行采样。弧长从左上角起算，
    // 因此 x=64 处已行进 44：实线（44 mod 32 = 12），而 x=40 处行进 20：虚线。
    CHECK(first.coverage(64, 20) == Catch::Approx(1.0).margin(0.03));
    CHECK(first.coverage(40, 20) < 0.03);
    // 轮廓有一半被绘制。
    const double solid = 2.0 * (88.0 + 88.0) * 8.0;
    CHECK(first.area() == Catch::Approx(solid * 0.5).epsilon(0.05));

    // 相位偏移半个周期后虚实互换。只有实例数据变化，几何没有重建。
    ShapeItem shifted = dashed;
    shifted.stroke.dash.offset = 16.0f;
    SceneSnapshot second;
    second.items.push_back(shifted);
    const Image offset = g.render(second);
    dump(offset, "stroke_dash_offset");

    CHECK(offset.coverage(64, 20) < 0.03);
    CHECK(offset.coverage(40, 20) == Catch::Approx(1.0).margin(0.03));
    CHECK(offset.area() == Catch::Approx(first.area()).epsilon(0.02));
}

TEST_CASE("Dashes continue around rounded corners", "[golden][stroke]") {
    Fixture& g = fixture();
    if (!g.ready()) {
        return;
    }

    // 半径 12，虚线 16/16。弧长从左上圆角的终点起算：上边直段为 0..64，
    // 右上圆角为 64..82.8，右边直段从 82.8 开始。
    ShapeItem dashed = strokeItem(box({20.0f, 20.0f, 88.0f, 88.0f}, 12.0f), kWhite, 8.0f);
    dashed.stroke.dash.pattern = {16.0f, 16.0f};

    SceneSnapshot scene;
    scene.items.push_back(dashed);
    const Image image = g.render(scene);
    dump(image, "stroke_dash_rounded");

    // 右边缘上 y=40.5 处已行进 91.35：91.35 mod 32 = 27.35，属于虚线。若按边
    // 重新起算则为 8.5 并会被绘制，因此该点固定了弧长跨圆角连续的性质。
    CHECK(image.coverage(108, 40) < 0.03);
    // 再往下完整一个周期后又是实线。
    CHECK(image.coverage(108, 60) == Catch::Approx(1.0).margin(0.03));

    // 轮廓有一半被绘制，圆角计入在内。
    const double perimeter = 2.0 * (88.0 - 24.0) * 2.0 + 2.0 * std::numbers::pi * 12.0;
    CHECK(image.area() == Catch::Approx(perimeter * 8.0 * 0.5).epsilon(0.05));
}

TEST_CASE("A border stays continuous when the four edges differ", "[golden][stroke]") {
    Fixture& g = fixture();
    if (!g.ready()) {
        return;
    }

    BorderStyle border;
    border.top.width = 10.0f;
    border.top.brush = SolidBrush{kRed};
    border.right.width = 20.0f;
    border.right.brush = SolidBrush{kGreen};
    border.bottom.width = 6.0f;
    border.bottom.brush = SolidBrush{kBlue};
    border.left.width = 14.0f;
    border.left.brush = SolidBrush{kYellow};

    ShapeItem bordered = item(box({16.0f, 16.0f, 96.0f, 96.0f}), Brush{});
    bordered.paint = ShapePaint::Border;
    bordered.border = border;

    SceneSnapshot scene;
    scene.items.push_back(bordered);
    const Image image = g.render(scene);
    dump(image, "border_edges");

    // 每条边占据片元时显示自己的颜色。
    CHECK(image.channel(64, 20, 0) > 180);  // 红：红通道高、绿通道低
    CHECK(image.channel(64, 20, 1) < 80);
    CHECK(image.channel(111, 64, 1) > 150); // 绿
    CHECK(image.channel(64, 111, 2) > 150); // 蓝
    CHECK(image.channel(20, 64, 0) > 180);  // 黄：红、绿通道都高
    CHECK(image.channel(20, 64, 1) > 150);
    CHECK(image.mask(64, 64) < 0.02);

    // 覆盖带等于外框减去内缩框：角上没有缝隙，也没有边被绘制两次。度量面积需要
    // 单一颜色，因此用相同宽度再以白色渲染一次。
    BorderStyle uniform = border;
    for (jewel::BorderEdge which : {jewel::BorderEdge::Top, jewel::BorderEdge::Right,
                                    jewel::BorderEdge::Bottom, jewel::BorderEdge::Left}) {
        uniform.edge(which).brush = SolidBrush{kWhite};
    }
    ShapeItem plain = item(box({16.0f, 16.0f, 96.0f, 96.0f}), Brush{});
    plain.paint = ShapePaint::Border;
    plain.border = uniform;

    SceneSnapshot plainScene;
    plainScene.items.push_back(plain);
    const Image measured = g.render(plainScene);

    const double outer = 96.0 * 96.0;
    const double inner = (96.0 - 14.0 - 20.0) * (96.0 - 10.0 - 6.0);
    CHECK(measured.area() == Catch::Approx(outer - inner).epsilon(0.01));
    // 各边宽度被正确采用：右边最厚，内部保持空白。
    CHECK(measured.coverage(100, 64) == Catch::Approx(1.0).margin(0.02));
    CHECK(measured.coverage(89, 64) < 0.02);
}

TEST_CASE("Translucent border edges blend once", "[golden][stroke]") {
    Fixture& g = fixture();
    if (!g.ready()) {
        return;
    }

    // 四条边使用同一画笔。任何重叠或接缝都会让角部混合两次，显示为 0.75 而非 0.5。
    BorderStyle border;
    for (jewel::BorderEdge which : {jewel::BorderEdge::Top, jewel::BorderEdge::Right,
                                    jewel::BorderEdge::Bottom, jewel::BorderEdge::Left}) {
        border.edge(which).width = 12.0f;
        border.edge(which).brush = SolidBrush{kWhite.withAlpha(0.5f)};
    }

    ShapeItem bordered = item(box({20.0f, 20.0f, 88.0f, 88.0f}, 10.0f), Brush{});
    bordered.paint = ShapePaint::Border;
    bordered.border = border;

    SceneSnapshot scene;
    scene.items.push_back(bordered);
    const Image image = g.render(scene);
    dump(image, "border_translucent");

    // 直边加上四个斜接角。角部是圆角，因此采样点取在覆盖带内沿对角线处。
    checkChannel(image.channel(64, 20, 0), 0.5f, 2);
    checkChannel(image.channel(28, 28, 0), 0.5f, 2);
    checkChannel(image.channel(102, 28, 0), 0.5f, 2);
    checkChannel(image.channel(102, 102, 0), 0.5f, 2);
    checkChannel(image.channel(28, 102, 0), 0.5f, 2);
    // 内部保持空白。
    CHECK(image.coverage(64, 64) < 0.02);
}

TEST_CASE("A filled border applies its outer antialias coverage once", "[golden][stroke]") {
    Fixture& g = fixture();
    if (!g.ready()) {
        return;
    }

    // 左边界落在像素中间：边框与填充若分两次绘制，半覆盖像素会先叠白色填充，
    // 再叠红色边框，绿色通道被抬成 0.25（发白）；合并后这里应只显示半边红色。
    const Color pureRed{1.0f, 0.0f, 0.0f, 1.0f};
    BorderStyle border;
    for (jewel::BorderEdge which : {jewel::BorderEdge::Top, jewel::BorderEdge::Right,
                                    jewel::BorderEdge::Bottom, jewel::BorderEdge::Left}) {
        border.edge(which).width = 8.0f;
        border.edge(which).brush = SolidBrush{pureRed};
    }

    ShapeItem bordered = item(box({20.5f, 20.5f, 68.0f, 68.0f}, 12.0f), SolidBrush{kWhite});
    bordered.paint = ShapePaint::Border;
    bordered.border = border;

    SceneSnapshot scene;
    scene.items.push_back(bordered);
    const Image image = g.render(scene);
    dump(image, "border_fill_antialias");

    checkChannel(image.channel(20, 64, 0), 0.5f, 2);
    CHECK(image.channel(20, 64, 1) <= 2);
    CHECK(image.channel(20, 64, 2) <= 2);
    // 边框带内部保持红色，内框内部保持填充白色。
    checkChannel(image.channel(24, 64, 0), 1.0f, 2);
    CHECK(image.channel(24, 64, 1) <= 2);
    checkChannel(image.channel(64, 64, 0), 1.0f, 2);
    checkChannel(image.channel(64, 64, 1), 1.0f, 2);
    checkChannel(image.channel(64, 64, 2), 1.0f, 2);
}

TEST_CASE("A non-scaling stroke keeps its DIP width under scale", "[golden][stroke]") {
    Fixture& g = fixture();
    if (!g.ready()) {
        return;
    }

    // 40x40 的盒子放大一倍：轮廓落在 40..120，覆盖带沿中间一行度量。
    const Transform2D doubled =
        Transform2D::scale(2.0f, 2.0f).then(Transform2D::translation({20.0f, 0.0f}));

    ShapeItem scaled = strokeItem(box({20.0f, 20.0f, 40.0f, 40.0f}), kWhite, 4.0f, doubled);
    scaled.stroke.scaling = StrokeScaling::ScaleWithShape;

    ShapeItem fixed = scaled;
    fixed.stroke.scaling = StrokeScaling::NonScaling;

    SceneSnapshot scene;
    scene.items.push_back(scaled);
    const Image scaledImage = g.render(scene);
    dump(scaledImage, "stroke_scaled");

    SceneSnapshot tilted;
    tilted.items.push_back(fixed);
    const Image fixedImage = g.render(tilted);
    dump(fixedImage, "stroke_non_scaling");

    // `ScaleWithShape` 使宽度随形状放大一倍，`NonScaling` 保持 4 DIP。
    CHECK(coveredAlongRow(scaledImage, 44) == Catch::Approx(8.0).margin(1.5));
    CHECK(coveredAlongRow(fixedImage, 44) == Catch::Approx(4.0).margin(1.5));
}
