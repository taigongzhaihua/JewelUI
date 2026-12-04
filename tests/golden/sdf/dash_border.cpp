// 四边独立边框的虚线黄金图像检查（设计 02 §3.4，S5.2）。
//
// 每条边沿自己的方向起算弧长（上 +x、右 +y、下 -x、左 -y），因此四条边的相位互不
// 影响；参照值都是解析量：覆盖带面积等于外框减内框，再按各边的实线比例折算。

#include <catch_amalgamated.hpp>

#include <jewel/graphics/border_style.hpp>
#include <jewel/graphics/dash_style.hpp>

#include "support/golden_fixture.hpp"

namespace {

using namespace jewel::golden;

using jewel::BorderEdge;
using jewel::BorderStyle;
using jewel::Color;
using jewel::EdgeStroke;
using jewel::Rect;
using jewel::SolidBrush;

const Color kWhite = Color::fromHex(0xFFFFFF);

// 四边各自宽度的白色边框，顺序为上、右、下、左；`shape` 决定外轮廓。
ShapeItem borderedItem(Shape shape, std::initializer_list<float> widths,
                       Color color = kWhite) {
    BorderStyle border;
    std::size_t index = 0;
    for (BorderEdge which : {BorderEdge::Top, BorderEdge::Right, BorderEdge::Bottom,
                             BorderEdge::Left}) {
        EdgeStroke& edge = border.edge(which);
        edge.width = index < widths.size() ? widths.begin()[index] : 0.0f;
        edge.brush = SolidBrush{color};
        ++index;
    }
    ShapeItem shapeItem = item(std::move(shape), Brush{});
    shapeItem.paint = ShapePaint::Border;
    shapeItem.border = border;
    return shapeItem;
}

// 单条边的虚线模式；其余保持实线。
void dashEdge(ShapeItem& shapeItem, BorderEdge which, std::initializer_list<float> pattern,
              float offset = 0.0f) {
    EdgeStroke& edge = shapeItem.border.edge(which);
    edge.dash.pattern = pattern;
    edge.dash.offset = offset;
}

} // namespace

TEST_CASE("Each dashed border edge follows its own pattern", "[golden][sdf]") {
    Fixture& g = fixture();
    if (!g.ready()) {
        return;
    }

    // 只有上、下两条 10 DIP 的边，因此上边独占整条覆盖带、没有别的边来分角；
    // 上边带 16/16 的虚线，下边保持实线。
    ShapeItem shapeItem =
        borderedItem(box({20.0f, 20.0f, 88.0f, 88.0f}), {10.0f, 0.0f, 10.0f, 0.0f});
    dashEdge(shapeItem, BorderEdge::Top, {16.0f, 16.0f});

    SceneSnapshot scene;
    scene.items.push_back(shapeItem);
    const Image image = g.render(scene);
    dump(image, "border_dash_top");

    // 上边沿 +x 起算：弧长 5、22、38、54、70、86 交替落在实线与空白上。
    CHECK(image.coverage(25, 25) == Catch::Approx(1.0).margin(0.03));
    CHECK(image.coverage(42, 25) < 0.03);
    CHECK(image.coverage(58, 25) == Catch::Approx(1.0).margin(0.03));
    CHECK(image.coverage(74, 25) < 0.03);
    CHECK(image.coverage(90, 25) == Catch::Approx(1.0).margin(0.03));
    CHECK(image.coverage(106, 25) < 0.03);

    // 下边保持实线，内部空出来。
    CHECK(image.coverage(25, 103) == Catch::Approx(1.0).margin(0.03));
    CHECK(image.coverage(106, 103) == Catch::Approx(1.0).margin(0.03));
    CHECK(image.coverage(64, 64) < 0.02);

    // 两条边各 88x10，上边被挖掉 40 DIP 的空白。
    CHECK(image.area() == Catch::Approx(2.0 * 88.0 * 10.0 - 40.0 * 10.0).epsilon(0.01));
}

TEST_CASE("A border dash offset only moves the pattern", "[golden][sdf]") {
    Fixture& g = fixture();
    if (!g.ready()) {
        return;
    }

    // 与上一例相同，但相位整体平移半个周期：虚实互换，覆盖带位置不变。
    ShapeItem shapeItem =
        borderedItem(box({20.0f, 20.0f, 88.0f, 88.0f}), {10.0f, 0.0f, 10.0f, 0.0f});
    dashEdge(shapeItem, BorderEdge::Top, {16.0f, 16.0f}, 16.0f);

    SceneSnapshot scene;
    scene.items.push_back(shapeItem);
    const Image image = g.render(scene);
    dump(image, "border_dash_offset");

    CHECK(image.coverage(25, 25) < 0.03);
    CHECK(image.coverage(42, 25) == Catch::Approx(1.0).margin(0.03));
    CHECK(image.coverage(58, 25) < 0.03);
    CHECK(image.coverage(74, 25) == Catch::Approx(1.0).margin(0.03));
    // 平移只改相位：上边的实线总长变成 40 DIP，面积因此仍可解析预测。
    CHECK(image.area() == Catch::Approx(2.0 * 88.0 * 10.0 - 48.0 * 10.0).epsilon(0.01));
    // 下边不受影响。
    CHECK(image.coverage(25, 103) == Catch::Approx(1.0).margin(0.03));
}

TEST_CASE("A dashed border stays seamless with asymmetric insets", "[golden][sdf]") {
    Fixture& g = fixture();
    if (!g.ready()) {
        return;
    }

    // 非对称内缩（上 8、右 16、下 4、左 12）加半径 8，四边都带 12/8 的虚线。
    // 半透明画笔让任何重复混合或角部接缝显形为 0.75 而不是 0.5。
    BorderStyle border;
    const float widths[4] = {8.0f, 16.0f, 4.0f, 12.0f};
    for (BorderEdge which : {BorderEdge::Top, BorderEdge::Right, BorderEdge::Bottom,
                             BorderEdge::Left}) {
        EdgeStroke& edge = border.edge(which);
        edge.width = widths[static_cast<std::size_t>(which)];
        edge.brush = SolidBrush{kWhite.withAlpha(0.5f)};
        edge.dash.pattern = {12.0f, 8.0f};
    }

    ShapeItem shapeItem = item(box({20.0f, 20.0f, 88.0f, 88.0f}, 8.0f), Brush{});
    shapeItem.paint = ShapePaint::Border;
    shapeItem.border = border;

    SceneSnapshot scene;
    scene.items.push_back(shapeItem);
    const Image image = g.render(scene);
    dump(image, "border_dash_seamless");

    // 每条边沿自己的方向起算：弧长 10 在实线内、弧长 16 落在空白里。
    CHECK(image.coverage(30, 24) == Catch::Approx(0.5).margin(0.03));
    CHECK(image.coverage(36, 24) < 0.03);
    CHECK(image.coverage(100, 30) == Catch::Approx(0.5).margin(0.03));
    CHECK(image.coverage(100, 36) < 0.03);
    // 下边从右往左起算，左边从下往上起算；采样点都取在各自边的直段内。
    CHECK(image.coverage(84, 106) == Catch::Approx(0.5).margin(0.03));
    CHECK(image.coverage(72, 106) < 0.03);
    CHECK(image.coverage(26, 98) == Catch::Approx(0.5).margin(0.03));
    CHECK(image.coverage(26, 92) < 0.03);

    // 内部保持空白，也没有哪一处被混合两次。
    CHECK(image.coverage(64, 64) < 0.02);
    double brightest = 0.0;
    for (std::uint32_t y = 0; y < image.height; ++y) {
        for (std::uint32_t x = 0; x < image.width; ++x) {
            brightest = std::max(brightest,
                                 image.mask(static_cast<int>(x), static_cast<int>(y)));
        }
    }
    CHECK(brightest == Catch::Approx(0.5).margin(0.03));
}
