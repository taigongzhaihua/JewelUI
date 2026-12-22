# 02 · 图形系统：画刷、SDF、路径、SVG 与命中测试

本分册定义 JewelUI 的图形抽象与算法。核心约束：**公开 API 的所有着色只能通过 `Brush`**；**所有几何绘制最终都由 SDF（有符号距离场）求值**；**任意几何图形可组合、可布尔运算、可精确命中**。

---

## 1. 坐标、单位与颜色

### 1.1 坐标

- 布局坐标单位为 **DIP**（device-independent pixel，96 DPI 基准），`float` 精度。
- 渲染时统一乘以窗口缩放因子 `scale`（每显示器 DPI / 96）。
- 形状的 SDF 在**局部坐标**求值；实例数据携带 2×3 仿射变换（含旋转/缩放/平移）。
- 变换支持：平移、旋转、缩放、斜切、透视（透视仅用于合成层，不进入 SDF 局部空间）。
- 非均匀缩放下的 SDF：由屏幕空间导数与实例变换得到局部法向和像素方框内的精确面积覆盖率（`pixelCoverage`），斜边不会随次像素相位产生线宽起伏；描边宽度在局部空间定义。

基础值类型（全部为 DIP/局部单位，POD）：

```cpp
struct Point   { float x, y; };
struct Size    { float width, height; };
struct Rect    { float x, y, width, height; };

struct Thickness {
    float left, top, right, bottom;
    static Thickness all(float value);
    static Thickness symmetric(float horizontal, float vertical);
};

struct CornerRadii {
    float topLeft, topRight, bottomRight, bottomLeft;   // 四角独立
};

struct CornerSmoothing {
    float topLeft, topRight, bottomRight, bottomLeft;   // 0 = 圆弧，1 = 连续曲率
};
```

实现位置（M1-S1.1 起）：这些类型现在位于基础模块 `include/jewel/core/geometry.hpp`（`jewel/graphics/geometry.hpp` 转发到它），全部为可平凡复制（`std::is_trivially_copyable_v`）的值类型，带默认成员初始值与 `==`；`Thickness::all/symmetric` 与 `CornerRadii::uniform` 为 `constexpr` 工厂。`Rect::right()/bottom()` 由位置与尺寸推导，不做规范化。形状内缩与内边距、边框厚度共用 `Thickness`：结构完全相同，语义由使用者解释，不再有第二个同形类型。

公共运算（避免各层重复实现）：`Rect::isEmpty/contains/intersects/intersected/united` 与 `Thickness::shrink/grow/deflate`。`contains` 是半开区间（右/下边不含），与 scissor 和命中测试一致；`intersected` 对不相交的矩形返回零尺寸矩形；`deflate` 就是“padding 盒”。平台层（`platform/api/display.hpp`）直接使用这些类型，不再有自己的一份 `Point/Size/Rect`。

### 1.2 颜色

```cpp
struct Color {
    float r, g, b, a;                      // 线性空间、非预乘

    static Color fromSrgb(float r, float g, float b, float a = 1.0f);
    static Color fromArgb(std::uint32_t argb);      // 0xAARRGGBB，sRGB
    static Color fromHex(std::uint32_t rgb);        // 0xRRGGBB
    Color withAlpha(float alpha) const;
    Color toSrgb() const;
};
```

- 内部合成使用**线性空间 + 预乘 Alpha**。
- 8 位 sRGB 输入在加载时转换到线性；输出由 swapchain 的 sRGB 格式完成编码。

实现位置（M1-S1.1）：`include/jewel/graphics/color.hpp` + `src/graphics/color.cpp`。`Color` 存储线性、非预乘分量且**不裁剪**（HDR 允许 >1）；`premultiplied()/unpremultiplied()` 供合成使用，`toSrgb()` 只用于 8 位输出与诊断。alpha 永不参与 gamma 编码。sRGB 传递函数以 `linearFromSrgb/srgbFromLinear` 公开，渲染层算 8 位清屏色用同一曲线。
- 渐变默认在线性空间插值；可选 `GradientInterpolation::Oklab`（后续版本）。
- HDR：合成目标使用 `R16G16B16A16_SFLOAT`，最终按显示器能力输出 scRGB/sRGB。

---

## 2. 画刷 `Brush`

### 2.1 统一值语义

```cpp
struct Transform2D {
    // 列向量约定：p' = M * p
    // | m11 m21 dx |
    // | m12 m22 dy |
    // |  0   0  1  |
    float m11 = 1.0f, m12 = 0.0f;
    float m21 = 0.0f, m22 = 1.0f;
    float dx = 0.0f,  dy = 0.0f;

    static Transform2D identity();
    static Transform2D translation(Point delta);
    static Transform2D scale(float sx, float sy);       // 负值即镜像
    static Transform2D rotation(float radians);
    static Transform2D skew(float kx, float ky);
    static Transform2D reflection(bool flipX, bool flipY);
    static Transform2D around(Point pivot, Transform2D transform);

    Transform2D then(const Transform2D& next) const;    // 先 this，后 next
    bool isInvertible() const noexcept;
    float determinant() const noexcept;
    std::optional<Transform2D> inverse() const;         // 奇异矩阵返回空

    Point transformPoint(Point p) const;
    Point transformVector(Point v) const;               // 忽略平移
    Rect transformBounds(Rect r) const;                 // 变换后 AABB
};

struct TransformOrigin {
    Point normalized{0.5f, 0.5f};                       // 相对控件/形状 0..1

    static TransformOrigin topLeft();
    static TransformOrigin center();
    static TransformOrigin bottomRight();
    static TransformOrigin custom(Point normalized);
};

enum class StrokeScaling {
    ScaleWithShape,                                    // 默认：描边随几何缩放
    NonScaling,                                        // SVG 的 non-scaling-stroke
};
```

组合语义：

- `A.then(B)` 表示先应用 `A`，再应用 `B`：`(A.then(B)).transformPoint(p) == B.transformPoint(A.transformPoint(p))`。
- `around(pivot, M)` 等价于 `T(-pivot).then(M).then(T(pivot))`，用于绕中心旋转/缩放/镜像。（早期草稿写成 `T(pivot)` 在前，与 `then` 的"先 this"语义冲突，已按实现修正。）
- 镜像可用 `scale(-1, 1)` / `scale(1, -1)` 或 `reflection(flipX, flipY)`；负行列式会翻转绕数方向。
- 非均匀缩放 + 旋转/斜切构成一般仿射变换；`inverse()` 用于命中测试与局部坐标反算。
- 奇异判定：`|det| <= Transform2D::kSingularEpsilon`（1e-6）即视为退化，`inverse()` 返回空，命中测试据此直接判未命中，避免产生无穷大坐标。

```cpp
class Bitmap {
public:
    static Result<Bitmap> loadFromFile(std::string_view path);
    static Result<Bitmap> decode(std::span<const std::byte> encoded);
    Size pixelSize() const;
    bool isPremultiplied() const;
};

class Brush {
public:
    Brush() noexcept;                       // 无画刷（透明）
    static Brush none() noexcept;
    bool isNone() const noexcept;
    Brush withOpacity(float opacity) const;
    Brush transformed(const Transform2D& transform) const;

    // 内部分型：Solid / Linear / Radial / Sweep / Image / Blur / Acrylic / Custom
};

struct SolidBrush {
    Color color;
    operator Brush() const;
};

struct GradientStop {
    float offset;                           // 0..1，单调不减
    Color color;
};

enum class GradientSpread { Clamp, Repeat, Mirror };
enum class GradientInterpolation { Linear, Oklab };

struct LinearGradientBrush {
    Point start{0.0f, 0.0f};                // 相对坐标（默认 0..1）
    Point end{1.0f, 0.0f};
    std::vector<GradientStop> stops;
    GradientSpread spread = GradientSpread::Clamp;
    GradientInterpolation interpolation = GradientInterpolation::Linear;
    Transform2D transform;                  // 画刷变换（相对/绝对）
    operator Brush() const;
};

struct RadialGradientBrush {
    Point center{0.5f, 0.5f};
    Size radius{0.5f, 0.5f};                // 椭圆半径
    Point origin{0.5f, 0.5f};               // 焦点（两心径向渐变）
    std::vector<GradientStop> stops;
    GradientSpread spread = GradientSpread::Clamp;
    GradientInterpolation interpolation = GradientInterpolation::Linear;
    Transform2D transform;
    operator Brush() const;
};

struct SweepGradientBrush {
    Point center{0.5f, 0.5f};
    float startAngle = 0.0f;                // 弧度
    float endAngle = 6.2831853f;
    std::vector<GradientStop> stops;
    Transform2D transform;
    operator Brush() const;
};

enum class Stretch { None, Fill, Uniform, UniformToFill, Auto };
enum class TileMode { None, Tile, Mirror };
enum class Interpolation { Nearest, Linear, Cubic };
enum class EdgeMode { Clamp, Mirror, Wrap };

struct NineSlice {
    Thickness insets;                       // 四边不拉伸区域
};

struct ImageBrush {
    Bitmap image;                           // 图像源（唯一来源）
    Rect sourceRect{0, 0, 1, 1};            // 相对源图
    Stretch stretch = Stretch::Fill;
    TileMode tile = TileMode::None;
    NineSlice nineSlice{};                  // 可选九宫格
    Interpolation interpolation = Interpolation::Linear;
    Transform2D transform;                  // UV/贴图变换（镜像、旋转、平移）
    Brush tint = SolidBrush{Color::fromArgb(0xFFFFFFFF)};  // 乘色
    operator Brush() const;
};

struct BlurBrush {                          // 背景模糊画刷
    float radius = 16.0f;                   // DIP
    EdgeMode edge = EdgeMode::Clamp;
    operator Brush() const;
};

struct AcrylicBrush {                       // 半透明 + 背景模糊 + 单像素噪点
    Color tint{0.12f, 0.12f, 0.12f, 0.72f};
    float blurRadius = 30.0f;               // DIP
    float noiseOpacity = 0.03f;             // 0..1
    float noiseScale = 1.0f;                // 1.0 = 单设备像素噪点
    float luminosity = 0.0f;                // -1..1，背景明度修正
    float saturation = 1.0f;                // 背景饱和度修正
    EdgeMode edge = EdgeMode::Clamp;
    operator Brush() const;
};
```

规则：

- 所有绘制入口（`Widget::background`、`PaintContext::drawShape`、`TextBlock::foreground`、`Border`、`PaintContext::drawXxx`）只接受 `Brush`。
- 窗口 DWM 边框同样通过 `Brush` 暴露（`Window::borderBrush`）；平台层因 DWM 只接受 `COLORREF` 才在内部解析为纯色，公开 API 不接受 `Color` 作为着色入口。
- `Color` 仅作为画刷/主题 token 的颜色值存在，不直接出现在绘制入口；`Color` 自身的 alpha 语义由所在画刷定义。
- `ImageBrush` 是图像绘制的唯一入口：同时封装 `Bitmap`、源矩形、Stretch/Tile/九宫格、tint 与采样方式；绘制 API 只接收 brush + 目标几何，不同时传 bitmap 与 brush。
- `Stretch` 提供六种绘制结果：`Auto`（两轴均不超过目标时保持原尺寸，否则按 `Uniform` 等比缩小）、`None`（原尺寸）、`Fill`（非等比拉伸填满）、`Uniform`（等比完整放入，可留白）、`UniformToFill`（等比填满，超出裁剪）；平铺由 `TileMode::Tile` 与 `Stretch::None` 组合得到原尺寸重复。`ImageBrush` 自身的默认拉伸仍是 `Fill`（背景与九宫格依赖该默认），图片控件用位图构造时默认改用 `Stretch::Auto`。
- 具体画刷结构体隐式转换为 `Brush`；`Brush` 为不可变值句柄，可安全跨线程复制。
- `Brush` 相等性按内容比较，用于管线/材质缓存键。
- 未来新增画刷（如噪波渐变、着色器画刷）不改变公开入口签名。

### 2.2 画刷变换

- 画刷变换类型为 2.1 中的 `Transform2D`；渐变/贴图画刷支持相对（0..1）与绝对（DIP）两种坐标模式，由 `transform` 的基准决定。
- 画刷变换支持平移/缩放/旋转/斜切/镜像；`ImageBrush.transform` 对 UV/贴图坐标生效。
- 画刷变换逆变换在着色器中完成；退化矩阵将被检测并回退为纯色。

### 2.3 后端映射

| 画刷 | 材质类型 | GPU 资源 | 备注 |
| --- | --- | --- | --- |
| `SolidBrush` | 常量色 | 无 | 直接进实例数据 |
| `LinearGradientBrush` | 渐变 LUT | 渐变图集 1D | 任意 stops，插值在 LUT 生成时完成 |
| `RadialGradientBrush` | 渐变 LUT + 径向参数 | 渐变图集 | 椭圆/焦点在着色器求解 |
| `SweepGradientBrush` | 渐变 LUT + 角度 | 渐变图集 | `atan2` 映射 |
| `ImageBrush` | 贴图 | Bindless 纹理 + 采样器 | 可变采样/平铺/九宫格 |
| `BlurBrush` | 背景模糊 | 背景捕获纹理 + 两遍高斯 | 已完成（S6.4）：捕获父目标、模糊后按形状遮罩填回 |
| `AcrylicBrush` | 背景模糊 + 混色 + 噪点 | 同上 + 合成时程序化噪点 | 每设备像素一个哈希值、在 gamma 空间叠加；明度/饱和度修正与 `EdgeMode` 已接线 |
| `CustomBrush` | 内部扩展 | 自定义参数 | 不对公开 API 开放 |

渐变实现细节：

- 每个渐变的 stops 在提交时烘焙到 **渐变 LUT**（默认 512 采样，RGBA16F），存入渐变图集；实例携带 `lutOffset` 与 `lutCount`。
- 渐变变换在 LUT 采样前应用于局部坐标；`Spread` 通过 LUT 索引回绕/镜像实现，避免额外分支。
- 单色渐变退化为 `SolidBrush`；`stops` 为空时透明。
- 亚克力/模糊画刷依赖合成器层序：只能作用于"位于其下方"的内容（见分册 03）。

### 2.4 画刷与透明度

- `Brush::withOpacity` 在线性空间乘 alpha；预乘在着色器输出前完成。
- 图层透明度与画刷 alpha 相乘；嵌套图层透明度不重复预乘。
- 透明像素不写入深度（2D 无深度），但参与混合排序。

### 2.5 当前实现范围（M1-S1.2 / S1.4 上屏部分）

| 能力 | 已实现 | 待补齐 |
| --- | --- | --- |
| `Brush` 载体 | `shared_ptr<const Data>` 类型擦除，不可变、拷贝共享载荷；`type()/asSolid()/asLinearGradient()/asRadialGradient()/asSweepGradient()/asImage()/asBlur()/asAcrylic()` | `CustomBrush`（内部扩展，暂不对公开 API 开放） |
| 相等与缓存键 | 内容相等（`opacity` + 载荷逐字段）+ `hash()`，可直接作为材质/管线缓存键 | 与 LUT 图集槽位绑定 |
| `withOpacity` | 统一存于 `Data::opacity`（0..1，逐次相乘并裁剪），由合成阶段统一乘到 alpha | 着色器内预乘 |
| `transformed` | 渐变/贴图画刷按 `transform.then(T)` 叠加；纯色与背景画刷不受影响 | 着色器中的逆变换（S1.4 渲染时凡渐变画刷变换非单位矩阵即降级为第一个停止色） |
| 退化变换 | `hasDegenerateTransform()` 检测 `|det| <= 1e-6`；着色阶段的纯色回退随材质系统落地 | 绘制时回退 |
| 渐变规范化 | 构建 `Brush` 时排序、裁剪到 0..1、强制单调不减；空 stops → `none()`，单色/等色 stops → `SolidBrush` | LUT 烘焙（512×RGBA16F） |
| 渐变上屏 | 停止 ≤4 个时原样上传；更多停止按 0、1/3、2/3、1 重采样为 4 个（S1.4；误差仅出现在多停止渐变，LUT 落地后取消该限制）；`spread` 的 Clamp/Repeat/Mirror 在片元中求值 | 高精度 LUT 采样、Oklab 插值 |
| `Bitmap` | 不可变 RGBA8 像素句柄，`fromPixels/pixelSize/pixels/isPremultiplied`；相等与哈希按**共享缓冲身份**（即上传缓存键）；`loadFromFile/decode` 经内部平台解码接口实现（Windows 走 WIC，输出统一为直通 RGBA8） | 图集打包、mip 生成、HDR 图像、异步解码 lane |
| `ImageBrush` | 源矩形越界自动裁剪、Stretch/Tile/九宫格/采样方式/tint/UV 变换参与相等与哈希 | 图集打包、采样器状态对象 |

实现约定：

- **每个画刷结构体必须定义 `operator==`**：`std::variant` 比较各分型时会调用它；缺失时编译器会退而使用 `operator Brush()`，导致 Brush 比较无限递归（S1.2 已踩过并修复）。头文件里对此有注释提醒。
- **`Brush::flatColor()` 是唯一的"单色投影"规则**：纯色返回自身颜色，渐变返回第一个停止色，需要绑定资源或无数可画的画刷（`ImageBrush`/`BlurBrush`/`AcrylicBrush`/`none()`）返回 `std::nullopt`。只有单色能力的下游（字形运行、单色 tint）必须走它，不要各自 `type()` 分支——那正是重复实现的来源。
- 公开头只依赖标准库与自身头文件；`Bitmap` 不含任何解码器类型。
- 绘制入口只接受 `Brush`：`Color` 不能隐式转换为 `Brush`，`SolidBrush`/`ImageBrush` 等可以（有编译期断言守护）。

---

## 3. SDF 形状系统

### 3.1 统一接口

几何只有**一族写法**：值结构体 + `operator Shape()`，与画刷的 `SolidBrush → Brush`
完全同构。`Shape` 是唯一的几何货币——命中、裁剪、绘制只认它，渲染层也只为它生成实例。

#### 3.1.1 几何家族与命名

| 本框架 | WPF 对应 | 说明 |
| --- | --- | --- |
| `Shape` | `Geometry`（基类概念） | 唯一几何货币：不可变句柄，可命中、可转路径 |
| `BoxShape` | `RectangleGeometry` + `Rectangle` | 四角/四边独立的圆角矩形（3.2） |
| `EllipseShape` | `EllipseGeometry` + `Ellipse` | 椭圆 |
| `PolygonShape` | 直边 `PathGeometry` | 顶点列表 + `FillRule` |
| `PathShape` | `PathGeometry` + `PathFigure` + segment | **唯一公开的任意轮廓写法**：声明式图形列表，或 `parse("M … L … Z")` |
| `GroupShape`、`operator\| & - ^` | `CombinedGeometry` | 布尔组合（3.6） |
| `Path` | `StreamGeometry` | **派生几何**：只由 `PathShape`、`Shape::toPath()`、布尔、描边展开产生，不由使用方手写 |
| `Border`（`shape(Shape)`） | `Path` / `Shape` 控件 | 唯一画几何的控件，不另设形状控件族 |

命名规则由此确定：不存在 `Geometry` 基类、不存在 `RectangleGeometry`、也不存在
`shapes::Rectangle/Ellipse/Line/Polyline/Polygon/Path` 六个控件；WPF 那六种形状在本
框架里是「`Shape` 值 + 一个能画 `Shape` 的控件」。

#### 3.1.2 三条硬约束

1. **每个几何三件齐备**：`contains`/`distance`（CPU 命中）、`toPath()`（扁平轮廓）、
   `describeShape` 分支（能解析时的渲染快路径）。缺一即等于「能命中但画不出来」，
   不允许合入。
2. **渲染层没有「不支持」**：解析快路径覆盖盒、椭圆、凸多边形；其余形状（布尔组合、
   凹多边形、`PathShape`）一律经 `Shape::toPath()` 烘焙距离场贴图。命中的几何与
   绘制的几何因此永远是同一份数据。
3. **几何只由值结构体与 `parse` 构造**：`PathShape` 是声明的入口，`Path` 是结果。
   内部累加器 `detail::PathBuilder` 不进入公开接口。

#### 3.1.3 `Shape`：唯一几何货币

```cpp
enum class FillRule { NonZero, EvenOdd };
enum class BooleanOp { Union, Intersect, Subtract, Exclude };

class Shape {
public:
    Shape() noexcept;                        // 空形状
    bool isEmpty() const noexcept;
    Rect bounds() const noexcept;

    bool contains(Point p) const;            // 精确内点判定
    float distance(Point p) const;           // 有符号距离（局部坐标，内侧为负）

    Path toPath() const;                     // 扁平轮廓：渲染回退与布尔共用

    Shape transformed(const Transform2D&) const;

    // 布尔组合（返回新 Shape）
    Shape operator|(const Shape& other) const;   // 并
    Shape operator&(const Shape& other) const;   // 交
    Shape operator-(const Shape& other) const;   // 差
    Shape operator^(const Shape& other) const;   // 异或
};
```

#### 3.1.4 值结构体与派生路径

```cpp
struct BoxShape {
    Size size;
    CornerRadii corners{};                   // 四个角独立半径
    CornerSmoothing smoothing{};             // 四个角独立平滑度 0..1
    Thickness edgeInsets{};                  // 四边独立内缩，允许非对称四边形
    operator Shape() const;
};

struct EllipseShape {
    Rect bounds;                             // 支持椭圆（非等比半径）
    operator Shape() const;
};

struct PolygonShape {
    std::vector<Point> points;
    FillRule fillRule = FillRule::NonZero;
    operator Shape() const;
};

struct PathShape {                           // 等价 WPF 的 PathGeometry
    std::vector<PathFigure> figures;         // 起点 + 线段 + 是否闭合
    FillRule fillRule = FillRule::NonZero;

    bool isEmpty() const noexcept;
    Path toPath() const;                     // 派生：扁平化为 Path
    operator Shape() const;                  // 直接当形状用
    static Result<PathShape> parse(std::string_view data);  // 等价 Geometry.Parse
};

struct GroupShape {                          // 布尔表达式树
    Shape a, b;
    BooleanOp op;                            // Union / Intersect / Subtract / Exclude
    operator Shape() const;
};
```

七种线段（与 WPF 同名）：`LineSegment`、`PolyLineSegment`、
`QuadraticBezierSegment`、`PolyQuadraticBezierSegment`、`BezierSegment`、
`PolyBezierSegment`、`ArcSegment`（+ `SweepDirection`）。

派生几何 `Path`（不可变、可跨线程共享）：

```cpp
class Path {
public:
    Rect bounds() const noexcept;
    bool contains(Point) const;              // 绕数，用路径自身的填充规则
    bool contains(Point, FillRule) const;    // 覆盖填充规则
    float distance(Point) const;             // 边界距离（带内外符号）
    Path transformed(const Transform2D&) const;
    Path dashed(const DashStyle&) const;     // 按虚线切分为中心线子路径
    Path stroked(const StrokeStyle&) const;  // 描边转填充
    operator Shape() const;
    std::size_t hash() const noexcept;
};
Path booleanOp(const Path&, const Path&, BooleanOp);   // 3.6
```

### 3.2 `BoxShape`：四边四角不一致

`BoxShape` 是矩形渲染的主力，原生支持：

1. **四角独立圆角半径** `corners.topLeft/topRight/bottomRight/bottomLeft`。
2. **四角独立平滑度**：0 = 圆弧，1 = 连续曲率（类 iOS squircle）。
3. **四边独立内缩** `edgeInsets`：四条边线分别向内偏移，形成梯形/非对称四边形（仍为凸形）。
4. **四边独立描边**（见 3.4）：每边可设置不同宽度与画刷。

几何构造：

- 由 `size` 与 `edgeInsets` 计算四条边线；相邻边线求交得到四个角顶点。
- 每个角按半径 `r` 与平滑度 `s` 生成圆角/超椭圆角；直边段在切点之间。
- 形状是**凸多边形 + 每角圆弧**的特例，SDF 有解析解。

SDF：

```text
d_edge_i(p) = dot(p - q_i, n_i)          // 第 i 条边的半平面距离，n_i 为单位外法线
d_poly(p)   = max_i d_edge_i(p)          // 凸多边形内部为负
d_corner_j(p) = |p - c_j| - r_j          // 第 j 个角的圆弧
sd(p) = 组合(d_poly, d_corner_j)         // 取角区域最近距离，保持符号由内部判定
```

- 四个角半径可为 0（直角）；半径超过相邻边长时按比例收缩，保证不自交。
- `edgeInsets` 使边线不再正交；角平分线与圆弧相切点由边线夹角计算。
- 平滑度 `s`：在圆弧与超椭圆之间插值，使用连续曲率近似；`s=1` 时采用类 squircle 多项式。
- 作为控件背景/边框时，`size = {0, 0}` 表示由布局注入实际尺寸；显式设置则使用固定尺寸。

### 3.3 其他解析 SDF

| 形状 | SDF | 用途 |
| --- | --- | --- |
| 圆/椭圆 | 精确椭圆距离（近似解析） | 头像、指示器 |
| 线段/折线 | 点到线段距离 | 图标、连接线 |
| 多边形 | 半平面最大值（凸）/ 边距离 + 内外判定（凹） | 矢量图 |
| 圆环/扇形 | 极坐标约束 | 进度环 |
| 胶囊 | 线段 + 半径 | 标签、开关 |
| 路径 | 缓存距离场纹理 | 任意矢量 |

所有解析 SDF 同时提供 `contains` 与 `distance`，命中测试直接复用。

`PolygonShape` 的边数上限是 `jewel::kMaxPolygonEdges`（`include/jewel/graphics/polygon_shape.hpp`，8 条），渲染器的实例槽位大小由它派生（`src/render/api/instance.hpp` 用 `static_cast` 取同一常量），所以公开类型与 GPU 布局不会各写一份而漂移。

### 3.4 描边与边框

```cpp
enum class LineCap { Butt, Round, Square };
enum class LineJoin { Miter, Round, Bevel };

struct DashStyle {
    std::vector<float> pattern;              // DIP：on/off 交替；奇数项复制一份
    float offset = 0.0f;                     // DIP：相位偏移，按总长取模
    bool adjustToPerimeter = false;          // 闭合轮廓：缩放 pattern 使首尾对齐

    bool isEmpty() const noexcept;           // pattern 为空或总长 <= 0
    bool operator==(const DashStyle&) const = default;
};

struct StrokeStyle {
    float width = 1.0f;
    float offset = 0.0f;                     // 描边中线相对轮廓的偏移：正外扩、负内缩
    LineCap cap = LineCap::Butt;
    LineJoin join = LineJoin::Miter;
    float miterLimit = 4.0f;
    DashStyle dash;                          // 空 pattern = 实线
    StrokeScaling scaling = StrokeScaling::ScaleWithShape;
    Brush brush = SolidBrush{Color::fromArgb(0xFF000000)};
};

struct EdgeStroke {                          // 四边独立
    float width = 0.0f;
    Brush brush;
    LineCap cap = LineCap::Butt;
    LineJoin join = LineJoin::Miter;
    float miterLimit = 4.0f;
    DashStyle dash;                          // 每边独立虚线
    StrokeScaling scaling = StrokeScaling::ScaleWithShape;
};

struct BorderStyle {
    EdgeStroke top, right, bottom, left;
    CornerRadii radii{};                     // 未设置时继承形状圆角
    float opacity = 1.0f;
};
```

虚线语义：

- `pattern` 按 `on, off, on, off...` 解释；起始为 on（实线段）。
- 奇数量（如 `{6, 4, 2}`）在内部复制为 `{6, 4, 2, 6, 4, 2}`，与 SVG `stroke-dasharray` 一致。
- 负值/零值钳制为 0；总长 <= 0 时退化为实线。
- `offset` 对总长取模；正值沿路径方向推进。
- 每个 dash 段应用 `cap`；原始路径拐角处应用 `join`。
- 闭合轮廓 `adjustToPerimeter=true` 时，按周长缩放 pattern 到整数个周期，避免接缝。
- 四边独立边框（`BorderStyle`）默认每条边从自己的起点独立排版；需要连续环绕时改用 `StrokeStyle` 对闭合轮廓描边。

渲染：

- 规则形状的描边在着色器中解析求值：`d = |sd - offset| - w/2`，再按 `pixelCoverage(d, 梯度)` 计算像素方框内的精确面积覆盖率。
- `offset` 把等宽带整体推到轮廓之外（正值）或之内（负值）：着色器只需判定
  `|sd - offset| - w/2`，因此"外扩一圈描边"不必构造更大的形状、也不用放大变换，边缘
  仍然按距离场抗锯齿。焦点环、发光边与缩放描边都由它表达；`ScaleWithShape`/`NonScaling`
  与线宽同一套口径。任意路径在 CPU 侧展开描边，两条侧线各按 `offset` 平移，开放轮廓的
  端帽暂不跟随偏移。
- 细线的观感取决于带宽是否落在整设备像素上：覆盖率带固定 1 像素，带宽若落在半像素上，
  两条边各留下一个半覆盖像素，看上去是"灰边 + 台阶"而不是一条清晰的线。把 `offset` 与
  `width` 选成整像素组合（例如 `offset = 3.5, width = 3` → 2..5 DIP）就能让直边完全锐利，
  曲线部分仍由距离场平滑过渡。
- 圆角连接/端点由 SDF 的角部距离自然处理；miter/bevel 通过解析角部区域或编译为填充路径。
- 任意路径描边：优先将描边编译为偏移路径（填充）；圆角连接可直接用路径 SDF 双通道。
- 四边独立边框：计算外轮廓 SDF 与内轮廓 SDF（每边独立内缩 = 独立宽度），边框区域 = `max(sdOuter, -sdInner)`；按最近边选择对应画刷，角部分按角平分线混合/斜接。
- 虚线：`Path::dashed` 生成 on 段中心线子路径，再 `stroked()` 转填充路径；结果进入路径 SDF 缓存。
- 简单边框可走着色器快速路径：按轮廓弧长 `s` 与 pattern 计算 dash mask；`offset` 动画无需重建几何。
- 虚线命中测试只命中 on 段（使用展开后的填充路径，或沿弧长的 dash 区间）。
- 最小可见宽度：设备空间宽度 < 1px 时提升到 1px 并按比例降低 alpha，避免细线消失。

#### 3.4.1 当前实现范围（M1-S1.5，S5.3 补齐描边/虚线）

| 能力 | 已实现 | 待补齐 |
| --- | --- | --- |
| 数据模型 | `DashStyle`（pattern/offset/adjustToPerimeter，奇数复制、负值钳制、`period()`、`normalizedPattern()`、`adjustedForPerimeter()`、`isOn(arcLength)`）、`StrokeStyle`（width/offset/cap/join/miterLimit/dash/scaling/brush + `outerExtent()`/`effectiveWidth()`/`effectiveMiterLimit()`/`isEmpty()`）、`EdgeStroke`/`BorderStyle`（四边独立 + `edge()`/`innerBounds()`/`innerRadii()`） | — |
| 闭合轮廓描边 | 片元着色器按 `|sd| - w/2` 求带宽，一次抗锯齿；Box/Ellipse/凸多边形全部支持；`StrokeScaling::NonScaling` 用 `dpiScale * 一像素距离` 换算出局部半宽，屏幕宽度不随形状缩放 | 极细线最小宽度提升 |
| 任意轮廓描边 | `Path::stroked()`：外侧遵守 `cap`/`join`/`miterLimit`，内侧取偏移线交点（不留假内边），闭合轮廓生成内外双环、方向相反，填充规则 `NonZero` 挖空；结果走 3.9 的距离场烘焙。闭合轮廓若把终点又写了一遍起点（`close()`、椭圆都是这样），那个多余的点先丢掉：留着它，接缝处就是一个几乎反向的顶点，内侧斜接会甩出一根几十倍长的尖刺（带裁剪的圆环轨道描边因此在右边缘多出一根竖直细线）。内偏移在曲率半径小于半线宽的圆角上会折成微小的自交环，展开后清理相邻微小步长把折叠收敛成一点，避免路径布尔出现碎面或丢洞。只有"真的在裁剪"（裁剪栈里存在非空的裁剪形状）或路径形状才需要走这条路：矩形裁剪只收紧条目自带的剪刀矩形，描边仍是解析的那一条 | — |
| 虚线 | 按轮廓弧长求 dash mask：圆角矩形（单一半径、无平滑）走解析分段，多边形按最近边 + `edges[i].w` 的切线原点累加，椭圆按参数角 + Ramanujan 周长近似；dash 相位存在实例里，动画只改数据 | — |
| 四边独立虚线 | `borderDashPattern[4][4]` / `borderDashInfo[4][4]`，每条边从自己的起点（上 +x、右 +y、下 −x、左 −y）按自己的长度铺排相位，`adjustToPerimeter` 逐边拟合整周期 | — |
| 任意轮廓虚线 | `Path::dashed()` 按 SVG `stroke-dasharray` 切分（跨界实线段合并成一条环绕子路径），再由 `stroked()` 逐段加端点 | — |
| 端点与连接 | `Path::stroked()` 生成 `Butt`/`Round`/`Square` 端点与 `Miter`/`Round`/`Bevel` 连接；斜接超限退化为 `Bevel` | — |
| 四边边框 | 外轮廓 SDF 与内轮廓 SDF（每边独立内缩）+ 逐角内半径收缩；边框区域 = `max(sdOuter, -sdInner)`，角上由较宽的一边接管，因此没有缝隙也不会重复混合；每边可独立设宽度/颜色/（非等比）缩放/虚线 | 每边渐变/图片画刷、椭圆与多边形边框 |
| 边框圆角 | `BorderStyle::radii` 逐角覆盖，零值继承形状圆角 | — |

### 3.5 SDF 组合（CSG）

- 解析组合：`min(d1, d2)`（并）、`max(d1, d2)`（交）、`max(d1, -d2)`（差）。
- 注意：距离场布尔只对**边界距离**精确；内部距离在组合后可能偏大。用于填充 AA 时只依赖边界，足够；用于描边/模糊时改用路径布尔（3.6）。
- 平滑并集（smooth union）可选：`smin(d1, d2, k)`，用于"果冻"效果；公开 API 暂不暴露，内部效果可用。

### 3.6 路径布尔运算

公开入口是 `Shape` 的运算符（3.1.3）；`booleanOp` 是它在派生几何层的实现，也供
需要显式控制填充规则的内核代码使用：

```cpp
Path booleanOp(const Path& a, const Path& b, BooleanOp op);   // 各按自身 FillRule 解读

// 等价的形状层写法：
Shape c = GroupShape{a, b, BooleanOp::Intersect};   // a & b
```

算法（内部实现，不引入第三方）：

1. **曲线扁平化**：按屏幕无关容差（0.02 DIP）自适应细分三次/二次曲线。
2. **定点吸附**：坐标吸附到 1/4096 DIP 网格，消除浮点近共线误差；相邻重复点被丢弃。
3. **全边求交**：平面内所有边两两求交，得到顶点图（重边、顶点相接都成为节点）。求交
   之前先用整数包围盒剔除；不相交的边对不进入除法，星形/图标这类稀疏轮廓因此省掉
   大部分工作。
4. **半边排列 + 面分解**：每条几何边生成一对反向半边，后继取「从反向半边起顺时针
   扫到的第一条出边」，把平面分成若干面；每面只采样一次，避开近退化尖角。
5. **内外判定**：面内采样点分别对 A/B 求绕数（按各自 `FillRule`），按运算保留面。
6. **轮廓重建**：保留「恰好一侧属于结果」的边，用同一方向规则串接成轮廓。
7. **结果缓存**：按（A 哈希、B 哈希、op）缓存不可变 `Path`，容量 64 条 LRU。

鲁棒性策略：

- 退化情况（零面积、重复点、完全重合、顶点相接、共线重叠边）返回明确空/全量结果，
  不抛异常。零面积操作数是单位元：并集与差集不改变另一个操作数，交集为空。
- 结果按 `NonZero` 重构：外轮廓与孔洞绕向相反，孔洞天然成立。
- 随机验证：随机星形多边形组合检查无自交、容斥面积恒等式、近切薄楔形不丢结果。
- 成本：包围盒剔除后，UI 规模的轮廓（≤128 顶点）一次冷运算在毫秒级；千级顶点会到
  数百毫秒，跨帧复用的正是 7 的结果缓存。

### 3.7 路径与几何

`Path` 的公开接口见 3.1.4。补充约定：

- 路径支持多条子路径、孔洞、开放/闭合。
- `distance` 使用线段最近点求解；`contains` 使用绕数或奇偶规则。
- 命中测试、布尔运算与渲染回退共用同一份扁平化顶点，不各算一套几何。
- 路径不可变；**不由使用方手写**：声明式写法是 `PathShape`（图形 + 线段）或
  `PathShape::parse`，程序化累加器 `detail::PathBuilder` 是内部接口。哈希按规范化后
  的曲线控制点、闭合标志与填充规则计算。
- 扁平化容差 0.02 DIP：远小于一个设备像素，4x DPI 下折线仍不可见；`transformed`
  在控制点上变换后重新扁平化，放大不会留下原始容差造成的折痕。

### 3.8 图形变换

`Shape`、`Path`、`Widget`、`Brush` 共用 `Transform2D`，但语义分层：

| 层 | API | 影响布局 | 典型用途 |
| --- | --- | --- | --- |
| 渲染变换 | `Widget::transform` / `transformOrigin` | 否 | 悬停缩放、旋转、镜像、平移 |
| 布局变换 | `Widget::layoutTransform` | 是（重新测量/排列） | 旋转后仍占位的容器 |
| 几何变换 | `Shape::transformed` / `Path::transformed` | 不适用 | SVG、布尔运算、离线几何 |
| 画刷变换 | `Brush::transformed` / `ImageBrush.transform` | 否 | 渐变/贴图 UV 的平移、旋转、镜像 |

几何变换规则：

- `Shape::transformed(M)` 返回新形状；平移/轴对齐缩放的解析基元保持解析 SDF，旋转/斜切/非均匀镜像可降级为路径 + SDF 纹理。
- `Path::transformed(M)` 变换所有 verb；圆弧在非均匀缩放/斜切/镜像下转为三次曲线，保证结果仍是合法路径。
- `transformBounds(Rect)` 返回变换后的 AABB（四个角变换后取包围盒）；旋转/斜切下是保守包围。
- 命中测试用 `M.inverse()` 把点变换回局部空间；奇异矩阵直接视为未命中。
- 变换只改变视觉/几何，不改变逻辑尺寸；需要影响布局时使用 `layoutTransform`。

镜像：

- `scale(-1, 1)` / `scale(1, -1)` / `reflection()` 产生负行列式，翻转绕数方向。
- `NonZero` 填充在镜像后仍保持内部一致；解析 SDF 需按行列式符号翻转边法线/内外判定。
- 路径 SDF 纹理在局部空间生成，镜像由实例矩阵完成，纹理本身不需重建。
- 文本镜像按字形整体变换；布局、光标与选择仍按逻辑文本顺序。
- 图像镜像通过 `ImageBrush.transform` 或控件变换实现；UV 采样随之翻转。

描边缩放：

```cpp
enum class StrokeScaling { ScaleWithShape, NonScaling };
```

- `ScaleWithShape`（默认）：描边宽度、虚线长度随几何一起缩放；非均匀缩放时宽度各向异性。
- `NonScaling`：描边宽度与虚线长度按屏幕 DIP 计算，对应 SVG `vector-effect="non-scaling-stroke"`。
- 镜像不改变描边宽度；旋转不影响 `NonScaling` 的屏幕宽度。

嵌套与合成：

- 世界变换：`world = parent.world.then(local)`；实例数据只上传最终世界矩阵。
- 渲染变换动画只更新合成器通道，不触发重排/重绘。
- 裁剪形状随内容使用同一变换；旋转裁剪不能再用 scissor，改用 SDF clip。
- 图层/模糊/阴影默认在屏幕空间应用（不随形状缩放）；需要随几何缩放时使用局部效果模式。

SVG 映射：

- `transform="translate/scale/rotate/skewX/skewY/matrix"` 组合为 `Transform2D`。
- `transform-origin` / `transform-box` 映射为 `TransformOrigin`。
- 负 scale 表达镜像；`vector-effect="non-scaling-stroke"` 映射为 `StrokeScaling::NonScaling`。

性能：

- 变换不重建路径/文本/图像；只更新实例矩阵。
- 几何变换在编译期烘焙时，缓存键包含矩阵哈希；纯渲染变换不进入 SDF 缓存键。
- 旋转/镜像后的脏区按变换后 AABB 计算，允许保守放大。
- 透视/3D 变换仅用于合成层（可选），不进入 2D SDF 求值。

### 3.9 SDF 生成位置：CPU 烘焙 vs GPU 求值

先区分两件事：

- **SDF 求值**：片元着色器每帧计算距离与覆盖；`Box`/`Ellipse`/`Capsule` 等解析基元完全在 GPU 完成。
- **SDF 纹理生成**：把任意路径离散成可采样的距离纹理；默认在 CPU 完成并缓存，而不是每帧在 GPU 重算。

| 对象 | 默认位置 | 说明 |
| --- | --- | --- |
| 解析基元（Box/Ellipse/Capsule/Polygon） | GPU 片元 | 无纹理生成，直接解析求距离 |
| 其余任意 `Shape`（布尔组合、凹多边形、`PathShape`） | CPU 工作线程 | 先经 `Shape::toPath()` 取同一份扁平几何，再烘焙到 R8 图集，LRU + LOD，上传一次复用 |
| 原生字号字形 | CPU FreeType | A8 灰度覆盖场，按字号/DPI 缓存 |
| 缩放/旋转字形 SDF | CPU 工作线程 | 仅在需要 SDF 字形时生成 |
| GPU 路径 SDF | 可选 GPU compute | 大尺寸、动态路径、冷启动批量路径的加速路径 |

**路由规则（3.1.2 硬约束 2）：** 场景构建只问一句「`describeShape()` 能不能解析？」——
能解析（盒、椭圆、凸多边形）就走实例化解析求值；不能解析就把 `Shape::toPath()` 的
结果烘焙成距离场贴图。渲染层因此没有「不支持」这种状态，也不会出现「能点中却画不
出来」。贴图通道与图像画刷共用同一套纹理槽位。

**默认 CPU 烘焙的原因：**

1. **复用远大于生成**：UI 路径大多是静态图标/边框/形状；生成一次后可跨帧、跨窗口、跨 DPI 桶复用。GPU 每帧生成会把一次性成本变成持续成本。
2. **质量与确定性**：CPU 可以直接对贝塞尔曲线做稳定的最近点求解，处理绕数/孔洞/布尔/虚线结果；GPU 常用的 jump flooding 等近似方法在细笔画、锐角、窄缝处容易失真，或需要更高分辨率与多通道。
3. **图集与缓存管理**：SDF 进入图集需要 padding、LOD 桶、LRU 和稳定的缓存键；CPU 侧可直接完成打包与元数据管理。GPU 生成则需要 GPU 侧分配/槽位管理，回读元数据还会引入同步。
4. **基线兼容性**：Vulkan 1.2 最低要求下 compute 队列/异步 compute 不保证存在；CPU 路径在所有设备一致，不增加驱动分支。
5. **帧时间可预测**：生成放在工作池，按每帧预算摊销，避免 compute→graphics 依赖、管线屏障和首帧尖峰。
6. **小对象开销**：单个小路径的 compute dispatch 开销通常高于 CPU 生成；大量小路径逐个 dispatch 更差。

**GPU 更适合的情况：**

- 单个 SDF 分辨率很大（如 > 1024²）或需要高 LOD；
- 路径每帧变化（形变、动态图表、实时布尔结果），缓存命中率低；
- 一帧内首次出现大量路径（文档加载、冷启动），CPU 预算不足；
- 设备 compute 能力充足，且能按批次提交、把图集常驻显存。

因此设计采用 **CPU 默认 + GPU 可选加速**，而不是二选一：CPU 生成与 GPU compute 输出相同的 R8 编码、图集页与缓存键，渲染端无差异；GPU 路径不可用时自动回退 CPU。CPU 生成不得在渲染线程执行，统一走工作池 + 每帧预算；GPU 生成走 compute 队列并直接写图集，避免回读。GPU 能力分层见分册 03 §1.2。

### 3.10 裁剪：任意 `Shape`

裁剪直接复用 `Shape`，不引入第二套几何系统；因此矩形、圆角矩形、圆、椭圆、多边形、任意 `Path` 以及布尔运算后的 `GroupShape` 都可以作为裁剪区域。

```cpp
enum class ClipRule {
    Intersect,      // 保留形状内部（默认）
    Exclude         // 挖掉形状内部
};

struct Clip {
    Shape shape;                        // Box/Ellipse/Polygon/Path/GroupShape
    ClipRule rule = ClipRule::Intersect;
    bool antiAlias = true;              // 边缘按 coverage 混合
    Rect bounds() const;
    Clip transformed(const Transform2D&) const;
};
```

语义：

- 多个 `Clip` 按**交集**组合；`Exclude` 的形状从当前区域中挖掉，可用于镂空、环形、图标遮罩。
- 裁剪形状定义在控件局部坐标，随控件的世界变换一起变换；纯渲染变换动画不重建裁剪几何。
- 裁剪只影响绘制与命中，不参与布局测量；`clipToBounds` 等价于再与本地 bounds 求交。
- 裁剪边缘默认逐像素抗锯齿；`antiAlias=false` 仅用于需要硬边的特殊效果。
- 空 `Shape` 视为无裁剪；无效/退化形状不扩大裁剪区域，并记录诊断。

后端选择：

| 裁剪形状 | 实现 |
| --- | --- |
| 轴对齐矩形 | scissor（`PaintContext::pushClip(const Rect&)`，不为每条指令做布尔） |
| 圆角矩形/椭圆/圆/多边形/任意路径/布尔结果 | **S5.6 落地：裁剪形状与每条指令的几何在 CPU 侧求交**，求交结果是普通 `Shape`，因此 AA 由同一条 SDF 路径给出，不会出现"两次抗锯齿" |
| 嵌套层数多/形状极其复杂 | 后续可换 R8 遮罩纹理或 stencil；当前交集链本身就能处理任意层数 |
| 带模糊/透明组的裁剪 | 离屏图层 + 裁剪后合成 |

- 着色器默认支持最多 8 个活动裁剪记录；超出或单个布尔树过大时，在 GPU 上烘焙为遮罩纹理，行为不变、只增加一次 pass。
- `GroupShape` 的小型解析组合可直接在着色器中做 CSG；操作数多、包含路径或布尔结果时，先烘焙为路径/遮罩，避免逐像素遍历复杂表达式树。
- 裁剪 coverage 与内容 coverage 相乘一次；使用 mask 时不能再次做二值光栅边缘，避免重复抗锯齿。
- 裁剪形状参与命中测试，使用同一规范化形状与缓存。

S5.6 的实现约定：

- 求交发生在 UI 场景构建（`src/ui/scene_builder.cpp`）：`PaintContext::pushClip(Shape)` 记录裁剪形状，
  产物是把 `shape & clip` 交给渲染层的普通条目。命中测试用的是同一条 `Widget::clip()`
  `contains` 链，因此"点得中的区域"与"画出来的区域"由构造保证一致。
- 裁剪形状先经条目变换的逆矩阵搬进条目局部空间，再求交；变换不可逆时该条目被裁掉。
- 填充与描边都裁切：描边的中心线求交会把线宽拦腰切断，因此先把描边展开成轮廓
  （`Path::stroked`）再与裁剪求交，按填充绘制。
- 逐边边框（`PaintCommandKind::Border`）仍只按剪刀矩形近似——它需要每边独立的
  内缩与画刷，几何求交要先把边框带本身构造成路径，留给后续里程碑。
- `ClipRule::Exclude` 尚未实现（挖洞用 `GroupShape` 的差集即可表达）。
- 成本：布尔结果按形状对缓存，静止的裁剪每帧只是一次查表；裁剪形状做动画时缓存会
  失效，这条路径需要改走遮罩纹理，已记入后续计划。

### 3.11 当前实现范围（M1-S1.3）

`Shape` 是类型擦除的不可变值句柄（`shared_ptr<const ShapeNode>`），拷贝共享节点；具体形状通过 `operator Shape()` 转换。

| 形状 | 已实现 | 精度 |
| --- | --- | --- |
| `BoxShape` | 四角独立半径（越界按比例收缩）、四角独立平滑度、四边独立内缩 | 直角/圆角精确；平滑度 > 0 的角为超椭圆近似 |
| `EllipseShape` | 椭圆/圆 | 圆精确；非等比椭圆用 `k1(k1-1)/k2` 近似，坐标轴上精确 |
| `PolygonShape` | 任意凸/凹多边形，`NonZero`/`EvenOdd` | 精确（最近边 + 绕数/ crossings） |
| `GroupShape` | `Union/Intersect/Subtract/Exclude`，也可用 `| & - ^` | 边界附近精确，内部距离可能偏大（3.5 已说明） |

`Shape` 接口：`isEmpty/bounds/contains/distance/transformed` 与四个布尔运算符。

实现约定：

- **`transformed`**：包一层变换节点，缓存逆矩阵与线性部分的最小奇异值；求值时先把点反变换回局部空间，距离再乘以该最小奇异值。符号在任何可逆仿射变换下都精确，magnitude 是保守下界（旋转/镜像不改变数值，非均匀缩放取较小因子）。**奇异矩阵直接返回空形状**，命中测试不会除以退化矩阵。
- **`bounds`** 永远是变换后的 AABB（旋转/斜切下为保守包围）。
- **`edgeInsets` 语义**：四条边轴对齐地向内偏移，结果是收缩后的矩形（仍可非对称）；设计原文提到的"梯形"需要每条边具备独立方向，当前数据模型不提供，故未实现。
- **`toPath()` 与 `PathShape`**：S5.1 起已落地。盒/椭圆/多边形/路径各自给出与
  `contains`/`distance` 一致的轮廓，布尔组合递归转路径后在路径层做布尔运算。
- 所有节点不可变且无锁，`contains/distance` 可跨线程并发调用；布尔树与变换节点都是值语义组合，不重建几何。

---

## 4. SVG 渲染器（自研）
### 4.1 目标

- 直接解析 SVG 为 JewelUI 的 `Shape` + `Brush` 场景，**不栅格化**为位图。
- 支持图标、插画、主题换色、任意缩放清晰。
- 安全：禁用脚本、外部实体、外部引用。

### 4.2 支持范围（v1）

| 类别 | 支持 |
| --- | --- |
| 结构 | `<svg>` `<g>` `<defs>` `<clipPath>`（`<use>`/`<symbol>`/`<mask>`/`<pattern>` 待实现） |
| 形状 | `<path>` `<rect>` `<circle>` `<ellipse>` `<line>` `<polyline>` `<polygon>` |
| 填充 | 纯色、`<linearGradient>`、`<radialGradient>`、`fill-rule`、`opacity`、`fill-opacity` |
| 描边 | `stroke`、`stroke-width`、`stroke-linecap`、`stroke-linejoin`、`stroke-miterlimit`、`stroke-dasharray`、`stroke-opacity` |
| 变换 | `matrix` `translate` `scale` `rotate` `skewX` `skewY`，嵌套组合（`transform-origin`/`transform-box`、`vector-effect` 待实现） |
| 视口 | `viewBox`、`preserveAspectRatio`、百分比单位（相对视口） |
| 样式 | 呈现属性、内联 `style`；类/ID 选择器（v1.1 增强） |
| 渐变 | `gradientUnits`、`gradientTransform`、`spreadMethod`（`xlink:href` 继承待实现） |
| 文本 | v2 支持 `<text>`（HarfBuzz 整形）；v1 忽略并告警 |

不支持：`<script>`、外部 DTD/实体、外部图片引用、SVG 滤镜链（`feGaussianBlur` 可映射为 `BlurBrush`，其余忽略并告警）。

S5.7 落地的实际范围（表格里未标“待实现”的都已可用）：

- 结构：`<svg>`/`<g>`/`<defs>`/`<clipPath>`；`<g>` 的 `clip-path` 向下继承并逐层求交。
- 形状：七种图元全部映射到既有几何家族（`path`/`line`/`polyline`/`polygon` →
  `PathShape::parse`，`rect` → `BoxShape`，`circle`/`ellipse` → `EllipseShape`），
  相对命令与平滑曲线在解析期展开。
- 渐变：`objectBoundingBox`（默认）保持 0..1 归一化坐标，`userSpaceOnUse` 按元素包围盒
  归一化并对 `gradientTransform` 做共轭变换；`spreadMethod` 直通 `GradientBrush`。
- 未实现（记录在案）：`<mask>`、`<pattern>`、`<use>`/`<symbol>`、渐变 `href` 继承、
  组级 `objectBoundingBox` 裁剪（只取叶子元素包围盒）、`<text>`。`<mask>` 需要离屏
  图层，随 S6.4 的图层工作一起做。


### 4.3 编译管线

```text
SVG 文本/文件
  │ XML 词法/语法（内部实现，无第三方）
  ▼
SVG DOM（轻量）
  │ 样式解析 / 单位归一化 / viewBox 变换
  ▼
场景图（Shape + Brush + Clip + Opacity）
  │ 路径规范化、渐变烘焙、主题色解析
  ▼
SvgDocument（不可变、可缓存）
  ├─ VectorImage 控件
  └─ ImageBrush（以 SVG 作为贴图源，按需缓存 SDF/纹理）
```

- 解析在 IO lane 执行；编译结果不可变，可跨线程共享。
- 缓存键：内容哈希 + 主题调色板哈希 + 目标尺寸桶（仅影响 SDF 缓存，不影响文档）。
- `currentColor` 映射到 `SvgPalette`；主题切换只重新解析颜色，不重解析几何。
- `<clipPath>` 编译为 `Shape`：子形状并集作为裁剪区域，每个子形状的 `clip-rule` 映射为填充规则；`clipPathUnits` 映射为局部/对象包围盒坐标；嵌套 `clipPath` 求交。绘制期与 S5.6 的任意形状裁剪共用一条路径（`PaintContext::pushClip(const Shape&)`），裁剪几何、抗锯齿与命中测试因此只有一份。
- `<mask>` 编译为 R8 遮罩层，不作为 `Clip` 的替代；两者可组合。**需要离屏图层，随 S6.4 落地。**
- `VectorImage` 支持 `tint`（乘色）与 `stretch`；乘色与主题换色都在绘制期完成，几何缓存因此与主题无关。
- 无 `stroke` 的元素必须给出空描边：`StrokeStyle` 的默认宽度是 1，原样沿用会给每个图标描一圈黑边。


### 4.4 安全与限制

- 禁用 DTD 与实体展开；限制嵌套深度（64）与元素数（100k）。
- 禁止外部 URL（`http`、`file`）；`data:` 图像可选开启。
- 所有数值做 NaN/Inf 检查；非法路径命令跳过并告警。
- 解析失败返回 `Result<SvgDocument>`，不抛异常到 UI。

---

## 5. 命中测试

### 5.1 精确几何命中

任意 `Shape` 的几何命中由 `Shape::contains`/`Shape::distance` 提供；`Widget::hitTest` 在这些原语上叠加变换、裁剪与视觉树顺序。S5.5 落地的接口：

```cpp
enum class HitPart : std::uint8_t { None, Fill, Stroke, Border, Text, Image };

// include/jewel/graphics/shape_hit.hpp：纯几何，只依赖 Shape
HitPart hitTestShape(const Shape& shape, Point point, float tolerance = 0.0f) noexcept;

struct HitTestOptions {                     // include/jewel/ui/widget.hpp
    bool includeInvisible = false;
    float tolerance = 0.0f;                 // DIP，触摸可放大
};

struct HitTestResult {
    Ref<Widget> target;                     // 最上层命中控件
    Point localPoint;                       // 目标局部坐标
    bool inside = false;
    HitPart part = HitPart::None;           // 填充区 / 边界带
};
```

判定顺序（控件内）：

1. 变换求逆；不可逆 → 未命中（`toLocal()`）。
2. `clipToBounds` 与任意 `Clip`（`Shape::contains`）：不通过 → 未命中，子树一起跳过。
3. 填充：`hitTestShape(p, tolerance)` 返回 `Fill` 时命中；控件没有自定义形状时退回局部矩形。
4. 边界带：返回 `Stroke` 时命中——细线描边、图标线条因此点得中，而形状周围的留白
   仍然点不中。没有自定义形状时，容差只放宽到控件矩形的边界带，避免子控件的留白
   抢走父容器的指针事件。
5. `Border`/`Text`/`Image` 分别由边框、文本、图像控件在自己的 `hitTestCore()` 里报告。

判定只用几何，不采样距离场贴图，因此结果不受 LOD、纹理分辨率或图集过滤影响。

未来扩展（尚未实现）：`includeFill/includeStroke/includeBorder/includeTransparent`
等开关，以及图片的 `imageAlphaThreshold`。

### 5.2 视觉树遍历

- 从根开始，按**绘制逆序**（最上层优先）遍历子控件。
- 尊重 `IsHitTestVisible`、`ClipToBounds`、任意 `Clip` 与图层遮罩。
- 子控件超出父裁剪区域：按父 `Clip` 的 `Shape::contains` 判定；视觉溢出但未被裁剪时可命中。
- 每个控件通过 `hitTestShape` 或重写的 `hitTestCore` 提供自身几何；内置控件使用背景/边框/文本/图片几何，自定义控件可声明任意 `Shape`。
- 同一位置有多个候选时，按绘制逆序（含 `zIndex`）取最上层；完全透明控件默认跳过，除非 `includeTransparent=true`。
- `tolerance` 是屏幕空间容差，命中前按目标逆变换的尺度换算到局部空间；裁剪边界不因 `tolerance` 扩大。
- 命中测试使用**几何/SDF 求值**，不采样 SDF 图集，因此结果不受 LOD、纹理分辨率或图集过滤影响。
- 变换动画期间使用当前采样变换（UI/渲染共享时钟，见分册 05）。
- 命中后事件按捕获→目标→冒泡路由（见分册 05）。

### 5.3 加速结构

- 普通容器子节点少（< 32），线性逆序即可；这条规则到 S5.5 仍然成立。
- `Path::distance`/`contains` 目前对扁平化顶点线性扫描，逐边内层循环已避免整数取模
  （`forEachEdge`）。实测（release）千级顶点的星形：一次 `hitTestShape` 约 27 µs，
  图标级（≤128 顶点）约 4 µs；一次指针移动扫过几十个控件仍在一帧内，因此
  `tests/perf/hit_bench.cpp` 把"最坏情况留在一帧"当作预算。
- 距离场烘焙不依赖 `Path::distance`：它按行维护扫描线交点，并用包围盒提前排除，
  因此不需要为烘焙复用 BVH。
- **BVH 触发条件**（尚未实现）：出现常态化的千级顶点形状且指针命中成为帧预算瓶颈时，
  为 `Path` 建均匀网格（按线段 AABB 分桶，查询时环状外扩）并让 `contains` 按行扫描
  只有该行覆盖的边；同一网格可给 `Clip` 的 `contains` 复用。是否实现以测量为准，
  不预先摊薄每个路径的构建成本。
- `Clip` 复用形状自身缓存；不可变 `Shape` 可安全跨线程查询。

### 5.4 布尔与组合形状的命中

- `GroupShape` 直接使用组合后的 `contains`/`distance`（布尔表达式树求值）；`contains` 用于填充命中，`distance` 仅保证边界距离可用于描边，内部距离不保证精确。
- 描边/虚线/边框命中使用烘焙后的填充路径（`Path::stroked`/`Path::dashed`）及其 BVH，与渲染共用缓存。
- 路径布尔结果缓存后，命中复用结果路径的 BVH。
- 描边命中使用 `StrokeStyle` 的宽度、cap/join 规则；虚线按 dash 区间判定，只命中 on 段。
- 任意 `Clip` 的 `contains` 与命中测试共享规范化形状；`Exclude` 反相后参与交集判定。

---

## 6. 图像与纹理源

`Bitmap`（见 2.1）是解码后的位图句柄；`SvgImage` 是编译后的 SVG 源：

```cpp
struct SvgImage {
    SvgDocument document;
    Brush tint = SolidBrush{Color::fromArgb(0xFFFFFFFF)};
    Stretch stretch = Stretch::Uniform;
};
```

- 解码在 IO lane；上传在渲染线程；小图进入纹理图集，大图独立纹理。
- 支持 PNG/JPEG/BMP/GIF（首帧）/WebP（可选）；Windows 首版可走 WIC。
- 颜色空间：sRGB 纹理；HDR 图像后续支持。
- 图集条目带 2px 边距，避免采样溢出；mip 链按需生成。

解码边界（M1-S1.2 起）：`Bitmap::loadFromFile/decode` 不直接调用 WIC，而是调用内部接口 `platform/api/image_codec.hpp` 的
`decodeImageFromFile/decodeImageFromMemory`；Windows 实现位于 `src/platform/win32/win32_image.cpp`，其余平台只需提供同名实现。约束：

- 输出统一为**直通（非预乘）RGBA8**、行优先紧凑排列、sRGB 编码；`Bitmap::isPremultiplied()` 因此为 false，预乘在 GPU 上传时完成。
- WIC 需要 COM：解码函数自行 `CoInitializeEx(MTA)`，若调用线程已处于其它套间（UI 线程为 STA）则直接复用而不是失败。
- 单边超过 16384 像素的图拒绝解码（`Unsupported`），避免恶意文件触发无界分配。
- 错误映射：文件不存在/无权限 → `IoError`；格式不支持/头部损坏 → `Unsupported`；其余解码失败 → `ParseError`。测试覆盖了有效 PNG、文件加载、垃圾字节、截断数据与缺失文件。

---

## 7. 公开 API 示例

```cpp
using namespace jewel;

// 1) 四边四角不一致的卡片
auto card = Border()
    .background(AcrylicBrush{
        .tint = Color::fromArgb(0xCC1E1E1E),
        .blurRadius = 30.0f,
        .noiseOpacity = 0.03f,
    })
    .shape(BoxShape{
        .size = {320.0f, 180.0f},
        .corners = {.topLeft = 8.0f, .topRight = 32.0f,
                    .bottomRight = 8.0f, .bottomLeft = 0.0f},
        .edgeInsets = {.left = 0.0f, .top = 0.0f,
                       .right = 6.0f, .bottom = 0.0f},
    })
    .border(BorderStyle{
        .top    = {.width = 1.0f, .brush = SolidBrush{Color::fromArgb(0x33FFFFFF)}},
        .right  = {.width = 2.0f, .brush = LinearGradientBrush{ /* ... */ }},
        .bottom = {.width = 1.0f, .brush = SolidBrush{Color::fromArgb(0x22000000)}},
        .left   = {.width = 1.0f, .brush = SolidBrush{Color::fromArgb(0x22FFFFFF)}},
    });

// 2) 虚线描边（在自定义控件的 paint(PaintContext& ctx) 中）
StrokeStyle dashed{
    .width = 2.0f,
    .cap = LineCap::Round,
    .dash = DashStyle{
        .pattern = { 8.0f, 4.0f },
        .offset = 0.0f,
        .adjustToPerimeter = true,
    },
    .brush = SolidBrush{Color::fromArgb(0xFF6750A4)},
};

ctx.drawShape(
    PathShape{.figures = {PathFigure{
                  .startPoint = {0.0f, 0.0f},
                  .segments = {LineSegment{{240.0f, 0.0f}}, ArcSegment{{240.0f, 120.0f},
                                                                     {16.0f, 16.0f}},
                               LineSegment{{0.0f, 120.0f}}},
                  .isClosed = true,
              }}},
    Brush::none(),
    dashed);

// 3) 路径布尔 + 渐变填充（形状层运算符是公开入口）
Shape circle = EllipseShape{{0, 0, 200, 200}};
Shape square = BoxShape{.size = {200, 200}}.transformed(Transform2D::translation({100, 0}));

Shape unionShape = circle | square;
Shape cutout     = circle - square;

// 迷你语言适合图标资源：`parse` 得到的就是一个形状
Shape check = PathShape::parse("M4,12 L10,18 L20,6").value();

// 4) SVG 图标（主题换色）
auto icon = SvgImage{
    .document = SvgDocument::load("assets/settings.svg").value(),
    .tint = SolidBrush{Color::fromArgb(0xFFFFFFFF)},
};

// 5) 精确命中
HitTestResult hit = window.hitTest({120.0f, 80.0f}, HitTestOptions{.tolerance = 4.0f});
if (hit.target) {
    // ...
}
```

---

## 8. 验证标准

- [ ] 所有公开绘制入口只接受 `Brush`（编译期检查，无 `Color` 重载）。
- [ ] 圆角/边框/描边在 4K、125%/150%/200% 缩放下无锯齿、无接缝。
- [ ] `BoxShape` 四角半径、四边内缩、四边独立描边的组合快照通过 Golden 对比。
- [ ] 1,000 组随机布尔运算无自交、无丢失轮廓；面积误差 < 0.1%。
- [ ] 布尔结果、路径、组合形状的命中与栅格化参考一致（误差 1 像素内）。
- [ ] 虚线 pattern/offset/cap/join 在开放路径、闭合路径、四边独立边框与 SVG `stroke-dasharray` 下表现一致。
- [ ] 平移/拉伸/旋转/斜切/镜像后，填充、描边、命中测试与包围盒一致。
- [ ] 镜像不改变填充规则/内部判定；非均匀缩放下 `ScaleWithShape` 与 `NonScaling` 描边表现正确。
- [ ] 嵌套变换与裁剪组合正确；渲染变换动画不触发重排/重绘。
- [ ] 矩形/圆角矩形/圆/椭圆/多边形/路径/布尔结果均可裁剪；边缘 AA、Exclude 挖洞与命中一致。
- [ ] SVG 图标在 16px–1024px 缩放清晰；主题切换只更新颜色。
- [ ] 亚克力/模糊画刷在图层移动时背景实时更新，静止时命中缓存。
- [ ] 路径 SDF 缓存在 10k 路径压力下显存不超预算，LRU 生效。
