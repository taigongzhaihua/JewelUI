include_guard(GLOBAL)

# HarfBuzz built from the vendored sources through its unity translation unit.
#
# `src/harfbuzz.cc` includes every shaping source; each one is compiled out by the
# HB_NO_* defines below, so trimming is a compile-time switch instead of a file
# list that could drift. The FreeType integration (hb-ft) stays in because text
# shaping works on an FT_Face, and FreeType is vendored anyway.

set(JEWEL_HARFBUZZ_DIR "${JEWEL_THIRD_PARTY_DIR}/harfbuzz")

add_library(jewel_harfbuzz STATIC "${JEWEL_HARFBUZZ_DIR}/src/harfbuzz.cc")

target_include_directories(jewel_harfbuzz PRIVATE
    "${JEWEL_HARFBUZZ_DIR}/src"
    # hb-ft.h includes <ft2build.h> unconditionally.
    "${JEWEL_FREETYPE_DIR}/include")

target_compile_definitions(jewel_harfbuzz PRIVATE
    _CRT_SECURE_NO_WARNINGS
    # hb-ft.cc is compiled only when HAVE_FREETYPE is defined; shaping operates on
    # an FT_Face from S2.2 onwards.
    HAVE_FREETYPE
    # AAT shaping is Apple-only and unnecessary: OpenType covers the platforms we
    # ship on. Graphite, Uniscribe, DirectWrite and GDI shapers stay out too.
    HB_NO_AAT
    HB_NO_GRAPHITE2
    HB_NO_UNISCRIBE
    HB_NO_DIRECTWRITE
    HB_NO_GDI
    HB_NO_CORETEXT
    # Deterministic behaviour for a UI framework: no environment overrides and no
    # atexit hooks.
    HB_NO_GETENV
    HB_NO_ATEXIT
    # GLib/GObject/ICU are opt-in upstream and never configured here.
)

jewel_mark_third_party(jewel_harfbuzz)

# HarfBuzz ships the generated hb-version.h; keep the build honest about it.
set(JEWEL_HARFBUZZ_VERSION_HEADER "${JEWEL_HARFBUZZ_DIR}/src/hb-version.h")
if(NOT EXISTS "${JEWEL_HARFBUZZ_VERSION_HEADER}")
    message(FATAL_ERROR
        "third_party/harfbuzz/src/hb-version.h is missing; the vendored HarfBuzz "
        "release tarball ships it pre-generated and the build does not regenerate it.")
endif()
