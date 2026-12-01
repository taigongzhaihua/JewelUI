include_guard(GLOBAL)

# FreeType built from the vendored sources.
#
# Only the modules listed in third_party/freetype/jewel/ftmodule.h are compiled;
# the same list is what the library registers at run time, so nothing can drift.
# The include directories stay PRIVATE: no JewelUI consumer ever sees an FT type,
# and tests/header_hygiene fails the build if a public header mentions one.

set(JEWEL_FREETYPE_DIR "${JEWEL_THIRD_PARTY_DIR}/freetype")
set(JEWEL_FREETYPE_SOURCES
    # Core: object model, streams, memory, outlines, plus the module registry and
    # the default system interface.
    "${JEWEL_FREETYPE_DIR}/src/base/ftbase.c"
    "${JEWEL_FREETYPE_DIR}/src/base/ftinit.c"
    "${JEWEL_FREETYPE_DIR}/src/base/ftsystem.c"
    "${JEWEL_FREETYPE_DIR}/src/base/ftdebug.c"
    # Optional core extensions: bounding boxes, bitmaps, glyph slots, variations,
    # stroker, synthetic bold/oblique, Type 1/CFF tables, fsType/gasp queries.
    "${JEWEL_FREETYPE_DIR}/src/base/ftbbox.c"
    "${JEWEL_FREETYPE_DIR}/src/base/ftbitmap.c"
    "${JEWEL_FREETYPE_DIR}/src/base/ftglyph.c"
    "${JEWEL_FREETYPE_DIR}/src/base/ftmm.c"
    "${JEWEL_FREETYPE_DIR}/src/base/ftstroke.c"
    "${JEWEL_FREETYPE_DIR}/src/base/ftsynth.c"
    "${JEWEL_FREETYPE_DIR}/src/base/fttype1.c"
    "${JEWEL_FREETYPE_DIR}/src/base/ftfstype.c"
    "${JEWEL_FREETYPE_DIR}/src/base/ftgasp.c"
    # Drivers and support modules.
    "${JEWEL_FREETYPE_DIR}/src/truetype/truetype.c"
    "${JEWEL_FREETYPE_DIR}/src/cff/cff.c"
    "${JEWEL_FREETYPE_DIR}/src/sfnt/sfnt.c"
    "${JEWEL_FREETYPE_DIR}/src/psaux/psaux.c"
    "${JEWEL_FREETYPE_DIR}/src/pshinter/pshinter.c"
    "${JEWEL_FREETYPE_DIR}/src/psnames/psnames.c"
    "${JEWEL_FREETYPE_DIR}/src/autofit/autofit.c"
    # WOFF containers are deflate streams; the SFNT module always links against
    # this entry point. `src/gzip` is FreeType's bundled zlib subset and pulls its
    # own sources in, so no external zlib is involved.
    "${JEWEL_FREETYPE_DIR}/src/gzip/ftgzip.c"
    # Rasterisers: anti-aliased grayscale and signed distance fields.
    "${JEWEL_FREETYPE_DIR}/src/smooth/smooth.c"
    "${JEWEL_FREETYPE_DIR}/src/sdf/sdf.c")

add_library(jewel_freetype STATIC ${JEWEL_FREETYPE_SOURCES})

target_include_directories(jewel_freetype PRIVATE
    "${JEWEL_FREETYPE_DIR}/include"
    "${JEWEL_FREETYPE_DIR}")   # resolves <jewel/ftmodule.h>

target_compile_definitions(jewel_freetype PRIVATE
    FT2_BUILD_LIBRARY
    "FT_CONFIG_MODULES_H=<jewel/ftmodule.h>"
    # FreeType uses fopen/malloc through its own port layer; the CRT deprecation
    # warnings do not apply to vendored code.
    _CRT_SECURE_NO_WARNINGS)

# No zlib, bzip2, libpng, brotli or harfbuzz integration: the stock ftoption.h
# leaves all of them off, so no external dependency can creep into the build.
jewel_mark_third_party(jewel_freetype)
