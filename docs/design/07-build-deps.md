# 07 · 构建、依赖封装与质量保障

本分册定义 JewelUI 的工程边界：第三方依赖如何引入与隔离、如何编译出可裁剪的静态库、如何验证正确性与性能、以及 ABI/发布策略。

---

## 1. 公开头文件规则

### 1.1 允许的内容

公开头文件（`include/jewel/**`）只允许：

- C++20 标准库头文件；
- JewelUI 自身的公开头文件；
- 前向声明与不透明句柄（PIMPL）；
- `JEWEL_API`、版本宏、`static_assert`。

每个公开头文件包含语言级别断言（MSVC 在未加 `/Zc:__cplusplus` 时 `__cplusplus` 恒为 `199711L`，因此取其 `_MSVC_LANG`）：

```cpp
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif
```

禁止：

- `<vulkan/vulkan.h>`、`<ft2build.h>`、`<hb.h>`、`<windows.h>`、`<dwmapi.h>` 等第三方/平台头文件；
- 第三方类型出现在公开签名、成员、模板参数、异常规格中；
- 暴露 `std::unique_ptr<Impl>` 的完整类型（析构必须在 .cpp 中定义）；
- 宏污染（除 `JEWEL_*` 外不定义通用宏）。

编辑器配置：`.vscode/c_cpp_properties.json` 需要 `compilerPath` 指向实际使用的 `cl.exe`，IntelliSense 才能查到 MSVC 与 Windows SDK 的标准库路径（否则任何包含 `<cstdint>` 的头都会报 include 错误）；`includePath` 需覆盖 `include`、`src`（内部头以 `#include <platform/...>` 形式引用）、`third_party/catch2` 与 `third_party/vulkan-headers/include`。`compilerPath` 钉住具体工具集版本，升级 Visual Studio 后需同步更新。

### 1.2 强制检查

```text
tests/header_hygiene/
  ├─ include_all.cpp        # 逐个包含全部公开头文件
  └─ forbidden_includes.txt # 禁止出现的头文件/类型模式
```

CI 步骤：

1. 仅用 `-I include` 编译 `include_all.cpp`（不提供第三方 include 路径）。
2. 扫描公开头文件，命中 `vulkan|freetype|ft2build|hb\.h|windows\.h|dwmapi|win32` 等模式即失败。
3. 生成公开头文件依赖图，禁止指向 `src/` 或 `third_party/`。
4. 每个公开头文件单独编译（防止隐式依赖传递）。

### 1.3 ABI 边界

- 公开类使用 PIMPL；析构/拷贝/移动在 .cpp 中定义。
- 公开模板只依赖标准库与自身类型；不在模板参数中暴露内部类型。
- 异常类型公开且稳定（`jewel::LogicError`、`jewel::Error`）。
- 推荐静态链接；共享库模式仅保证同一编译器/STL/运行库版本（见第 10 节）。

---

## 2. 第三方依赖矩阵

| 依赖 | 用途 | 引入方式 | 可见范围 | 备注 |
| --- | --- | --- | --- | --- |
| Vulkan Headers | 渲染 API 声明 | 源码 vendoring | `src/render/vulkan`、`src/platform/win32/win32_surface.cpp` | 不链接 SDK |
| Vulkan Loader | 运行时加载 `vulkan-1.dll` | 内部加载器（volk 风格） | 内部 | 无硬链接依赖 |
| VMA | GPU 内存分配 | 源码 vendoring（可选） | `src/render/vulkan` | 或自研分配器 |
| FreeType | 字形光栅化 | 源码 vendoring | `src/text`、`src/detail` | 静态库，模块裁剪 |
| HarfBuzz | 文本整形 | 源码 vendoring | `src/text`、`src/detail` | 静态库，特性裁剪 |
| zlib | 字体/SVG 压缩（可选） | 源码 vendoring | 内部 | 若 FT 需要 gzip |
| DirectWrite | 系统字体枚举 | 系统库 | `src/platform/win32` | 仅枚举，不整形 |
| WIC | 图片解码（Windows） | 系统库 | `src/platform/win32` | PNG/JPEG 等 |
| DXC / glslang | 着色器编译 | 构建工具（固定版本） | 构建期 | SPIR-V 产物入库 |
| Catch2 | 单元测试 | 开发依赖（固定版本） | `tests/` | 不进入发布库 |
| stb_image_write | Golden 图输出 | 开发依赖 | `tests/` | 仅测试 |

原则：

- 运行时依赖越少越好；能用系统 API 的不引入新库。
- 所有第三方均静态链接；DLL 仅系统库与 `vulkan-1.dll`。
- 测试/构建工具不进入发布产物。

---

## 3. 源码引入与版本管理

```text
third_party/
├─ freetype/
│  ├─ src/...                # 固定版本源码快照
│  ├─ include/...
│  ├─ LICENSE
│  └─ VERSION.jewel          # 版本、来源 URL、哈希、更新日期
├─ harfbuzz/
│  ├─ src/...
│  ├─ LICENSE
│  └─ VERSION.jewel
├─ vulkan/
│  ├─ include/vulkan/...
│  └─ VERSION.jewel
└─ patches/                  # 仅在必要时，带说明与上游链接
```

规则：

- 固定版本快照（非浮动 submodule）；更新需单独 PR，附带测试结果。
- 修改上游源码必须以减少补丁为目标；补丁文件命名 `NNNN-description.patch`。
- 保留 LICENSE，发布产物附带第三方声明。
- 版本文件记录 SHA-256，CI 校验一致性。
- 禁止在公开头文件中包含 `third_party` 路径。

---

## 4. FreeType / HarfBuzz 构建

### 4.1 目标

- Release 静态库；无异常、无 RTTI 依赖（按库默认配置）。
- 仅编译所需模块；未使用函数在最终链接时被裁剪。
- 与 JewelUI 使用相同的运行库配置与 LTO 设置。

### 4.2 FreeType 配置

```c
// ftmodule.h（自定义，仅保留所需模块）
FT_USE_MODULE( FT_Module_Class, autofit_module_class )
FT_USE_MODULE( FT_Driver_ClassRec, tt_driver_class )
FT_USE_MODULE( FT_Driver_ClassRec, cff_driver_class )
FT_USE_MODULE( FT_Module_Class, sfnt_module_class )
FT_USE_MODULE( FT_Renderer_Class, ft_smooth_renderer_class )
```

编译选项：

```cmake
target_compile_definitions(jewel_freetype PRIVATE
    FT2_BUILD_LIBRARY
    FT_CONFIG_OPTION_USE_ZLIB=0          # 除非需要 gzip 字体
    FT_CONFIG_OPTION_USE_BZIP2=0
    FT_CONFIG_OPTION_USE_PNG=0
    FT_CONFIG_OPTION_USE_HARFBUZZ=0
    FT_CONFIG_OPTION_SYSTEM_ZLIB=0
    FT_DEBUG_LEVEL_ERROR=0
    FT_DEBUG_LEVEL_TRACE=0
)
```

- 关闭 Type1/CID/PCF/BDF/WinFNT 等未使用驱动。
- 若需要 COLR/CPAL 与可变字体，保留 `ftcolor`、`ftvariation` 相关模块。
- 不使用 `FT_CONFIG_OPTION_USE_HARFBUZZ`，避免与 HarfBuzz 循环依赖（整形由 HB 完成，FT 仅光栅化）。

### 4.3 HarfBuzz 配置

```cmake
# 宏名随 HarfBuzz 版本略有差异；以所用版本的 hb-config.hh 为准
target_compile_definitions(jewel_harfbuzz PRIVATE
    HB_NO_AAT
    HB_NO_GRAPHITE2
    HB_NO_GLIB
    HB_NO_GOBJECT
    HB_NO_ICU
    HB_NO_FREETYPE
    HB_NO_SUBSET              # 不做字体子集化
    HB_NO_DRAW                # 轮廓绘制由 FreeType 负责
    HB_EXPERIMENTAL_API=0
)
```

- 保留 OpenType shaper 与常用复杂脚本 shaper（Arabic、Indic、Khmer、Myanmar、Thai、Hangul、Hebrew 等）。
- 保留可变字体与 OT 特性。
- 不定义 `HB_NO_MT`：HarfBuzz 对象本身线程安全（独立 buffer/font）。
- 若最终体积仍偏大，可按脚本进一步裁剪（需回归测试）。

### 4.4 编译与裁剪

```cmake
# 函数级裁剪
target_compile_options(jewel_freetype PRIVATE
    $<$<CXX_COMPILER_ID:MSVC>:/Gy /Gw>
    $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-ffunction-sections -fdata-sections>
)
set_target_properties(jewel_freetype PROPERTIES
    INTERPROCEDURAL_OPTIMIZATION_RELEASE ON
    C_VISIBILITY_PRESET hidden
    POSITION_INDEPENDENT_CODE ON
)
```

链接（作用于最终可执行文件/共享库；静态库本身不执行链接）：

```cmake
target_link_options(jewel_samples PRIVATE
    $<$<CXX_COMPILER_ID:MSVC>:/OPT:REF /OPT:ICF /LTCG>
    $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wl,--gc-sections -flto>
)
```

说明：`/OPT:REF`、`--gc-sections` 必须出现在最终链接步骤；`jewel` 的 CMake config 提供可选的 `JewelUI::link_options` 接口目标，应用可自行决定是否启用 LTO。

验证裁剪：

- `dumpbin /symbols jewel.lib | findstr FT_`（MSVC）或 `llvm-nm -C`（Clang）：确认未引用模块（如 Type1）符号不存在。
- 生成 map 文件，统计 FreeType/HarfBuzz 贡献的字节数。
- 预算：最终静态库（Release x64）≤ 12 MB；示例可执行 ≤ 8 MB（含 SPIR-V 与默认资源，不含字体）。
- 设计语言包按编译期选择链接；未选中的包（如未启用的 fluent2）不出现在二进制。

---

## 5. Vulkan 封装

- `src/render/vulkan` 内部包含 Vulkan 头文件；公开 API 仅出现 `RenderBackend` 枚举与不透明设备信息。
- 头文件来自 `third_party/vulkan-headers`（`include/vulkan` + `include/vk_video`，版本与校验和见该目录的 `VERSION.jewel`），通过 `jewel_vulkan_headers` INTERFACE 目标私有引入；`jewel_platform_win32` 只有一个翻译单元（`win32_surface.cpp`）用到它。
- 内部加载器按需加载 `vulkan-1.dll`；缺失时返回带原因的错误并写日志。
- 验证层：Debug 默认开启（`JEWEL_RENDER_VALIDATION_DEFAULT` 由 `JEWEL_ENABLE_VULKAN_VALIDATION` 与配置共同决定）；Release 可通过 `DeviceDesc::enableValidation` 打开；层缺失时降级并告警。
- 着色器：HLSL 源在 `shaders/`，`cmake/ShaderCompile.cmake` 用 DXC（取自 `VULKAN_SDK/Bin` 或 `PATH`，可用 `-DJEWEL_DXC` 指定）在构建期编译为 SPIR-V，再由 `cmake/EmbedBinary.cmake` 生成字节数组编入二进制，运行时不需要 DXC。目标是 `-fspv-target-env=vulkan1.2`。
- 管线缓存：用户目录下的二进制缓存；版本键包含设备/驱动/着色器哈希（M1）。
- 不链接 Vulkan SDK 的 `vulkan-1.lib`（动态加载），降低部署依赖。

构建期额外要求：配置阶段必须能找到 DXC，否则 `Shaders` 相关目标会以明确的信息失败。SPIR-V 产物入库与 CI 可重现校验随 CI 流水线一起补上（M1）。

---

## 6. CMake 结构

```cmake
jewel_core              # Object/Property/Dispatcher/Task
jewel_style_api         # DesignPack 契约、token、Theme（公开）
jewel_style_md3         # 默认 MD3 风格包
jewel_style_fluent2     # Fluent 2 / fd2 风格包（可选）
jewel_graphics          # Brush/Shape/Path/SVG/几何
jewel_text              # FreeType/HarfBuzz 封装 + 布局
jewel_ui                # Element/Widget/Controls/Animation
jewel_render_api        # IRenderDevice 抽象
jewel_render_vulkan     # Vulkan 实现
jewel_platform_api      # IPlatform 抽象
jewel_platform_win32    # Win32 实现
jewel                   # 聚合静态库（对外，链接一个设计语言包）
jewel_tests             # 单元/Golden/Perf（不发布）
jewel_samples           # 示例（不发布）
```

依赖方向（严格单向）：

```text
core ← style_api ← ui ← render_api ← render_vulkan
core ← graphics ← text ← ui
core ← platform_api ← platform_win32
style_api ← style_md3 / style_fluent2（实现侧再链接 ui）
ui + style_<selected> ← jewel
```

- `jewel` 聚合库只暴露 `include/`；第三方 include 目录为 PRIVATE。
- `JEWEL_PLATFORM`（`win32`/`linux`/`macos`）与 `JEWEL_RENDERER`（`vulkan`）为缓存变量。
- `JEWEL_DESIGN`（`md3` 默认 / `fluent2` / `fd2` / `custom`）、`JEWEL_DESIGN_MULTI`、`JEWEL_DESIGN_TARGET` 控制外观风格。
- `JEWEL_BUILD_TESTS`、`JEWEL_BUILD_SAMPLES`、`JEWEL_ENABLE_VULKAN_VALIDATION`、`JEWEL_ENABLE_ACCESSIBILITY`、`JEWEL_USE_LTO`、`JEWEL_STATIC_CRT` 可配置。
- `JEWEL_WARNINGS_AS_ERRORS`（默认 `ON`）控制框架代码的 `-Werror` 基线，便于本地临时排查；CI 必须保持 `ON`。
- 生成头 `jewel/style/active_design.hpp` 只包含所选包的声明；未选中的风格包不参与链接。

### 6.1 编译选项

```cmake
target_compile_features(jewel PUBLIC cxx_std_20)
set_target_properties(jewel PROPERTIES CXX_EXTENSIONS OFF)
```

MSVC：

```text
/std:c++20 /permissive- /Zc:__cplusplus /Zc:preprocessor /utf-8
/W4 /WX /EHsc /GR /guard:cf /sdl
/O2 /Gy /Gw /GL（Release）
```

Clang/ClangCL：

```text
-std=c++20 -Wall -Wextra -Wpedantic -Werror
-fno-omit-frame-pointer（Debug）
-O3 -ffunction-sections -fdata-sections -flto（Release）
```

- 框架自身开启 `-Werror`；第三方库关闭警告。
- 统一 UTF-8 源文件；禁止依赖本地代码页。
- Debug 使用 ASan（可选）；Release 保留 `/guard:cf`。

### 6.2 预编译头与模块

- 内部使用预编译头（`pch.hpp`）加速编译；公开头不依赖 PCH。
- C++20 Modules 作为实验选项（`JEWEL_USE_MODULES`），首版不强制。
- 可选 unity build（`JEWEL_UNITY_BUILD`）用于快速本地验证，CI 仍用常规构建。

---

## 7. 测试策略

### 7.1 单元测试

| 模块 | 覆盖 |
| --- | --- |
| core | Property 并发、Computed 依赖、Dispatcher 顺序、Task 取消 |
| graphics | SDF 数值、布尔运算、路径解析、SVG 解析、命中测试 |
| text | 整形、断行、光标、回退、双向 |
| ui | 布局、协调、动画时间线、状态机 |
| style | token 覆盖、对比度、模板快照、硬编码扫描、主题切换 |
| customization | ControlTemplate 优先级/部件/状态保留、Behavior 生命周期/顺序、自定义控件 |
| render | 批次键、实例布局、降级路径（无 GPU 的纯逻辑测试） |

### 7.2 Golden Image

- 离屏渲染到固定尺寸（如 1920×1080 与 3840×2160），与参考图比较。
- 指标：逐像素最大误差、SSIM、边缘 AA 差异；阈值按场景配置。
- 覆盖：圆角/边框/渐变/路径/文本/模糊/亚克力/DPI 缩放/主题。
- 设计语言矩阵：`md3` 与 `fluent2`（`fd2`）分别跑 Light/Dark/HighContrast；参考图分目录存放。
- 参考图与代码同 PR 更新，需人工确认差异。

### 7.3 模糊测试

- SVG 解析器、路径数据解析器、布尔运算、布局约束。
- libFuzzer + 语料库；CI 每次 PR 跑 60 秒，夜间跑 1 小时。
- 崩溃/超时/内存增长即失败。

### 7.4 性能基准

- 场景：静态设置页、1000 项列表、10k 字形、亚克力卡片、动画卡片。
- 指标：CPU 各阶段、GPU 时间、draw call、内存、图集命中率。
- 输出 JSON；与基线比较，回归 > 10% 失败。
- 硬件：固定自托管 GPU 机器；结果标注驱动版本。

### 7.5 压力与稳定性

- 72 小时连续运行（窗口缩放、主题切换、动画、输入）。
- 设备丢失/恢复注入。
- 低内存/图集压力。

---

## 8. CI 流水线

```text
PR:
  ├─ windows-msvc Debug + Release 构建（JEWEL_DESIGN=md3）
  ├─ windows-msvc Release 构建（JEWEL_DESIGN=fluent2）
  ├─ windows-clangcl Release 构建
  ├─ 单元测试 + 头文件卫生 + 格式检查
  ├─ 设计 token 覆盖/对比度/硬编码扫描
  ├─ 模糊测试 60s
  └─ 静态分析（clang-tidy 子集）

Nightly:
  ├─ Golden Image（自托管 GPU）
  ├─ 性能基准对比
  ├─ 模糊测试 1h
  └─ 依赖漏洞扫描

Release:
  ├─ 全矩阵构建（x64/arm64）
  ├─ 符号/PDB 归档
  ├─ 第三方许可证打包
  └─ 示例与文档
```

- 缓存：ccache/sccache、CMake 配置缓存、着色器编译产物。
- 无 GPU 的 CI 使用 lavapipe/SwiftShader 跑逻辑与部分 Golden（允许差异标记）。
- 所有警告视为错误（框架自身代码）。

---

## 9. 工具链

| 工具 | 用途 |
| --- | --- |
| clang-format | 统一格式（`.clang-format` 入库） |
| clang-tidy | 静态检查（bugprone、performance、modernize 子集） |
| CMake Presets | 统一配置 |
| RenderDoc / PIX | GPU 调试 |
| Tracy / Superluminal | CPU 性能分析（可选集成） |
| llvm-size / dumpbin | 体积分析 |
| abi-compliance-checker | 共享库 ABI 检查（可选） |

---

## 10. 版本、ABI 与发布

### 10.1 版本

- SemVer：`MAJOR.MINOR.PATCH`；头文件宏 `JEWEL_VERSION_*`。
- 扩展契约版本 `JEWEL_UI_EXTENSION_API_VERSION`（模板/行为/PropertyKey）与 `JEWEL_DESIGN_API_VERSION`（设计语言包）独立演进。
- 破坏性变更提升 MAJOR；新增 API 提升 MINOR；修复提升 PATCH。
- 弃用：`[[deprecated("use X")]]` + 至少一个 MINOR 周期。

### 10.2 链接模型

- **推荐静态链接**：`JewelUI::jewel`，无运行时分发问题，LTO/裁剪最佳。
- 共享库模式：
  - 仅保证同一编译器大版本、同一 STL、同一运行库（`/MD` 或 `/MT` 一致）；
  - 所有公开类型 PIMPL；导出符号白名单；
  - 不承诺跨编译器 ABI（如 MSVC ↔ Clang）。
- 若未来需要跨语言/跨编译器稳定 ABI，增加纯 C 接口层（`jewel_c_api`），不改变 C++ API。

### 10.3 包与查找

```cmake
find_package(JewelUI 0.1 CONFIG REQUIRED)
target_link_libraries(app PRIVATE JewelUI::jewel)
```

- 安装：`include/jewel`、静态库、PDB、CMake config、许可证。
- 第三方声明：`THIRD_PARTY_NOTICES.md` 随包分发。
- 可选组件：`JewelUI::samples` 不安装。

---

## 11. 供应链与安全

- 依赖固定版本 + 哈希校验；更新走独立 PR。
- 定期检查 CVE（FreeType/HarfBuzz/zlib/Vulkan loader）。
- SVG/字体/图片解析器全部模糊测试。
- 禁止在源码中提交密钥/证书；CI 密钥扫描。
- 发布产物生成 SBOM（可选）与校验和。

---

## 12. 验证标准

- [ ] 公开头文件在仅 `-I include` 下可独立编译，无第三方依赖。
- [ ] `header_hygiene` 与符号扫描 CI 通过。
- [ ] Release 静态库 ≤ 12 MB；示例可执行 ≤ 8 MB。
- [ ] 未使用的 FreeType 模块符号不出现在最终二进制（map 文件验证）。
- [ ] 单元/Golden/模糊/性能四类测试全部纳入 CI。
- [ ] 干净构建（8 核）≤ 60s，增量构建 ≤ 15s。
- [ ] 共享库模式在支持的编译器矩阵上 ABI 检查通过。
- [ ] 发布包包含第三方许可证与 CMake config。
