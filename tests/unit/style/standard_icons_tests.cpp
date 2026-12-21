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

void checkIcon(const SvgDocument& icon) {
    REQUIRE_FALSE(icon.isEmpty());
    const std::vector<SvgShape> shapes =
        icon.toShapes(SvgPalette{.currentColor = jewel::Color::fromArgb(0xFF6750A4)});
    REQUIRE_FALSE(shapes.empty());
    for (const SvgShape& shape : shapes) {
        CHECK_FALSE((shape.fill.isNone() && shape.stroke.isEmpty()));
        if (!shape.stroke.isEmpty()) {
            CHECK(shape.stroke.width == Catch::Approx(2.0f));
        }
        const Rect bounds = shape.shape.bounds();
        CHECK(bounds.x >= -0.01f);
        CHECK(bounds.y >= -0.01f);
        CHECK(bounds.right() <= 24.01f);
        CHECK(bounds.bottom() <= 24.01f);
    }
}

} // namespace

TEST_CASE("Every built-in standard icon parses inside the 24-unit viewBox", "[icons]") {
#define JEWEL_STANDARD_ICON(Name) checkIcon(standardIcon<StandardIcon::Name>());
#include "standard_icon_catalog.inc"
#undef JEWEL_STANDARD_ICON
}

TEST_CASE("An unknown standard icon value returns an empty document", "[icons]") {
    CHECK(standardIcon<static_cast<StandardIcon>(kStandardIconCount)>().isEmpty());
}
