# Third-party notices

JewelUI vendors the sources below so that a checkout builds without network
access and every shipped binary has a recorded, fixed dependency version. Each
directory carries a `VERSION.jewel` with the upstream tag, license, archive and
a hash of the vendored tree.

| Library | Version | License | Vendored path | Built as |
| --- | --- | --- | --- | --- |
| Catch2 | 3.7.1 | BSL-1.0 | `third_party/catch2` | `jewel_catch2` (tests only) |
| Vulkan-Headers | 1.4.321 | Apache-2.0 | `third_party/vulkan-headers` | `jewel_vulkan_headers` (headers only) |
| FreeType | 2.13.3 | FTL or GPL-2.0-only | `third_party/freetype` | `jewel_freetype` (static) |
| HarfBuzz | 8.5.0 | MIT | `third_party/harfbuzz` | `jewel_harfbuzz` (static) |

## Build rules

- Vendored targets never link the framework warning baseline or language
  requirements, and never publish their include directories. FreeType and
  HarfBuzz headers are visible only to `src/text`.
- No vendored library may acquire an external dependency: FreeType is built
  without bzip2, libpng, brotli or a harfbuzz autofit integration and uses its own
  bundled zlib subset for WOFF containers (`src/gzip`), and HarfBuzz is built
  without GLib, GObject, ICU, Graphite or AAT, shapers for Uniscribe, DirectWrite,
  GDI and CoreText.
- HarfBuzz keeps its FreeType bridge (`HAVE_FREETYPE`, `hb-ft`): shaping runs on
  an `FT_Face`, so the two libraries must agree on the font stack.
- Trimming is declarative: FreeType registers modules from
  `third_party/freetype/jewel/ftmodule.h`, HarfBuzz compiles features out through
  `HB_NO_*` defines in `cmake/HarfBuzz.cmake`. Both are checked at run time by
  `tests/unit/text/library_tests.cpp`.

## License texts

- Catch2: `third_party/catch2/LICENSE.txt`
- Vulkan-Headers: `third_party/vulkan-headers/LICENSE.md`
- FreeType: `third_party/freetype/LICENSE.TXT` (FTL) and
  `third_party/freetype/docs/GPLv2.TXT`
- HarfBuzz: `third_party/harfbuzz/COPYING`

Binaries built from this repository must reproduce these notices. FreeType is
used under the FreeType License; the GPL option is recorded for completeness.
