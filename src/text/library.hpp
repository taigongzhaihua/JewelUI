#pragma once

// Internal entry point to the vendored text stack. FreeType and HarfBuzz types
// never leave this module: the public headers only describe fonts and text, and
// tests/header_hygiene fails the build if one of them leaks.

#include <string>
#include <string_view>

namespace jewel::detail {

/// Versions reported by the linked libraries, for diagnostics and tests.
struct TextLibraryVersions {
    std::string freetype;
    std::string harfbuzz;
};

/// Versions of the linked FreeType/HarfBuzz. FreeType is initialised on first
/// use, once per process.
TextLibraryVersions textLibraryVersions();

/// The shared FreeType library handle (FT_Library), or nullptr when
/// initialisation failed. Returned as void* so callers without FreeType headers
/// can still check readiness; the font layer casts it.
void* freeTypeLibraryHandle();

/// True when FreeType registered a module with this name. The trimmed build only
/// registers the drivers and renderers listed in jewel/ftmodule.h.
bool hasFreeTypeModule(std::string_view name);

/// Shapers HarfBuzz was compiled with. The trimmed build contains only "ot": no
/// AAT, Graphite, Uniscribe, DirectWrite or CoreText shaper.
bool hasHarfBuzzShaper(std::string_view name);

/// True when HarfBuzz was built against FreeType, i.e. hb-ft is available for
/// driving shaping from an FT_Face. Without it HarfBuzz silently falls back to
/// the built-in OpenType font funcs and kerning/metrics diverge.
bool hasHarfBuzzFreeTypeSupport();

} // namespace jewel::detail
