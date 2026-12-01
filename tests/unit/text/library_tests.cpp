#include <catch_amalgamated.hpp>

#include "text/library.hpp"

#include <string>

using jewel::detail::freeTypeLibraryHandle;
using jewel::detail::hasFreeTypeModule;
using jewel::detail::hasHarfBuzzFreeTypeSupport;
using jewel::detail::hasHarfBuzzShaper;
using jewel::detail::textLibraryVersions;

TEST_CASE("The vendored text stack links and reports its versions", "[text][thirdparty]") {
    const jewel::detail::TextLibraryVersions versions = textLibraryVersions();
    // Pinned by third_party/*/VERSION.jewel; a mismatch means the vendored tree
    // and the recorded provenance drifted apart.
    CHECK(versions.freetype == "2.13.3");
    CHECK(versions.harfbuzz == "8.5.0");
    CHECK(freeTypeLibraryHandle() != nullptr);
}

TEST_CASE("FreeType only registers the modules JewelUI builds", "[text][thirdparty]") {
    // Drivers and support modules listed in third_party/freetype/jewel/ftmodule.h.
    CHECK(hasFreeTypeModule("truetype"));
    CHECK(hasFreeTypeModule("cff"));
    CHECK(hasFreeTypeModule("sfnt"));
    CHECK(hasFreeTypeModule("autofitter"));
    CHECK(hasFreeTypeModule("psnames"));
    CHECK(hasFreeTypeModule("psaux"));
    CHECK(hasFreeTypeModule("pshinter"));

    // Rasterisers: grayscale coverage and signed distance fields.
    CHECK(hasFreeTypeModule("smooth"));
    CHECK(hasFreeTypeModule("sdf"));
    CHECK(hasFreeTypeModule("bsdf"));

    // Modules that the trimmed build leaves out. SVG-in-OpenType is not a
    // module: its parser lives in sfnt.c and stays compiled.
    for (const char* trimmed : {"type1", "cid", "pfr", "t42", "winfonts", "pcf", "bdf", "bzip2",
                                "raster"}) {
        INFO("module should not be compiled in: " << trimmed);
        CHECK_FALSE(hasFreeTypeModule(trimmed));
    }
}

TEST_CASE("HarfBuzz drives shaping from FreeType", "[text][thirdparty]") {
    // hb-ft is only compiled in when HAVE_FREETYPE is defined, which
    // cmake/HarfBuzz.cmake does. FreeType and HarfBuzz in this build share one
    // internal copy of the font stack, so the bridge must be present.
    CHECK(hasHarfBuzzFreeTypeSupport());
}

TEST_CASE("HarfBuzz only registers the OpenType shaper", "[text][thirdparty]") {
    CHECK(hasHarfBuzzShaper("ot"));
    // AAT, Graphite and the platform shapers are compiled out.
    CHECK_FALSE(hasHarfBuzzShaper("coretext"));
    CHECK_FALSE(hasHarfBuzzShaper("graphite2"));
    CHECK_FALSE(hasHarfBuzzShaper("uniscribe"));
    CHECK_FALSE(hasHarfBuzzShaper("directwrite"));
}
