include_guard(GLOBAL)

# 从随仓库提供的源码构建 FreeType。
#
# 只编译 `third_party/freetype/jewel/ftmodule.h` 列出的模块，该列表同时决定
# 运行期注册的模块，因此编译产物与注册表不会漂移。头文件目录保持 `PRIVATE`：
# JewelUI 的使用方看不到任何 FT 类型，公开头文件一旦提到它，
# `tests/header_hygiene` 会让构建失败。

set(JEWEL_FREETYPE_DIR "${JEWEL_THIRD_PARTY_DIR}/freetype")
set(JEWEL_FREETYPE_SOURCES
    # 核心：对象模型、流、内存与轮廓，外加模块注册表和默认系统接口。
    "${JEWEL_FREETYPE_DIR}/src/base/ftbase.c"
    "${JEWEL_FREETYPE_DIR}/src/base/ftinit.c"
    "${JEWEL_FREETYPE_DIR}/src/base/ftsystem.c"
    "${JEWEL_FREETYPE_DIR}/src/base/ftdebug.c"
    # 可选核心扩展：包围盒、位图、字形槽、可变字体、描边器、合成粗体/斜体、
    # Type 1/CFF 表以及 fsType/gasp 查询。
    "${JEWEL_FREETYPE_DIR}/src/base/ftbbox.c"
    "${JEWEL_FREETYPE_DIR}/src/base/ftbitmap.c"
    "${JEWEL_FREETYPE_DIR}/src/base/ftglyph.c"
    "${JEWEL_FREETYPE_DIR}/src/base/ftmm.c"
    "${JEWEL_FREETYPE_DIR}/src/base/ftstroke.c"
    "${JEWEL_FREETYPE_DIR}/src/base/ftsynth.c"
    "${JEWEL_FREETYPE_DIR}/src/base/fttype1.c"
    "${JEWEL_FREETYPE_DIR}/src/base/ftfstype.c"
    "${JEWEL_FREETYPE_DIR}/src/base/ftgasp.c"
    # 字体驱动与支撑模块。
    "${JEWEL_FREETYPE_DIR}/src/truetype/truetype.c"
    "${JEWEL_FREETYPE_DIR}/src/cff/cff.c"
    "${JEWEL_FREETYPE_DIR}/src/sfnt/sfnt.c"
    "${JEWEL_FREETYPE_DIR}/src/psaux/psaux.c"
    "${JEWEL_FREETYPE_DIR}/src/pshinter/pshinter.c"
    "${JEWEL_FREETYPE_DIR}/src/psnames/psnames.c"
    "${JEWEL_FREETYPE_DIR}/src/autofit/autofit.c"
    # WOFF 容器是 deflate 流，SFNT 模块始终链接这个入口。`src/gzip` 是 FreeType
    # 自带的 zlib 子集，会自行引入所需源文件，因此不涉及外部 zlib。
    "${JEWEL_FREETYPE_DIR}/src/gzip/ftgzip.c"
    # 光栅化器：抗锯齿灰度与有符号距离场。
    "${JEWEL_FREETYPE_DIR}/src/smooth/smooth.c"
    "${JEWEL_FREETYPE_DIR}/src/sdf/sdf.c")

add_library(jewel_freetype STATIC ${JEWEL_FREETYPE_SOURCES})

target_include_directories(jewel_freetype PRIVATE
    "${JEWEL_FREETYPE_DIR}/include"
    "${JEWEL_FREETYPE_DIR}")   # 解析 `jewel/ftmodule.h` 所需

target_compile_definitions(jewel_freetype PRIVATE
    FT2_BUILD_LIBRARY
    "FT_CONFIG_MODULES_H=<jewel/ftmodule.h>"
    # FreeType 通过自带的移植层调用 fopen/malloc，CRT 的弃用警告不适用于随仓库代码。
    _CRT_SECURE_NO_WARNINGS)

# 不集成 zlib、bzip2、libpng、brotli 或 harfbuzz：自带的 `ftoption.h` 已全部关闭，
# 外部依赖无法混入构建。
jewel_mark_third_party(jewel_freetype)
