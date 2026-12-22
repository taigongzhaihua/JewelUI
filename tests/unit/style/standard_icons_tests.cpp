#include <jewel/graphics/path.hpp>
#include <jewel/graphics/svg_document.hpp>
#include <jewel/style/standard_icons.hpp>

#include <catch_amalgamated.hpp>

#include <vector>

namespace {

using jewel::Rect;
using jewel::SvgDocument;
using jewel::SvgPalette;
using jewel::SvgShape;
using jewel::style::kStandardIconCount;
using jewel::style::StandardIcon;
using jewel::style::standardIcon;

void checkIcon(const char* name, const SvgDocument& icon) {
    INFO(name);
    REQUIRE_FALSE(icon.isEmpty());
    const std::vector<SvgShape> shapes =
        icon.toShapes(SvgPalette{.currentColor = jewel::Color::fromArgb(0xFF6750A4)});
    REQUIRE_FALSE(shapes.empty());
    for (std::size_t shapeIndex = 0; shapeIndex < shapes.size(); ++shapeIndex) {
        const SvgShape& shape = shapes[shapeIndex];
        INFO(name << " shape " << shapeIndex);
        CHECK_FALSE((shape.fill.isNone() && shape.stroke.isEmpty()));
        if (!shape.stroke.isEmpty()) {
            CHECK(shape.stroke.width == Catch::Approx(2.0f));
        }
        const Rect bounds = shape.shape.bounds();
        CHECK(bounds.x >= -0.01f);
        CHECK(bounds.y >= -0.01f);
        CHECK(bounds.right() <= 24.01f);
        CHECK(bounds.bottom() <= 24.01f);
        if (!shape.stroke.isEmpty()) {
            const Rect ink = shape.shape.toPath().stroked(shape.stroke).bounds();
            CHECK(ink.x >= -0.01f);
            CHECK(ink.y >= -0.01f);
            CHECK(ink.right() <= 24.01f);
            CHECK(ink.bottom() <= 24.01f);
        }
    }
}

} // namespace

TEST_CASE("Every built-in standard icon parses inside the 24-unit viewBox", "[icons]") {
#define JEWEL_STANDARD_ICON(Name) checkIcon(#Name, standardIcon<StandardIcon::Name>());
#include "standard_icon_catalog.inc"
#undef JEWEL_STANDARD_ICON
}

TEST_CASE("An unknown standard icon value returns an empty document", "[icons]") {
    CHECK(standardIcon<static_cast<StandardIcon>(kStandardIconCount)>().isEmpty());
}
