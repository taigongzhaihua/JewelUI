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
    // 版本由 third_party/*/VERSION.jewel 固定；不一致说明 vendored 树与
    // 记录的来源信息已经脱节。
    CHECK(versions.freetype == "2.13.3");
    CHECK(versions.harfbuzz == "8.5.0");
    CHECK(freeTypeLibraryHandle() != nullptr);
}

TEST_CASE("FreeType only registers the modules JewelUI builds", "[text][thirdparty]") {
    // third_party/freetype/jewel/ftmodule.h 中列出的驱动与支持模块。
    CHECK(hasFreeTypeModule("truetype"));
    CHECK(hasFreeTypeModule("cff"));
    CHECK(hasFreeTypeModule("sfnt"));
    CHECK(hasFreeTypeModule("autofitter"));
    CHECK(hasFreeTypeModule("psnames"));
    CHECK(hasFreeTypeModule("psaux"));
    CHECK(hasFreeTypeModule("pshinter"));

    // 光栅化器：灰度覆盖率与有符号距离场。
    CHECK(hasFreeTypeModule("smooth"));
    CHECK(hasFreeTypeModule("sdf"));
    CHECK(hasFreeTypeModule("bsdf"));

    // 裁剪后的构建去掉了下列模块。OpenType 内嵌 SVG 不算独立模块：
    // 它的解析器位于 sfnt.c 中，仍然参与编译。
    for (const char* trimmed : {"type1", "cid", "pfr", "t42", "winfonts", "pcf", "bdf", "bzip2",
                                "raster"}) {
        INFO("module should not be compiled in: " << trimmed);
        CHECK_FALSE(hasFreeTypeModule(trimmed));
    }
}

TEST_CASE("HarfBuzz drives shaping from FreeType", "[text][thirdparty]") {
    // 仅在定义了 HAVE_FREETYPE 时才编入 hb-ft，cmake/HarfBuzz.cmake 正是如此。
    // 本次构建中 FreeType 与 HarfBuzz 共用一份字体栈，因此该桥接必须存在。
    CHECK(hasHarfBuzzFreeTypeSupport());
}

TEST_CASE("HarfBuzz only registers the OpenType shaper", "[text][thirdparty]") {
    CHECK(hasHarfBuzzShaper("ot"));
    // AAT、Graphite 与各平台塑形器都被裁掉。
    CHECK_FALSE(hasHarfBuzzShaper("coretext"));
    CHECK_FALSE(hasHarfBuzzShaper("graphite2"));
    CHECK_FALSE(hasHarfBuzzShaper("uniscribe"));
    CHECK_FALSE(hasHarfBuzzShaper("directwrite"));
}
