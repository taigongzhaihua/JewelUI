include_guard(GLOBAL)

# 从随仓库提供的源码构建 HarfBuzz，使用它的 unity 翻译单元。
#
# `src/harfbuzz.cc` 包含全部排版源文件，各文件由下面的 `HB_NO_*` 宏编译掉，
# 因此裁剪是编译期开关，而不是一份容易漂移的文件清单。FreeType 集成（`hb-ft`）
# 保留：排版作用在 `FT_Face` 上，而 FreeType 本身也是随仓库构建的。

set(JEWEL_HARFBUZZ_DIR "${JEWEL_THIRD_PARTY_DIR}/harfbuzz")

add_library(jewel_harfbuzz STATIC "${JEWEL_HARFBUZZ_DIR}/src/harfbuzz.cc")

target_include_directories(jewel_harfbuzz PRIVATE
    "${JEWEL_HARFBUZZ_DIR}/src"
    # `hb-ft.h` 会无条件包含 `ft2build.h`。
    "${JEWEL_FREETYPE_DIR}/include")

target_compile_definitions(jewel_harfbuzz PRIVATE
    _CRT_SECURE_NO_WARNINGS
    # 只有定义 `HAVE_FREETYPE` 时才会编译 `hb-ft.cc`；从 S2.2 起排版作用在
    # `FT_Face` 上。
    HAVE_FREETYPE
    # AAT 排版只适用于 Apple 平台且并无必要：OpenType 已覆盖发布平台。
    # Graphite、Uniscribe、DirectWrite 与 GDI 排版器同样排除在外。
    HB_NO_AAT
    HB_NO_GRAPHITE2
    HB_NO_UNISCRIBE
    HB_NO_DIRECTWRITE
    HB_NO_GDI
    HB_NO_CORETEXT
    # UI 框架需要确定的行为：不读取环境变量覆盖，也不注册 `atexit` 钩子。
    HB_NO_GETENV
    HB_NO_ATEXIT
    # GLib/GObject/ICU 在上游是可选依赖，这里从不配置它们。
)

jewel_mark_third_party(jewel_harfbuzz)

# HarfBuzz 随源码发布生成的 `hb-version.h`，构建时校验它存在，避免版本信息失真。
set(JEWEL_HARFBUZZ_VERSION_HEADER "${JEWEL_HARFBUZZ_DIR}/src/hb-version.h")
if(NOT EXISTS "${JEWEL_HARFBUZZ_VERSION_HEADER}")
    message(FATAL_ERROR
        "third_party/harfbuzz/src/hb-version.h is missing; the vendored HarfBuzz "
        "release tarball ships it pre-generated and the build does not regenerate it.")
endif()
