# 08 · 设计语言：MD3 默认与编译期替换

本分册定义 JewelUI 的**外观风格（Design Language）**体系。默认风格为 **Material Design 3（MD3）**，并允许在**编译前**整体替换为其他风格（如 Fluent Design 2 / `fd2`）或自定义风格包。

---

## 1. 目标与约束

- 默认外观为 **MD3**：颜色角色、字体尺度、形状、elevation、状态层、动效均按 Material 3 语义提供。
- 外观风格**不是**运行时换肤：通过 CMake 在编译前选择设计语言包；未选中的包不进入二进制。
- 运行时仍支持 Light / Dark / High Contrast、系统强调色、减弱动效与密度调整。
- 控件实现不得硬编码颜色、字体、阴影、动效时长；圆角/间距优先 tokens，允许 4dp 网格与控件内部比例常量。
- 设计语言只改变模板、tokens 与默认材质，不改变控件逻辑、布局协议、命中测试与线程模型。
- 不引入第三方 UI 框架；风格包是 JewelUI 自身的静态库。

---

## 2. 四层模型

| 层 | 决定时机 | 职责 | 示例 |
| --- | --- | --- | --- |
| 设计语言包 `DesignPack` | 编译前 | token 基表、标准控件模板、默认材质、图标风格、动效曲线 | `md3`、`fluent2`/`fd2`、自定义 |
| 控件视觉实现 `*Visual` | 编译前 | 控件怎么画、怎么动：度量、绘制顺序、过渡与特效 | `md3` 的按钮水波纹与焦点环脉冲 |
| 主题 `Theme` | 运行时 | 由设计语言解析出的 Light/Dark/HighContrast、强调色、对比度、密度、动效缩放 | 系统切换深色 |
| 外观属性 | 局部 | 单个控件的显式外观覆盖 | 某个按钮改为危险色 |

优先级（从高到低）：

```text
显式控件属性 > 控件视觉实现 > 控件模板 > Theme token > DesignPack 默认
```

- 设计语言是**编译期类型**，不产生运行时虚调用；视觉实现的选择同样发生在编译期，因此
  装进来的是"这个包画的按钮"，而不是"若干预设外观里的某一种"。
- 主题是**运行时不可变快照**，切换时产生新版本并触发视觉失效。
- 样式覆盖只影响视觉，不改变逻辑与布局语义。
- 前两层都以 CMake 配置项 `-DJEWEL_DESIGN=<pack>` 一并选中（§3.1），换设计语言不需要
  改动控件代码。

---

## 3. 编译期选择机制

### 3.1 CMake 选项

```cmake
set(JEWEL_DESIGN "everyday" CACHE STRING "Design language: everyday | md3 | fluent2 | fd2 | custom")
set_property(CACHE JEWEL_DESIGN PROPERTY STRINGS everyday md3 fluent2 fd2 custom)

set(JEWEL_DESIGN_MULTI OFF CACHE BOOL "Compile multiple packs for runtime selection")
set(JEWEL_DESIGN_TARGET "" CACHE STRING "Custom design pack CMake target")
set(JEWEL_DESIGN_VISUALS_TARGET "" CACHE STRING "Custom design pack's control-visuals target")
```

`JEWEL_DESIGN` 一次选中**两样东西**：token 表（`jewel_style_<pack>`）与控件视觉实现
（`jewel_style_<pack>_visuals`）。`JEWEL_DESIGN_VISUALS_TARGET` 只在 `custom` 时需要显式
给出，缺省为 `${JEWEL_DESIGN_TARGET}_visuals`；解析不出结果时 configure 直接报错，绝不
悄悄退回 MD3 的绘制代码。

已实现的包：**`everyday`**（默认，设计 10）与 **`md3`**（S4.2，备选）。`fluent2`/`fd2` 会在
configure 阶段明确报错（"not implemented yet … arrives in S4.6"），而不是静默退回其它 token
表——选择了一个包就必须真的拿到那个包。

命令：

```powershell
# 默认：Jewel Everyday
cmake --preset windows-msvc-release -DJEWEL_DESIGN=everyday

# MD3 备选
cmake --preset windows-msvc-release -DJEWEL_DESIGN=md3

# Fluent 2（fd2 为别名）
cmake --preset windows-msvc-release -DJEWEL_DESIGN=fluent2
cmake --preset windows-msvc-release -DJEWEL_DESIGN=fd2

# 自定义风格包
cmake --preset windows-msvc-release -DJEWEL_DESIGN=custom -DJEWEL_DESIGN_TARGET=my_style
```

> 构建目录由预设决定（`../JewelUI-build/<preset>`），不在源码树内创建 `build/`。

### 3.2 目标与生成头

```text
jewel_style_api           # 公开 token 类型、Theme、模板契约、控件视觉契约
jewel_paint               # 绘制记录器 PaintContext 与主题无关的绘制辅助
jewel_style_everyday         # 默认 Everyday 包（token 表）
jewel_style_everyday_visuals # 默认 Everyday 包的控件视觉实现
jewel_style_md3              # MD3 备选包（token 表）
jewel_style_md3_visuals      # MD3 备选包的控件视觉实现
jewel_style_fluent2          # Fluent 2 / fd2 包
jewel_style_<custom>         # 第三方/应用自定义包
jewel_style_<custom>_visuals
```

构建时生成：

```cpp
// <binaryDir>/generated/jewel/style/active_design.hpp
#pragma once
#include <jewel/style/everyday.hpp>

namespace jewel::style {
using ActiveDesign = everyday::Design;
inline constexpr std::string_view kActiveDesignName = ActiveDesign::name();
} // namespace jewel::style
```

规则：

- 每个二进制**只**链接一个设计语言包（默认）；`jewel` 通过生成头引用 `ActiveDesign`。
- 包是独立目标（S4.2：`jewel_style_md3`），只依赖公开头与 graphics/text 原语，**不**依赖
  `jewel_style_api`；`jewel_style_api` 反过来 PUBLIC 链接选中的包，用来解析 `ActiveDesign`
  的符号——单向依赖，静态库之间不出现环。
- 控件视觉实现是**另一个**目标（`jewel_style_md3_visuals`），因为它要用 `Theme`
  （`jewel_style_api`）与 `jewel_paint`，而 token 表那条链必须保持无环。它不依赖
  `jewel_ui`：`jewel_ui` PUBLIC 不链接包，只 PRIVATE 链接选中的视觉实现，因此依赖方向
  永远是 `ui → 包 → api/paint`。
- 设计语言类型通过 `if constexpr` / 模板特化使用；未选中的包根本不参与编译。
- `JEWEL_DESIGN_MULTI=ON` 时编译多个包，可通过 `ApplicationOptions::designName` 在启动时选择；默认关闭，以保持内联、体积与可预测性。
- 设计包不得引入全局构造/析构顺序依赖；tokens 使用 `inline constexpr` 或惰性只读表
  （md3 用函数内静态表，见 `md3::Design::tokens()`）。

### 3.3 版本

- `JEWEL_DESIGN_API_VERSION`：token schema 与模板契约版本。
- 同一 MAJOR 内只增 token/模板，不移除；自定义包按 MAJOR 兼容。
- 设计包名称、版本、来源写入诊断信息与崩溃报告。

---

## 4. Token Schema

### 4.1 语义枚举

```cpp
namespace jewel::style {

enum class ColorRole {
    Primary, OnPrimary, PrimaryContainer, OnPrimaryContainer,
    Secondary, OnSecondary, SecondaryContainer, OnSecondaryContainer,
    Tertiary, OnTertiary, TertiaryContainer, OnTertiaryContainer,
    Surface, OnSurface, SurfaceVariant, OnSurfaceVariant,
    SurfaceDim, SurfaceBright,
    SurfaceContainerLowest, SurfaceContainerLow, SurfaceContainer,
    SurfaceContainerHigh, SurfaceContainerHighest,
    Outline, OutlineVariant,
    Error, OnError, ErrorContainer, OnErrorContainer,
    Shadow, Scrim,
    InverseSurface, InverseOnSurface, InversePrimary
};

enum class TypeScale {
    DisplayLarge, DisplayMedium, DisplaySmall,
    HeadlineLarge, HeadlineMedium, HeadlineSmall,
    TitleLarge, TitleMedium, TitleSmall,
    BodyLarge, BodyMedium, BodySmall,
    LabelLarge, LabelMedium, LabelSmall
};

enum class ShapeScale { None, ExtraSmall, Small, Medium, Large, ExtraLarge, Full };

enum class ElevationLevel { Level0, Level1, Level2, Level3, Level4, Level5 };

enum class MotionToken {
    Emphasized, EmphasizedDecelerate, EmphasizedAccelerate,
    Standard, StandardDecelerate, StandardAccelerate, Linear
};

enum class ContrastLevel { Standard, Medium, High };

} // namespace jewel::style
```

### 4.2 数据结构

```cpp
struct ColorScheme {
    std::array<Color, kColorRoleCount> roles;   // 按 ColorRole 索引
};

struct TypeStyle {
    Font font;                                  // 含字族/回退链/字号/字重
    float lineHeight;                           // 倍数
    float letterSpacing;                        // DIP
};

struct ShapeTokens {
    float none, extraSmall, small, medium, large, extraLarge, full;
};

struct ElevationStyle {
    Brush surface;                              // 含 tonal surface tint
    Brush shadow;
    float shadowBlur;
    Point shadowOffset;
};

struct MotionSpec {
    Duration duration;
    Easing easing;
};

/// 表面材质配方：颜色仍由 ColorScheme 提供，材质只描述"怎么画"
enum class MaterialKind { Solid, Blur, Acrylic };

struct SurfaceMaterial {
    MaterialKind kind;                          // Solid / Blur / Acrylic（Mica = Acrylic + 无噪点）
    float blurRadius;                           // DIP
    float tintOpacity;                          // 覆盖在背景上的角色色不透明度
    float noiseOpacity;                         // 0 = Mica
    float luminosity, saturation;               // 背景亮度/饱和度修正
    EdgeMode edge;
};

struct DesignTokens {
    std::string_view name;
    ColorScheme light;
    ColorScheme dark;
    ColorScheme highContrast;
    std::array<TypeStyle, kTypeScaleCount> typography;
    ShapeTokens shape;
    std::array<ElevationStyle, kElevationCount> elevation;
    std::array<MotionSpec, kMotionTokenCount> motion;
    SurfaceMaterials surfaceMaterials;          // 按 ColorRole 索引，默认全 Solid
    float densityScale;                         // 1.0 = 标准
    WindowBackdrop defaultBackdrop;
    Color accent;                               // 默认强调色
};
```

`DesignPack` 契约：

```cpp
template <class D>
concept DesignPack = requires {
    { D::name() } -> std::convertible_to<std::string_view>;
    { D::tokens() } -> std::convertible_to<const DesignTokens&>;
    // 标准控件模板由 D 的特化/重载提供
};
```

### 4.3 查询 API

```cpp
struct Theme {
    Color color(style::ColorRole role) const;
    Brush brush(style::ColorRole role) const;                   // 纯色：文字/图标/tint
    const style::SurfaceMaterial& surfaceMaterial(style::ColorRole) const;
    Brush surfaceBrush(style::ColorRole role) const;            // 表面填充：可能是亚克力
    style::TypeStyle typography(style::TypeScale scale) const;
    float cornerRadius(style::ShapeScale scale) const;
    style::ElevationStyle elevation(style::ElevationLevel level) const;
    style::MotionSpec motion(style::MotionToken token) const;
    float density() const;
    WindowBackdrop windowBackdrop() const;
};
```

- token 是**语义**的（`Primary`、`OnSurface`），不是组件专用的（不允许 `ButtonHoverBackground` 这类一次性 token）。
- 组件差异通过模板与状态层组合表达，避免 token 爆炸。
- 应用可读取 token，但不应依赖某个设计语言的私有 token。
- **颜色与材质分层**：`ColorScheme` 只存 `Color`（不是 `Brush`），因为模式/强调色/对比度/elevation
  都需要逐通道运算，clear color、渐变 stop、tint 也需要颜色值；材质（亚克力/模糊）是独立的一层，
  由 `surfaceMaterials` 描述配方、`Theme::surfaceBrush()` 合成 `AcrylicBrush`/`BlurBrush`。
  所以"主题里用亚克力画刷"= 给某个表面角色写一条 `SurfaceMaterial`，而不是让颜色表变成 `Brush` 表。

### 4.4 当前实现范围（M4-S4.1）

落点：`include/jewel/style/{color_role,type_style,shape_scale,elevation,motion_spec,material,design_pack,theme}.hpp`
+ `src/style/{design_pack,theme}.cpp` + 构建期生成的 `jewel/style/active_design.hpp`。

- **token schema**：`ColorRole`(34)/`TypeScale`(15)/`ShapeScale`(7)/`ElevationLevel`(6)/
  `MotionToken`(7)/`ContrastLevel` 全部落地，`kXxxCount` 与末位枚举用
  `static_assert` 绑定，所以"加了角色却忘了扩表"会编译失败。
- **`DesignTokens` / `DesignPack`**：`DesignTokens` 持有三套 `ColorScheme`、字体尺度、形状、
  elevation、motion、density、默认 backdrop 与 accent；`DesignPack` 概念要求
  `name()` 与 `tokens()`，包是编译期类型。
- **`ShapeTokens`**：`Full` 不是长度，而是比例（`fullFactor`，默认 0.5），
  `radius(scale, shorterSide)` 才能解析它；固定档位直接读 token。
- **`ElevationStyle`**：新增 `surfaceTint`（`Primary` 混入 `Surface` 的比例）。包只描述阴影
  与 tint 比例，`Theme` 按当前 scheme 现算 `surface`，因此同一份 token 在浅色/深色下得到不同
  的 tonal surface，控件不需要自己混色。
- **材质层**（`style/material.hpp`）：`SurfaceMaterial` 只描述配方（`Solid`/`Blur`/`Acrylic`、
  blur 半径、tint 不透明度、噪点、亮度/饱和度修正、采样边缘模式），颜色一律来自该角色的
  `ColorScheme`，因此一份配方同时服务浅色/深色/任意强调色。取用方式：
  - `theme.surfaceBrush(role)` —— 表面**填充**：`Solid` 返回 `SolidBrush{color(role)}`，
    `Acrylic` 返回以角色色为 tint 的 `AcrylicBrush`（`tintOpacity` 决定 tint 的 alpha），
    `Blur` 返回 `BlurBrush`。`Mica` 不新增枚举，用 `Acrylic + noiseOpacity 0` 表达。
  - `theme.brush(role)` —— 保持**纯色**语义（文字、图标、tint、clear color），永远不返回
    背景材质画刷；`theme.color(role)` 也不受材质影响。
  - `theme.surfaceMaterial(role)` —— 需要判断"这块表面是否采样背景"（例如决定要不要额外画
    accent stroke）时读它。
  - `withContrast(High)` 把材质表强制回 `Solid`：半透明会降低文字与背景的对比度，高对比模式
    不采样背景；退回 `Standard` 后材质恢复（材质表存在快照里，两个方向都成立）。
- **`Theme`**：不可变快照，拷贝共享一份派生表（`shared_ptr<const Data>`）。构造时一次性解析
  scheme（mode + contrast）、elevation surface、按 `motionScale` 缩放后的 duration、材质表，
  因此 `color()/elevation()/motion()/surfaceBrush()` 都是数组读。
  - `withContrast(Medium)` 是"向高对比方案插值 50%"；`High` 直接用 `highContrast` 表。
  - `withAccent(accent)` 覆盖由主色派生的角色（Primary/Secondary/Tertiary 及其 container、
    InversePrimary），前景色按 WCAG 对比度在黑白之间取更优者；这是**近似**，HCT 动态色在 S4.2。
  - `withMotionScale(0)` 把所有 duration 归零（减弱动效），曲线不变；`withDensity` 覆盖间距倍数。
  - `windowBackdrop()` 直接返回包的 `defaultBackdrop`（MD3 为 `None`）。
- **`active_design.hpp`**：CMake `configure_file` 生成到 `<binaryDir>/generated/jewel/style/`，
  `jewel_style_api` 把它放在 PUBLIC include 路径上。**S4.2 起 `ActiveDesign` 指向
  `jewel::style::md3::Design`**；S4.1 的中性 `baseline` 表已删除，包只有一份（`md3`）。
- **`md3` 包**（S4.2）：落点 `include/jewel/style/md3.hpp` +
  `src/style/md3/{color_scheme,type_scale,shape_scale,motion,md3_pack}.cpp`，内部头
  `src/style/md3/md3_tokens.hpp` 存放 `typeStep/elevationStep/motionStep` 构建器与各表入口，
  所以同一张表只写一次。
  - 颜色：MD3 baseline palette（`Primary #6750A4` 紫系），Light/Dark 两套按 MD3 规范；
    MD3 未发布高对比方案，`highContrast` 保留同色相并推到极值（页白、文字纯黑、容器深到
    白字、Outline 全强度）。
  - `tests/unit/style/md3_tests.cpp` 逐对检查 11 组前景/背景的 WCAG 对比度 ≥ 4.5:1（三套
    scheme 都查），Outline 对 Surface ≥ 3:1；这是 §5.1 "对比度满足 AA" 的可执行版本。
  - 类型尺度、形状、elevation tint 比例、动效时长/曲线、density、backdrop 均取自
    §5.2–§5.6，并由测试逐项对齐（改 token 忘了改测试会红）。
  - 表面材质：MD3 是平的 tonal 表面，`surfaceMaterials` 全部保持 `Solid`；亚克力/Mica 留给
    Fluent 2 包（S4.6）。
- **材质层的渲染现状**：`AcrylicBrush`/`BlurBrush` 已由合成器实现（S6.4）：绘制时
  编译成一个背景模糊组，先捕获并模糊身后的内容，再按形状（含圆角/路径遮罩）填回。
  模糊后的背景会先做明度/饱和度修正（`luminosity`/`saturation`），再由组内的纯色形状
  叠加 tint；`EdgeMode` 决定模糊核在边缘越界时的采样方式。噪点按 `noiseOpacity` 在合成遍
  程序化生成（每设备像素一个哈希值、在 gamma 空间叠加），不需要噪点纹理。控件若要"不透明回退"，仍可用
  `surfaceBrush(role).flatColor()`。
- **`golden.style`**：`tests/golden/style/md3_theme.cpp` 用同一组几何（页面 + Level3 卡片 +
  主色 chip）渲染 Light/Dark/HighContrast 三帧，逐通道比对 `theme.color()`/`elevation().surface`
  的期望值，所以"token → 画刷 → scene → GPU"整条链路的错色都会被抓到。
- 未做：fluent2/custom 包（S4.6，选择它们目前是 configure 错误）、MD3 的 Button/TextBox/Card
  等**控件模板**（`src/style/md3/templates/*`，依赖 S4.3 的控件与 S4.4 的模板契约）、动态色/HCT、
  把主题下发到 widget（`Widget::theme()`/`Application::setTheme`）、
  CI 的"控件源码零硬编码颜色"扫描（需要控件存在之后再启用）。

---

## 5. 默认设计语言：Jewel Everyday 与 MD3 备选

> 当前默认外观是 **Jewel Everyday**（`everyday`，规范见分册 10）；MD3 作为备选保留，
> 通过 `-DJEWEL_DESIGN=md3` 选择。下文 5.1–5.8 记录 MD3 基线；Everyday 的令牌、
> 度量与视觉实现见 `src/style/everyday` 与设计 10。

### 5.1 颜色

- 使用 Material 3 的语义颜色角色，提供 Light / Dark / HighContrast 三套 scheme。
- 默认采用 baseline scheme；可选从系统强调色派生 dynamic color（见 9.2）。
- 组件只使用角色，不直接使用十六进制色值。
- 文本/背景对比度满足 WCAG AA（正文 ≥ 4.5:1，大字号/图形 ≥ 3:1）。

实现：palette 与三套 scheme 在 `src/style/md3/color_scheme.cpp`，是**唯一**出现颜色字面量的
地方；MD3 没有官方高对比方案，`highContrast` 保留 baseline 色相并把每一对前景/背景推到极值。
`tests/unit/style/md3_tests.cpp` 对三套 scheme 逐对断言 ≥ 4.5:1（Outline ≥ 3:1）。

### 5.2 字体尺度

| Token | 字号 (DIP) | 行高 | 字重 |
| --- | --- | --- | --- |
| Display Large / Medium / Small | 57 / 45 / 36 | 64 / 52 / 44 | 400 |
| Headline Large / Medium / Small | 32 / 28 / 24 | 40 / 36 / 32 | 400 |
| Title Large / Medium / Small | 22 / 16 / 14 | 28 / 24 / 20 | 400 / 500 / 500 |
| Body Large / Medium / Small | 16 / 14 / 12 | 24 / 20 / 16 | 400 |
| Label Large / Medium / Small | 14 / 12 / 11 | 20 / 16 / 16 | 500 |

- 默认字族：系统 UI（Win11 为 Segoe UI Variable），回退链由文本栈提供。
- 默认 `FontFamilyList` 形如：`system-ui → Segoe UI Variable Text → 系统 CJK 字体 → Segoe UI Emoji → 符号字体`；应用可整体替换。
- 不强制捆绑 Roboto；应用可通过 token 覆盖为品牌字体，并保留 CJK/emoji 回退。
- 字体加载、回退与整形由分册 04 负责。

### 5.3 形状

| Token | 半径 (DIP) | 典型用途 |
| --- | --- | --- |
| None | 0 | 全宽表面 |
| ExtraSmall | 4 | Chip、菜单、提示条、小控件 |
| Small | 8 | 输入框 |
| Medium | 12 | Card、Dialog（小） |
| Large | 16 | FAB、Large Card |
| ExtraLarge | 28 | Dialog、Bottom Sheet |
| Full | 高度/2 | Button、Switch、Chip |

### 5.4 Elevation

| Level | 阴影（近似） | Surface tint |
| --- | --- | --- |
| 0 | 无 | 0% |
| 1 | 1 dp | 5% |
| 2 | 3 dp | 8% |
| 3 | 6 dp | 11% |
| 4 | 8 dp | 12% |
| 5 | 12 dp | 14% |

- tonal surface：在 `Surface` 上叠加 `Primary` 的 tint（按百分比），由 `ElevationStyle::surface` 提供。
- 阴影：SDF 形状外扩 + 高斯模糊，按 `shadowBlur`/`shadowOffset` 绘制（分册 03）。
- 阴影颜色使用 `Shadow` 角色，透明度由 elevation token 决定。

### 5.5 交互反馈（各控件自备）

| 状态 | 透明度 |
| --- | --- |
| Hover | 8% |
| Focus | 12% |
| Pressed | 12% |
| Dragged | 16% |

- 这组数值是**设计参考**，不是框架 API：框架不提供状态层类型、主题 token 或控件级
  `stateLayerOpacity()`。反馈是各控件自己的绘制细节——控件读 `isPointerOver()`、
  `isPressed()`、`isFocused()` 与自己的勾选状态，决定画什么；需要组合多个正交状态时用
  `VisualStateManager`（分册 05 §10.4）。
- 叠加色通常为 `OnSurface`；主色控件使用 `Primary`/`OnPrimary`。
- **界面实现方式（`Button`、`ToggleButton`、`IconButton`、`Chip`、`ToggleSwitch`、`TextBox` 已迁到视觉实现）**：反馈全部在绘制里
  由锚定变量算出来，强度来自状态变化时起的那几条动画，绘制时只读值。
  - `Button`（`src/style/md3/visuals/button_visual.cpp`）：容器之上叠悬停/焦点状态层（同一
    轮廓上的第二次 `drawShape`，半透明填充，不是图层、不改几何）；按下换成水波纹 + 圆角
    形变。状态变化的通知来自控件的 `VisualStateManager`，动画与绘制都在包里。
    状态层、水波纹与焦点环本身抽在 `interaction_feedback.{hpp,cpp}`，与 `Chip` 是同一份实现。
  - `ToggleSwitch`（`toggle_switch_visual.cpp`）按 MD3 自己的规格：轨道不染色，状态层是
    压在滑块下面的 40 DIP 圆，另外滑块直径（16/24/28）与颜色（`Outline`↔
    `OnSurfaceVariant`、`OnPrimary`↔`PrimaryContainer`）随交互与选中变化。
  - `TextBox`（`text_box_visual.cpp`）：容器、悬停层、底部激活指示条（填充式）或四周轮廓
    （描边式）都按聚焦进度过渡；正文、选区、输入法组合串下划线、光标与多行滚动条也在包里。
    编辑状态与排版缓存留在控件，视图把它们带给实现。
  - `ToggleButton`（`toggle_button_visual.cpp`）**不画**：它把快照翻成 `ButtonView`（选中
    → `"tonal"`，未选中 → `"outlined"`）后整份转发给 `Button` 的视觉实现，反馈因此天然与
    按钮一致。契约仍是独立的 `ToggleButtonVisual`（快照 = `ButtonView` + `checked`），
    别的包想自己画也可以。
  - `Chip`（`chip_visual.cpp`）**自己画**容器、1 DIP `outline-variant` 轮廓、对勾与标签
    （几何与令牌和按钮不同，无法整份转发），但状态层、水波纹与焦点环直接复用
    `interaction_feedback.{hpp,cpp}`——那个文件就是从按钮实现里抽出来的，强度与时长因此
    与按钮逐值相同，不会各写一套而漂移。
  - `SegmentedButton`（`segmented_button_visual.cpp`）同样**自己画**逐段容器、共享边框与
    选中段的对勾，状态层、水波纹与焦点环照样复用 `interaction_feedback.{hpp,cpp}`。它多
    一层"哪一段"：悬停蒙版与按下水波纹都只落在对应的那一段上（水波纹按该段的轮廓裁剪），
    焦点环仍沿整条控件的轮廓——整条控件只有一个焦点停靠点。对勾几何与芯片共用
    `check_mark.{hpp,cpp}`。
  - `SplitButton`（`split_button_visual.cpp`）**自己画**两段容器与下拉箭头：外角 `corner-full`、
    内角随悬停/按下在 `corner-extra-small`↔`corner-medium` 之间形变，两段之间 2 DIP 缝；两段各有
    一份 `interaction_feedback.{hpp,cpp}`，状态层、水波纹按段裁剪，焦点环沿整只控件轮廓。容器与
    内容令牌与 `Button` 的 Filled / Tonal / Outlined / Elevated 逐项一致。
  - `RangeSlider`（`range_slider_visual.cpp`）与 `Slider` 共用同一组度量与令牌：两拇指之间是
    `Primary` 选中段，每个拇指各有一份状态层（重合时合成取较强者），焦点环跟随活动拇指；
    `geometry()` 同时供绘制与控件的指针换算，命中与画面不会脱节。
  - `NumberBox`（`number_box_visual.cpp`）只画右侧的步进列（32 DIP 宽 + 2 DIP 缝），左边的文本框
    由子 `TextBox` 自己画、自己管编辑。步进列与文本框同高同圆角（`corner-extra-small`），填充式
    容器 `SurfaceContainerHighest`、描边式透明 + 1 DIP `Outline`，与文本框同组令牌；中间 1 DIP
    `OutlineVariant` 分隔线，上下箭头是 2 DIP 圆头描边折线（`OnSurfaceVariant`，禁用 38%）。每半格
    各有悬停 8% / 按下 12% 的状态层（裁在各自半格的圆角轮廓里），淡入减速、淡出加速。几何
    （`trailingInset()` / `measure()` / `fieldBounds()` / `spinAt()`）全在包里，控件的测量、子文本框
    排布、命中与绘制共用同一份。
  - `SearchBox`（`search_box_visual.cpp`）画 56 DIP 高的胶囊容器（`SurfaceContainerHigh`，
    描边变体透明 + 1 DIP `Outline`）、前置 24 DIP `StandardIcon::Search` 与尾部 40 DIP 清除圆钮
    （`StandardIcon::Close`，仅 `hasText` 时出现）。文本框是子 `TextBox` 的 `"bare"` 变体（只画
    正文与编辑反馈）；左右留白与清除按钮命中（`leadingInset()` / `trailingInset()` /
    `fieldBounds()` / `clearButtonAt()`）全在包里，容器状态层与 3.5 DIP 焦点环、清除按钮状态层
    与水波纹各用一份 `interaction_feedback.{hpp,cpp}`（见 05-ui §7.1.23）。
  - `NavigationView`（`navigation_view_visual.cpp`）画整窗 `Surface` 底、`SurfaceContainerLow`
    侧边面板与右缘 1 DIP `OutlineVariant` 分隔线，浮层打开时叠加 level1 抬升阴影与 32% `Scrim`
    （随打开进度淡入）；导航条目使用继承 `ListItem` 的 `NavigationItem` 与独立外观
    `NavigationItemVisual`（MD3 实现沿用列表项的导航抽屉视觉：圆角药丸选中容器、窄栏
    40×32 指示器，嵌套项每级左缩进 16 DIP），标题 40 DIP、分隔槽 9 DIP（居中 1 DIP
    `OutlineVariant` 线），可展开项右侧画 12 DIP 圆头描边箭头并随展开状态旋转 90°；
    面板底部依次为页脚条目、默认使用 `StandardIcon::Settings` 的设置项与 `paneFooter`，
    展开/收起共用同一枚 `IconButton` + `StandardIcon::Menu` 开合按钮，内容标题区可提供
    `StandardIcon::ArrowLeft` 返回按钮（见 05-ui §7.1.24）。
  - `Expander`（`expander_visual.cpp`）画 56 DIP 标题行 + 可折叠内容区：`SurfaceContainerLow`
    容器、1 DIP `OutlineVariant` 边框、`ShapeScale::Medium` 圆角；标题 `TitleMedium`
    `OnSurface` 单行省略，右侧 24 DIP 描边 chevron 随展开进度旋转；展开时标题与内容之间
    有 1 DIP `OutlineVariant` 分隔线；标题状态层（悬停 8%、焦点 12%）、水波纹与 3.5 DIP
    焦点环复用 `interaction_feedback.{hpp,cpp}`，禁用时容器 4% / 边框 12% / 内容 38%
    `OnSurface`（见 05-ui §7.1.25）。
  - `TreeViewItem`（`tree_view_item_visual.cpp`）画树条目的标题行：单行 56 / 两行 72 DIP、
    左右 16 DIP、每级缩进 24 DIP；每行留 24 DIP 箭头槽（叶子也留）、24 DIP 可选图标与 24 DIP
    `BodyLarge` 标题（辅助 `BodyMedium`、尾部 `BodySmall`）；箭头是 2 DIP 圆头折线，随
    `reveal` 从朝右（折叠）转到朝下（展开）；选中行在左右各内缩 12 DIP 的 `Full` 圆角药丸里
    画 `SecondaryContainer` 并改用 `OnSecondaryContainer`；悬停 8% / 焦点 12% 状态层与
    水波纹沿药丸轮廓复用 `interaction_feedback.{hpp,cpp}`，禁用内容 38% `OnSurface`（见
    05-ui §7.1.26）。
  - `Menu` 与 `MenuItem`（`menu_visual.cpp` + `menu_item_visual.cpp`）按 M3 Expressive 竖向菜单
    分成容器视觉与行视觉：`MenuVisual` 画 `SurfaceContainerLow` 卡片、活跃 16 DIP（`corner-large`）
    / 打开子菜单后平滑回落 12 DIP（`corner-medium`，由 `MenuVisual::stateChanged()` 按
    `StandardAccelerate` / `StandardDecelerate` 驱动，不跳变）圆角与 elevation 2 两层阴影，并提供 2 DIP 内容
    内边距、宽度 112..280 的夹紧与子菜单锚点；`MenuItemVisual` 画 48 DIP 行槽里的 44 DIP 行形状
    （槽内缩 2 DIP、形状内左右 12 DIP）、`LabelLarge` 文字、`OnSurfaceVariant` 图标/快捷键
    （`LabelLarge`）与箭头、20 DIP 行首/行尾槽；选中行是 12 DIP `TertiaryContainer` 药丸并改用
    `OnTertiaryContainer`，悬停/当前行叠 8% / 焦点 10% 状态层与沿行形状外扩的 3 DIP
    `Secondary` 焦点环（悬停不显示，键盘操作后才出现）；只有整列首尾行（按整列行序，含
    标题、分隔线、Gap）外角同心放大到 12 DIP，Gap 两侧保持 8 DIP 小圆角；支持
    `supportingText`（`BodySmall` 第二行）、`badge`（16 DIP `PrimaryContainer` 药丸 +
    `LabelSmall`）、`trailingIcon`（20 DIP）；分组标题 32 DIP、分隔槽 8 DIP 里画 1 DIP
    `OutlineVariant` 线；`MenuItemKind::Gap` 作为组边界标记把菜单分成多张独立圆角卡片
    （组间 2 DIP，`MenuView::groups` 给出每组矩形），只有首组上外角与末组下外角是 16 DIP
    大圆角，朝向 Gap 的组边缘为 12 DIP 次级圆角（与行形状保持 4 DIP 同心差）；整列行首/行尾槽由
    `Menu` 的共享标志统一决定。
  - `TabItem`（`tab_item_visual.cpp`）画一个标签头：高 48 DIP、最小宽 90 DIP、水平内边距 16 DIP，
    `LabelLarge` 文字（选中 `Primary`、未选中 `OnSurfaceVariant`、禁用 `OnSurface` 38%）；顶部圆角
    8 DIP 的状态层与焦点环复用 `interaction_feedback.{hpp,cpp}`（悬停 8%、焦点 12%、按下 12% 与
    水波纹），焦点环内缩在标签头内。标签条与页面区的布局由 `TabControl` 的默认模板负责，
    `TabItem` 不是页面控件的视觉父级。页签区背景层 `TabBackground` 走 `TabBackgroundVisual`
    契约（`TabControl` 只给选中标签的矩形）；MD3 在自己的 `tab_background_visual.cpp` 里把选中
    指示条当作内部实现（底部 3 DIP、`Primary`、圆角 1.5 DIP，切换时用 `EmphasizedDecelerate`
    滑动/伸缩），没有指示条设计的主题包在 `paint()` 里不画即可。
  - `IconButton`（`icon_button_visual.cpp`）**自己画**容器、轮廓、状态层、水波纹与焦点环，
    图标是挂载的子元素、由子元素自己画。它因此多一条契约：`iconColor()` 给出图标实际该
    用的颜色，控件在绘制前把它写进 `VectorImage` 的 `currentColor`——图标不必自带颜色，
    也不会和容器令牌各写一套。几何（40 DIP 见方、`corner-full`）与四种样式名的令牌都在
    包里；状态层、水波纹与焦点环同样复用 `interaction_feedback.{hpp,cpp}`。
- 切换状态应当连续：控件用锚定变量 + 动画调度器实现过渡（淡入
  `StandardDecelerate`、淡出 `StandardAccelerate`），而不是依赖框架层替它记一份过渡状态。
  迁移到视觉实现后，这些锚定变量归实现所有，控件只负责转发状态（§5.9）。
- 焦点环是**设计包自己的绘制**，框架不提供"焦点环"这个外观概念：框架只跟踪"谁有焦点"
  （`isFocused()`），画不画、画成什么形状、要不要脉冲全归视觉实现。MD3 的几个实现共用
  `src/style/md3/visuals/focus_ring.hpp` 里的一组辅助（`paintFocusRing()` /
  `focusRingPulse()` / `focusRingHide()`，按 `md.comp.focus-ring` 画 `secondary` 环、静止
  3 DIP、出现时先涨到 8 DIP 再回落），但那是 MD3 包内部的复用——换一个包就换一套。
  调用方只说"沿哪条轮廓、外扩多少"（`Button`、`IconButton`、`Chip` 与 `ToggleSwitch` 都是 3.5 DIP）。
- 两个细节与主题无关，因此写在实现里也要照做：① 环用 `StrokeStyle::offset` 外扩，既不改
  几何也不做放大变换，距离场始终是解析的；② 消失必须用零时长动画接管同一通道
  （`focusRingHide()` 的做法），只把变量写成 0 停不掉还在队列里的脉冲，下一帧会被推回去，
  表现就是"焦点环有时候不会消失"。
- 按下的反馈按 MD3 各自的规格：`Button` 用形状形变（圆角收到 `medium`）+ 从按压点长出的
  水波纹（径向渐变、软边由容器轮廓裁掉）；`ToggleSwitch` 用滑块尺寸与轨道色变化。

### 5.9 控件视觉契约（`jewel/style/control_visual.hpp`）

外观不是"从框架预设的几种效果里挑一个"，而是**包提供实现类**。框架里每个会画东西的标准控件都有一个这样的契约（目前十五个，全部已由 MD3 包实现）：

```cpp
class ButtonVisual {
public:
    virtual Size measure(const ButtonView&, Size available, std::optional<Size> content) = 0;
    virtual Shape surface(const ButtonView&) const = 0;       // 命中范围与画面一致
    virtual void stateChanged(const ButtonView&) = 0;         // 状态变了：起自己的过渡
    virtual void paint(PaintContext&, const ButtonView&) = 0; // 只读状态
    virtual void pressed(const ButtonView&, Point position);  // 水波纹要从按点长出来
    virtual void released(const ButtonView&);
};

// 与 ButtonVisual 同一套分工，快照多一个 Bool。MD3 包不重复画一遍：它把快照翻成
// ButtonView（勾选 → "tonal"，未选中 → "outlined"）后整份转发给 ButtonVisual。
class ToggleButtonVisual {
public:
    virtual Size measure(const ToggleButtonView&, Size available, std::optional<Size> content) = 0;
    virtual Shape surface(const ToggleButtonView&) const = 0;
    virtual void stateChanged(const ToggleButtonView&) = 0;
    virtual void paint(PaintContext&, const ToggleButtonView&) = 0;
    virtual void pressed(const ToggleButtonView&, Point position);
    virtual void released(const ToggleButtonView&);
};

// 图标按钮：容器、状态层、轮廓与焦点环归包，图标是挂载的子元素、由它自己画。
// iconColor() 是给控件用的：它把当前样式的图标色写进 VectorImage 的 currentColor，
// 图标因此在包外面也能跟着样式名换色。
class IconButtonVisual {
public:
    virtual Size measure(const IconButtonView&, Size available, std::optional<Size> content) = 0;
    virtual Shape surface(const IconButtonView&) const = 0;
    virtual void stateChanged(const IconButtonView&) = 0;
    virtual void paint(PaintContext&, const IconButtonView&) = 0;
    virtual void pressed(const IconButtonView&, Point position);
    virtual void released(const IconButtonView&);
    virtual Color iconColor(const IconButtonView&) const = 0;
};

class ToggleSwitchVisual {
public:
    virtual Size measure(const ToggleSwitchView&, Size available) = 0;
    virtual Shape surface(const ToggleSwitchView&) const = 0;
    virtual void stateChanged(const ToggleSwitchView&) = 0;
    virtual void paint(PaintContext&, const ToggleSwitchView&) = 0;
};

class TextBoxVisual {
public:
    virtual Size measure(const TextBoxView&, Size available) = 0;
    virtual Rect contentBox(const TextBoxView&) const = 0;   // 控件按它摆光标、算滚动范围
    virtual TextStyle textStyle(const TextBoxView&, bool placeholder) const = 0;
    virtual Shape surface(const TextBoxView&) const = 0;
    virtual void stateChanged(const TextBoxView&) = 0;
    virtual void paint(PaintContext&, const TextBoxView&) = 0;
};

class TextBlockVisual {
public:
    virtual TextStyle style(const TextBlockView&) const = 0;  // 字体/行高/字距默认值/文字色
    virtual void paint(PaintContext&, const TextBlockView&, const TextLayout&) = 0;
};

class ScrollBarVisual {
public:
    virtual float thickness(const Theme&) const = 0;                     // 参与布局
    virtual ScrollBarGeometry geometry(const ScrollBarView&) const = 0;   // 轨道与滑块，控件按它命中
    virtual void stateChanged(const ScrollBarView&) = 0;
    virtual void paint(PaintContext&, const ScrollBarView&) = 0;          // 滚动条长什么样
};

class CheckBoxVisual {
public:
    virtual TextStyle labelStyle(const CheckBoxView&) const = 0;          // 标签用什么字、什么颜色
    virtual float leadingWidth(const CheckBoxView&) const = 0;            // 方框一侧占掉的横向空间
    virtual Size measure(const CheckBoxView&, Size available, Size labelSize) = 0;
    virtual Shape surface(const CheckBoxView&) const = 0;                 // 整行可点
    virtual void stateChanged(const CheckBoxView&) = 0;
    virtual void paint(PaintContext&, const CheckBoxView&, const TextLayout& label) = 0;
};

// 与 CheckBoxVisual 同一套分工：圆圈、圆点、状态层归包，分组互斥与键盘留给控件。
class RadioButtonVisual {
public:
    virtual TextStyle labelStyle(const RadioButtonView&) const = 0;
    virtual float leadingWidth(const RadioButtonView&) const = 0;
    virtual Size measure(const RadioButtonView&, Size available, Size labelSize) = 0;
    virtual Shape surface(const RadioButtonView&) const = 0;
    virtual void stateChanged(const RadioButtonView&) = 0;
    virtual void paint(PaintContext&, const RadioButtonView&, const TextLayout& label) = 0;
};

// 进度条没有交互状态：范围与取值归控件，轨道多厚、指示条怎么走、不定态怎么循环归包。
class ProgressBarVisual {
public:
    virtual float thickness(const Theme&) const = 0;                      // 参与布局
    virtual Size measure(const ProgressBarView&, Size available) = 0;
    virtual void stateChanged(const ProgressBarView&) = 0;
    virtual void paint(PaintContext&, const ProgressBarView&) = 0;
};

// 滑杆：控件用 geometry() 把指针位置换算成取值，因此"拖到哪儿就是哪个值"与画面一致。
class SliderVisual {
public:
    virtual Size measure(const SliderView&, Size available) = 0;
    virtual SliderGeometry geometry(const SliderView&) const = 0;          // 轨道 + 拇指
    virtual void stateChanged(const SliderView&) = 0;
    virtual void paint(PaintContext&, const SliderView&) = 0;
};

// 圆环进度：与进度条同一套分工，只是"条"绕成一圈。
class ProgressRingVisual {
public:
    virtual Size measure(const ProgressRingView&, Size available) = 0;
    virtual void stateChanged(const ProgressRingView&) = 0;
    virtual void paint(PaintContext&, const ProgressRingView&) = 0;
};

// 卡片：纯容器，没有状态组；stateChanged 是留给将来过渡的空钩子。
class CardVisual {
public:
    virtual Size measure(const CardView&, Size available, std::optional<Size> content) = 0;
    virtual void stateChanged(const CardView&) = 0;
    virtual void paint(PaintContext&, const CardView&) = 0;
};

// 芯片：与 ButtonVisual 同一套分工，快照多一个 checked（筛选芯片的选中态）。
// MD3 包自己画容器、轮廓与对勾，但状态层/水波纹/焦点环与按钮共用
// `interaction_feedback.{hpp,cpp}`，不重复一遍令牌数学。
class ChipVisual {
public:
    virtual Size measure(const ChipView&, Size available, std::optional<Size> content) = 0;
    virtual Shape surface(const ChipView&) const = 0;
    virtual void stateChanged(const ChipView&) = 0;
    virtual void paint(PaintContext&, const ChipView&) = 0;
    virtual void pressed(const ChipView&, Point position);
    virtual void released(const ChipView&);
};

// 分段按钮：快照带标签列表与"选中 / 悬停 / 按下"三个下标（带下标的组合不是枚举能
// 列出的状态）。segmentAt() 把指针位置换成分段，命中与画面因此只有一份几何。
class SegmentedButtonVisual {
public:
    virtual Size measure(const SegmentedButtonView&, Size available) = 0;
    virtual Shape surface(const SegmentedButtonView&) const = 0;
    virtual void stateChanged(const SegmentedButtonView&) = 0;
    virtual void paint(PaintContext&, const SegmentedButtonView&) = 0;
    virtual void pressed(const SegmentedButtonView&, Point position);
    virtual void released(const SegmentedButtonView&);
    virtual int segmentAt(const SegmentedButtonView&, Point position) const = 0;
};

std::unique_ptr<ButtonVisual> createButtonVisual(VisualHost& host);   // 以及其余十四个
```

- **控件负责语义**：用户做了什么、这算什么状态（`VisualStateManager` 的状态组）、命中
  范围、焦点与键盘、点击/切换/回调、编辑与撤销。
- **实现负责外观**：画什么、什么顺序、用什么令牌、过渡多长、要不要水波纹/形变/描边——
  全在包里，没有枚举、没有效果开关，也没有"只有框架预设的几种外观"这一说。第三方包直接
  实现这些接口，想画什么都行。**循环动画也是包的事**：进度条的不定态就是包里自己起的一段
  `.forever()` 动画（`host_.animateVisual(...)`，通道绑在它自己的锚定变量上），框架只提供
  时钟与"开始时唤醒帧驱动"，不知道"转圈"是什么意思。
- **样式名也归包**：控件的 `variant("outlined")` 只是一个字符串，框架不认识任何具体名字，
  包自己解释（MD3 包认识 `"filled"`/`"tonal"`/`"outlined"`/`"text"`/`"elevated"`，文本框
  认识 `"filled"`/`"outlined"`，卡片认识 `"filled"`/`"elevated"`/`"outlined"`）。空字符串与不认识的名字落到包的默认样式，因此名字写错
  最多是"长得不像想要的"，不会画不出东西。这条是刻意的：一旦框架用枚举列出"可以有哪些
  外观"，就等于替所有主题做了决定。
- `*View` 只装"控件知道而实现不知道"的东西：主题、文本与编辑状态、几何、样式名、交互
  状态。编辑类的视图额外带一个"按宽度取排版"的访问器，因为排版缓存归控件（它还要用同一
  份布局做命中测试），而折行宽度取决于实现自己的内边距。
- `VisualHost` 回给实现三样能力，避免实现依赖 `jewel_ui`：`animateVisual()`（句柄由控件
  保管）、`createAnimatedValue()`（值变即重绘的锚定变量）、`resolveVisual*()`（按令牌合并
  `background()` 等显式外观属性）。合并规则只有一处实现（`Control` 自己实现这个接口，因此
  每个控件都自动具备），实现不会因为"读不到属性"而让覆盖失效。
- 选择在编译期：这些工厂函数都由选中的视觉实现目标提供，`jewel_ui` 只链接选中的那一个。
- **标准图标**：框架内置语义图标（`style::StandardIcon`，当前 191 枚）通过
  `style::standardIcon<StandardIcon::X>()` 按需取用，返回 24×24 的 `SvgDocument`
  （`currentColor` 由使用处按内容色解析，2 DIP 圆头描边）。图标数据取自 Lucide 1.94.0
  的精选子集，SVG 与许可文本位于仓库 `third_party/lucide`；`tools/generate_standard_icons.py`
  为每枚图标生成独立源文件和模板显式特化。未引用的图标不会被静态库链接进最终产物，
  因此应用只按实际使用的枚举项付出体积；未知枚举值走主模板并返回空文档。控件（如文本框
  默认右键菜单）只认语义、不内嵌 SVG；运行期按变量查表会破坏按需裁剪，因此公开 API
  只保留编译期模板入口。

### 5.6 动效

| Token | 时长 | 曲线（近似） |
| --- | --- | --- |
| Emphasized | 500 ms | cubic-bezier(0.2, 0.0, 0.0, 1.0) |
| EmphasizedDecelerate | 400 ms | cubic-bezier(0.05, 0.7, 0.1, 1.0) |
| EmphasizedAccelerate | 200 ms | cubic-bezier(0.3, 0.0, 0.8, 0.15) |
| Standard | 300 ms | cubic-bezier(0.2, 0.0, 0.0, 1.0) |
| StandardDecelerate | 250 ms | cubic-bezier(0.0, 0.0, 0.0, 1.0) |
| StandardAccelerate | 200 ms | cubic-bezier(0.3, 0.0, 1.0, 1.0) |
| Linear | 200 ms | linear |

- 动效 token 映射到动画系统（分册 05）；布局动画与合成器动画使用同一时长/曲线。
- 系统"减弱动效"开启时，`Theme::withMotionScale(0)` 将时长缩为 0（或仅保留淡入淡出）。

### 5.7 组件映射

| 组件 | MD3 形态 | 关键 token |
| --- | --- | --- |
| Button | Filled / Tonal / Outlined / Text / Elevated | Full 形状、LabelLarge、Primary 角色、状态层 |
| ToggleButton | 转发给按钮的 Outlined / Tonal 两个样式名 | Full 形状、LabelLarge、SecondaryContainer、Outline |
| IconButton | Standard / Filled / Tonal / Outlined（可选中） | Full / Medium 形状、24 DIP 图标、Primary、SecondaryContainer、Outline |
| FAB | Small / Regular / Large / Extended | Small 40×40 圆角 12 / 图标 24；Regular 56×56 圆角 16 / 图标 24；Large 96×96 圆角 28 / 图标 36；Extended 高 56、最小宽 80、圆角 16、leading 16 / trailing 20 / 间距 12、LabelLarge；默认 PrimaryContainer + OnPrimaryContainer，另有 SecondaryContainer / TertiaryContainer / SurfaceContainerHigh；Elevation 3（悬停 4、按下 3）、状态层 8/12/12%、3.5 DIP 焦点环（见 05-ui §7.1.19） |
| Badge | Small / Large（可附着） | Small 6×6 圆角 3；Large 高 16、最小宽 16、最大宽 34、左右 4 DIP、LabelSmall、圆角 8；Error 容器 + OnError 标签；附加属性 `Badge::textProperty()` / `anchorProperty()` / `offsetXProperty()` / `offsetYProperty()` 配置，徽标中心落在 `BadgeAnchor` 选定方位（默认右上角，可溢出控件边界），任意 Control 在前景层绘制（见 05-ui §7.1.20） |
| TitleBar | 自绘窗口标题栏（MD3 表面令牌） | 高 48 DIP、SurfaceContainer 底 + 1 DIP OutlineVariant 分隔线、TitleMedium OnSurface 标题（左 16 / 右 8、单行省略）；系统按钮 46×48、16 DIP 标准图标（Minimize / Maximize / Restore / Close）、悬停 8% 状态层 + 按下 12% 水波纹、关闭悬停 Error 容器 + OnError 图标；标题为空跟随 `Window::title()`，动作转给 `Window` 的拖动/最大化/最小化/关闭/系统菜单（见 05-ui §7.1.21） |
| Card | Elevated / Filled / Outlined | Medium 形状、SurfaceContainer、Elevation 1 |
| TextField | Filled / Outlined | Small 形状、BodyLarge、Outline |
| SearchBox | Filled / Outlined：胶囊容器 + 前置搜索图标 + 尾部清除按钮 | 高 56 DIP、最小自然宽 240、Full 形状、SurfaceContainerHigh（描边变体透明 + 1 DIP Outline）；左右各 52 DIP 留白、24 DIP Search/Close 标准图标、40 DIP 清除圆钮；容器与清除按钮各自的状态层/水波纹与 3.5 DIP 焦点环；内嵌 `"bare"` TextBox 只画正文（见 05-ui §7.1.23） |
| ComboBox | Filled / Outlined（Exposed dropdown） | 与 TextField 同一外壳、BodyLarge、Outline / OnSurfaceVariant 箭头 |
| Checkbox / Radio | 标准 | ExtraSmall/Full、Primary、状态层 |
| Switch | 标准 | Full、Primary、Outline |
| Slider | 标准 | Full、Primary、状态层 |
| RangeSlider | 双拇指范围 | 与 Slider 同度量；两拇指之间 `Primary`、其余 `SecondaryContainer`、逐拇指状态层、焦点环跟随活动拇指 |
| NumberBox | Filled / Outlined：文本框 + 右侧步进列 | 与 TextField 同外壳与令牌；步进列 32 DIP + 2 DIP 缝、ExtraSmall 形状、`OutlineVariant` 分隔线、`OnSurfaceVariant` 2 DIP 折线箭头、逐半状态层 |
| TabControl / TabItem | Primary tabs：标签条 + 1 DIP 分隔线 + 页面区 | 标签高 48、最小宽 90；LabelLarge、选中 Primary / 未选中 OnSurfaceVariant、底部 3 DIP 指示条（切换滑动）、ExtraSmall/Small 状态层与焦点环 |
| Progress | Linear / Circular | Primary、SurfaceContainerHighest |
| Dialog | Basic / Full-screen | ExtraLarge 形状、SurfaceContainerHigh、Elevation 3 |
| Snackbar | 标准（底部非模态 overlay） | ExtraSmall 4 DIP 形状、InverseSurface、elevation 3 阴影；BodyMedium InverseOnSurface（最多两行）、LabelLarge InversePrimary 动作、24 DIP InverseOnSurface 关闭图标；单行 48 / 双行 68 DIP、底距 16 DIP、宽 344..672 DIP（窄宿主铺满减 32）；状态层 hover 8% / focus 10% / pressed 10%、3.5 DIP 焦点环；`StandardDecelerate` 淡入上滑 / `StandardAccelerate` 淡出；存留由 SnackbarService 管理：带动作不自动收起、短消息 4 s、长消息 10 s、手动关闭入口始终可用 |
| NavigationBar / Rail / Drawer | 标准 | SurfaceContainer、SecondaryContainer |
| TopAppBar | Small / Medium / Large | Surface、OnSurface、TitleLarge |
| Menu / MenuItem / Tooltip | Vertical（标准） | 菜单卡片 Large 16 / Medium 12 形状、SurfaceContainerLow、elevation 2；菜单项 LabelLarge、20 DIP 图标槽、TertiaryContainer 选中药丸、3 DIP Secondary 焦点环；`Gap` 分组为多张独立卡片、组间 2 DIP；Tooltip 仍用 InverseSurface 与两层 SDF 阴影；触发条件/位置/显示延迟/驻留时间由 `TooltipService` 附加属性配置，默认悬停 600 ms（见 05-ui §7.1.18、§12.2.4） |
| Chip | Assist / Filter | Small 形状、OutlineVariant、Surface、SecondaryContainer |
| SegmentedButton | Single-select | Full 形状（仅外沿）、Outline、Surface、SecondaryContainer |
| SplitButton | Filled / Tonal / Outlined / Elevated | Full 外角 + ExtraSmall↔Medium 内角、2 DIP 缝、48 DIP 下拉段、LabelLarge、与 Button 同组令牌 |
| SplitView | 侧边面板 + 内容区 | SurfaceContainerLow 面板、内缘 1 DIP OutlineVariant 分隔线；浮层打开时 level1 抬升 + Scrim 32% 遮罩随打开进度淡入；开合按 StandardDecelerate / StandardAccelerate 滑动面板宽度；默认面板宽 320 / 窄栏 48 DIP（见 05-ui §7.1.22） |
| NavigationView | 自适应侧边导航 + 顶部横向导航 + 内容区（Left / LeftCompact / LeftMinimal / Top / Auto） | Surface 内容底、SurfaceContainerLow 面板 + 内缘 1 DIP OutlineVariant（侧栏右缘、顶部条底缘）；浮层 level1 阴影 + 32% Scrim；`NavigationItem` 独立外观：展开为 Full 药丸 + SecondaryContainer 选中 + 24 DIP 图标，收起为 40×32 指示器；单一开合按钮随形态调整位置；顶部条横向排布并在放不下时提供 MoreHorizontal 溢出菜单；SearchBox 内嵌展开面板；默认面板宽 320 / 窄栏 48 DIP / 顶部条最小高 48 DIP，Auto 阈值 1000/640（见 05-ui §7.1.24） |
| Expander | 可展开容器（Down / Up） | 标题行 56 DIP、内容区四边 16 DIP；SurfaceContainerLow 容器 + 1 DIP OutlineVariant 边框、Medium 圆角；TitleMedium OnSurface 标题 + 右侧 24 DIP 旋转描边 chevron；展开分隔线 1 DIP OutlineVariant；标题状态层 hover 8% / focus 12%、水波纹、3.5 DIP 焦点环；禁用容器 4% / 边框 12% / 内容 38%（见 05-ui §7.1.25） |
| TreeView / TreeViewItem | 层级树（展开/收起、单选/多选/不可选） | 行高 56 / 两行 72 DIP、左右 16 DIP、每级缩进 24 DIP；箭头槽 24 + 间隙 8、可选 24 DIP 图标 + 间隙 12；BodyLarge 标题、BodyMedium 辅助、BodySmall 尾部；箭头 2 DIP 圆头折线随 reveal 从朝右转到朝下；选中行左右内缩 12 DIP 的 Full 药丸 SecondaryContainer + OnSecondaryContainer；交互状态层 hover 8% / focus 12% 与水波纹沿药丸；禁用内容 38% OnSurface（见 05-ui §7.1.26） |

### 5.8 窗口与材质

- 默认 `WindowBackdrop::Auto` 解析为 `None`：窗口内容使用 `Surface` 填充，符合 MD3 的 tonal surface 语义。
- 可选 `Mica`/`Acrylic`/`Tabbed` 由应用显式开启；Win11 22H2+ 走 DWM 系统背景，Win10 回退 `None` 并保留 `Surface` 填充。
- `Transparent` 仅用于分层/无边框窗口，需配合 `WindowMode::Borderless`；不保证 Win10 逐像素透明。
- 阴影/圆角由 DWM 或自绘 SDF 提供；MD3 默认使用系统窗口圆角/阴影。

**窗口材质与控件材质是两件事**，分工如下：

| 层 | 谁负责 | 表达 |
| --- | --- | --- |
| 窗口背景 | `WindowBackdrop`（DWM 系统材质） | `theme.windowBackdrop()`，由平台层交给 `DwmSetWindowAttribute` |
| 控件表面 | `SurfaceMaterial`（自绘材质） | `theme.surfaceBrush(role)`，控件自己填 |
| 表面色调 | `ElevationStyle`（tonal surface） | `theme.elevation(level).surface`，纯色回退与 MD3 tonal |
| 控件阴影 | `ElevationStyle`（SDF 阴影） | `Control::elevation(level)` → `ElevationStyle::toShadow()`，`Level0` 无阴影 |

因此"MD3 包"把 `surfaceMaterials` 全部留空（表面是平的 tonal 色），"Fluent 2 包"给
`Surface`/`SurfaceContainer*` 写 `Acrylic`（标题栏、flyout 用亚克力）或 `Acrylic + noiseOpacity 0`
（Mica 观感），同时保留 `defaultBackdrop = Mica` 让窗口本身也有系统材质。两者不冲突：
系统材质负责窗口之外的世界，`surfaceBrush()` 负责窗口内部的层叠。

---

## 6. 替代设计语言：Fluent 2（fd2）

`fluent2`（别名 `fd2`）展示同一套 token/模板契约如何表达另一种视觉语言。

> 注：本文按 **Fluent Design 2** 理解 `fd2`。若 `fd2` 指其他设计规范，token/模板契约不变，仅替换该包的实现与映射表。

### 6.1 Token 映射

| Token | Fluent 2 实现 |
| --- | --- |
| ColorRole | 映射到 Fluent 的 background/layer/stroke/accent/text 语义色 |
| TypeScale | Segoe UI Variable；Caption 12、Body 14、BodyStrong 14/600、Subtitle 20、Title 28、Display 40；CJK/emoji 走回退链 |
| ShapeScale | Small 4、Medium 8、Large 12；控件默认 4 |
| Elevation | 阴影 2/4/8/16；焦点为 2 px 描边而非阴影 |
| StateLayer | Hover/Pressed 使用 subtle fill；Focus 使用 2 px accent 描边 |
| MotionToken | Fluent accelerate/decelerate/standard 曲线；150/200/300 ms |
| Density | 4 px 网格；控件高度 32 px |
| surfaceMaterials | `Surface` = Acrylic（blur 30、tint 0.7、noise 0.03）；`SurfaceContainer*` = Mica（同配方 `noiseOpacity 0`） |
| defaultBackdrop | `Mica`（Win11 22H2+）；不支持时回退纯色 |
| IconStyle | Fluent 线性/填充图标，1.5 px 描边 |

### 6.2 组件差异

- Button：默认 subtle 背景 + 1 px stroke；主按钮使用 accent 填充。
- TextBox：底部 accent 下划线；焦点时显示 2 px 焦点线。
- ToggleSwitch：胶囊轨道 + 圆形滑块，使用 accent。
- NavigationView：左侧导航 + Mica 背景。
- Dialog：8 px 圆角 + 阴影 + 半透明遮罩。
- 所有控件继续使用同一 `Button`/`TextBox` 等逻辑控件，仅模板不同。

### 6.3 选择

```powershell
cmake --preset windows-msvc-release -DJEWEL_DESIGN=fluent2   # 或 fd2
```

- `WindowBackdrop::Auto` 解析为 `Mica`；Win11 build 22621+ 生效，否则回退 `None`/纯色。
- Fluent 2 的 Mica/Acrylic 与分册 03 的背景捕获路径一致。

---

## 7. 控件模板契约

### 7.1 逻辑控件与模板

- 标准控件（Button、TextBox、ScrollViewer 等）是**逻辑控件**：状态、事件、无障碍、布局语义稳定。
- 视觉树由设计语言包的**模板**提供；模板是普通 `Element`。
- 模板部件通过名称查找：`PART_Content`、`PART_Thumb`、`PART_Track`、`PART_FocusVisual` 等。
- 模板可声明变体（Filled/Tonal/Outlined/Text；Primary/Secondary 等），由控件属性选择。

### 7.2 模板选择

- 设计包提供每个标准控件的默认模板。
- 用户可通过 `Control::templateOverride`（实例）或 `TemplateRegistry`（类型 + key）覆盖默认模板；优先级与契约见分册 09。
- 用户模板仍使用设计语言 token，因此切换 DesignPack 时保持语义一致。

设计包内部使用编译期模板提供者：

```cpp
template <class Control>
struct TemplateProvider;                    // 设计包特化

template <>
struct TemplateProvider<Button> {
    static Element build(const Button& button, const Theme& theme);
};
```

- `TemplateProvider<T>` 在编译期绑定到当前 DesignPack，零虚调用。
- 公开的用户模板类型是 `jewel::ControlTemplate`（运行时可构造、类型擦除），框架把两者统一到同一模板解析流程。

### 7.3 视觉状态

- 设计包为每个交互状态提供参考表现（颜色/半透明叠加/描边/阴影/动画），由控件自己实现。
- 多组正交状态（悬停 × 聚焦 × 勾选）用 `VisualStateManager` 表达（分册 05 §10.4）：
  每组一个枚举，控件主动 `goToState()`，过渡时长与曲线取 `MotionToken`。
- 交互反馈与焦点环必须在浅色/深色/高对比度下均可见。
- 没有 `VisualStateManager`：模板只描述结构，不声明状态组（分册 09 §3.7）。

### 7.4 自定义控件

- 自定义控件默认不参与设计包模板；应使用 `theme()` 的 token 绘制。
- 若需要可替换外观，可声明 `ControlTemplate<MyControl>` 并在设计包中特化。
- 自定义控件不得硬编码颜色/圆角/字体；必须提供 token 回退。

---

## 8. 无硬编码规则与验证

### 8.1 规则

1. `src/ui`、`src/style` 中禁止出现十六进制颜色、硬编码字体、硬编码动效时长；圆角/间距优先 tokens，允许 4dp 网格与控件内部比例常量。
2. 控件通过 `theme()` 获取 token；模板通过 `Theme` 参数获取。
3. 例外必须标注 `// style-token-exempt: <reason>`，并在评审中说明。
4. 新控件必须提供 token 映射测试与 Golden 图。

### 8.2 CI 检查

- `tools/check_style_tokens`：扫描源码中的颜色字面量、魔法数字、硬编码字体。
- `tests/style/token_coverage`：每个 `ColorRole` 在 Light/Dark/HighContrast 均有值；每个 `TypeScale`/`ShapeScale`/`ElevationLevel`/`MotionToken` 均有定义。
- 对比度测试：正文/大字号/图形满足 WCAG AA。
- Golden：每个设计包 × Light/Dark × 100%/150%/200% DPI。
- 模板快照：标准控件在 Normal/Hover/Pressed/Focused/Disabled 下的视觉树快照。

---

## 9. 运行时主题

### 9.1 模式

- `ThemeMode::Light/Dark/System`；`System` 跟随平台（分册 06）。
- 高对比度：平台高对比度开启时强制使用 `highContrast` scheme，覆盖应用自定义颜色。
- 对比度级别：`ContrastLevel::Standard/Medium/High`；设计包可提供对应变体。

### 9.2 强调色与动态色

- 平台提供系统强调色（Windows：DWM/UISettings）；`Theme::withAccent` 生成派生 scheme。
- MD3 默认 baseline；应用可显式开启 dynamic color（从强调色生成 tonal palette）。
- Fluent2 直接使用系统强调色作为 accent。
- 动态色算法在内部实现（HCT/ tonal palette 可后续），不引入第三方。

### 9.3 主题切换

```text
系统/应用切换主题
  → 解析新 Theme 快照
  → 版本号 +1
  → 控件视觉失效
  → 画刷/交互反馈过渡（颜色通道）
  → 不重建控件结构
```

- 主题切换是 UI 线程操作；后台线程只更新 `Property`/`ThemeMode`。
- 切换期间保持布局稳定；字体变化仅影响文本测量，必要时重新布局。

### 9.4 减弱动效与密度

- 系统减弱动效：`withMotionScale(0)`；保留必要的透明度过渡。
- 密度：`Theme::density()` 返回缩放系数；控件使用 `density` 调整高度/间距。
- MD3 密度范围 -3..0；Fluent2 提供 comfortable/compact 两档。

---

## 10. 自定义设计语言包

### 10.1 实现

```cpp
namespace mydesign {

struct Design {
    static constexpr std::string_view name() { return "mydesign"; }
    static const style::DesignTokens& tokens();

    static Element buildTemplate(const Button& button, const Theme& theme);
    static Element buildTemplate(const TextBox& textBox, const Theme& theme);
    // ... 其他标准控件
};

} // namespace mydesign
```

包在 `tokens()` 里描述材质，而不是把颜色表变成画刷表：

```cpp
// 从一个已有的包出发，复制一份再改：token 表是不可变约定，包各自持有一份。
style::DesignTokens tokens = style::md3::Design::tokens();
tokens.name = "mydesign";

// 标题栏/flyout 用亚克力，层叠面板用 Mica（同配方去掉噪点）。
style::SurfaceMaterial acrylic;
acrylic.kind = style::MaterialKind::Acrylic;
acrylic.blurRadius = 24.0f;
acrylic.tintOpacity = 0.72f;
tokens.surfaceMaterials[style::ColorRole::Surface] = acrylic;

style::SurfaceMaterial mica = acrylic;
mica.noiseOpacity = 0.0f;
tokens.surfaceMaterials[style::ColorRole::SurfaceContainerHigh] = mica;

// 控件侧：表面填充用 surfaceBrush，文字用 brush。
ctx.fill(shape, theme.surfaceBrush(ColorRole::SurfaceContainerHigh));
ctx.drawText(layout, origin, theme.brush(ColorRole::OnSurface));
```

材质的 tint 取该角色在当前 scheme 下的颜色，因此强调色、深色模式、elevation tint 自动跟随，
不需要为每种组合再写一份配方；`withContrast(High)` 会把它强制回纯色。

要求：

- 实现完整 token 表（Light/Dark/HighContrast）。
- 覆盖全部标准控件模板，或从 MD3 模板派生并覆盖差异。
- 实现全部标准控件的视觉契约（`createButtonVisual()` 等，§5.9）：这是"长什么样、怎么动"
  唯一的落点，包不能只给 token 就指望控件还留着 MD3 的绘制代码。
- 提供图标风格与默认材质；不得依赖未公开内部头。
- 通过 token 覆盖、Golden、对比度、DPI 测试。

### 10.2 CMake 接入

```cmake
add_library(my_style STATIC src/design.cpp src/templates.cpp)
target_link_libraries(my_style PUBLIC JewelUI::style_api)
target_include_directories(my_style PUBLIC include)
target_compile_features(my_style PUBLIC cxx_std_20)

# 视觉实现是独立目标：它要用 Theme 与 PaintContext，但不能反向依赖 jewel_ui。
add_library(my_style_visuals STATIC src/visuals/button_visual.cpp)
target_link_libraries(my_style_visuals PUBLIC JewelUI::style_api JewelUI::paint)
```

```powershell
cmake --preset windows-msvc-release -DJEWEL_DESIGN=custom -DJEWEL_DESIGN_TARGET=my_style
# 视觉实现目标名不符合 `<target>_visuals` 时才需要显式指定：
cmake --preset windows-msvc-release -DJEWEL_DESIGN=custom -DJEWEL_DESIGN_TARGET=my_style `
  -DJEWEL_DESIGN_VISUALS_TARGET=my_style_visuals
```

生成头将包含 `<mydesign/design.hpp>` 并设置 `ActiveDesign = mydesign::Design`。换设计语言
（token + 视觉实现）因此是一条 configure 命令，不需要改任何控件代码。

### 10.3 版本与兼容

- `JEWEL_DESIGN_API_VERSION` 与 JewelUI 主版本同步；token 只增不减。
- 自定义包需声明支持的设计 API 版本；不兼容时编译期报错。
- 多包构建下，包名必须唯一；运行时选择失败回退默认包并记录诊断。

---

## 11. 与其他子系统的关系

| 子系统 | 关系 |
| --- | --- |
| 图形/画刷（02） | token 解析为 `Brush`；交互反馈/阴影是画刷与 SDF 效果的组合 |
| 渲染/合成（03） | 阴影 = SDF 外扩 + 模糊；交互反馈 = 控件自己叠的半透明画刷；系统 Mica/Acrylic = DWM 合成；内容内 Acrylic = 背景捕获 |
| 文本（04） | `TypeStyle` 转为 `TextStyle`；字体族/字号/行高来自 token |
| 动画（05） | `MotionSpec` 转为时间线与缓动；交互反馈的过渡由控件用动画调度器播放 |
| 平台（06） | 系统主题、强调色、高对比度、减弱动效、DPI 由平台层提供 |
| 构建（07） | `JEWEL_DESIGN` 选择包；未选中的包被链接器裁剪；每包 Golden 测试 |

---

## 12. 示例

### 12.1 查询 token

```cpp
void paintCard(PaintContext& ctx, const Theme& theme) {
    const auto shape = theme.cornerRadius(style::ShapeScale::Medium);
    const auto elevation = theme.elevation(style::ElevationLevel::Level2);

    ctx.drawShadow(
        BoxShape{ .size = ctx.clipBounds().size, .corners = { shape, shape, shape, shape } },
        elevation.toShadow());
    ctx.drawShape(
        BoxShape{ .size = ctx.clipBounds().size, .corners = { shape, shape, shape, shape } },
        elevation.surface);

    const auto title = theme.typography(style::TypeScale::TitleMedium);
    // TextLayout 使用 title.font / title.size / title.lineHeight ...
}
```

### 12.2 主题覆盖

```cpp
auto theme = app.theme()
    .withAccent(Color::fromHex(0x6750A4))
    .withContrast(style::ContrastLevel::Medium)
    .withMotionScale(1.0f);

app.setTheme(theme);
```

### 12.3 自定义控件使用 token

```cpp
class Badge : public Control {
protected:
    Size measure(Size available) override {
        const auto type = theme().typography(style::TypeScale::LabelSmall);
        layout_ = TextLayout::create(text_, TextStyle{
            .font = type.font,
            .lineHeight = type.lineHeight,
            .letterSpacing = type.letterSpacing,
        }, available.width, dpiScale());

        const float density = theme().density();
        return { layout_.width() + 12.0f * density, layout_.height() + 4.0f * density };
    }
};
```

---

## 13. 验证标准

- [ ] 默认构建（`JEWEL_DESIGN=md3`）的全部标准控件使用 MD3 token 与模板。
- [ ] `JEWEL_DESIGN=fluent2`（`fd2`）构建产物不包含未选中的风格包符号（链接器 GC 验证）。
- [x] 两种风格在 Light/Dark/HighContrast 下通过 Golden 与对比度测试。
  （S4.2：MD3 三套 scheme 的 `golden.style` 与 `style.md3` 对比度断言已就位；Fluent 2 待 S4.6）
- [ ] 标准控件源码无硬编码颜色/圆角/字体/时长（lint 通过）。
- [ ] 主题切换不重建控件结构，布局稳定，颜色过渡平滑。
- [ ] 系统强调色、高对比度、减弱动效正确映射。
- [ ] 自定义风格包仅依赖公开 `style` 头即可编译、通过 Golden。
- [ ] 设计语言切换不改变控件逻辑、命中测试与线程行为。
- [ ] 多包构建下运行时选择正确，缺失包回退有诊断。
- [ ] 设计包对二进制体积的贡献可度量，未选中包为零。

---

## 14. 开放问题

1. MD3 dynamic color 的配色算法是否首版内置，还是仅支持系统强调色派生？
2. ~~是否随框架提供开源图标集，还是仅定义 IconStyle token？~~ 已落地：随框架提供按需裁剪的
   Lucide 精选子集；FD2 的 IconStyle token 差异仍待后续设计包实现。
3. 多包构建是否作为正式特性，还是仅用于设计评审/演示？
4. 自定义设计包是否需要稳定的二进制 ABI，还是仅源码级兼容？
5. Fluent 2 在 Win10 的纯色回退是否按控件模板差异化？
6. 设计 token 是否需要支持组件级扩展（例如 `Button` 专属 token），还是坚持纯语义 token？
