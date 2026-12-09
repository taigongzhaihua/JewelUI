#pragma once

/// @file
/// @brief GPU 实例布局：着色器专化常量与逐实例缓冲结构
///
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。

#include <jewel/graphics/glyph_format.hpp>
#include <jewel/graphics/polygon_shape.hpp>

#include <cstddef>
#include <cstdint>
#include <type_traits>

/// @brief 渲染层：着色器专化常量与 GPU 实例布局
namespace jewel::render {

/// @brief 管线求值的解析距离函数种类
///
/// 取值通过专化常量烘进管线，因此一个批次不会混合不同种类。
enum class SdfKind : std::uint32_t {
    Box = 0,           ///< 圆角矩形。
    Ellipse = 1,       ///< 椭圆。
    ConvexPolygon = 2, ///< 凸多边形。
    Texture = 3,       ///< 距离场贴图：采样后得到有符号距离。
};

/// @brief 片元着色器应用的材质种类
///
/// 同样是专化常量，与 `SdfKind` 一起决定管线变体。
enum class MaterialKind : std::uint32_t {
    Solid = 0,  ///< 单色填充。
    Linear = 1, ///< 线性渐变。
    Radial = 2, ///< 径向渐变。
    Image = 3,  ///< 位图纹理：源矩形、拉伸/平铺、九宫格与色调。
};

// 着色器契约：这些数值就是 shaders/ui.hlsl 中的专化常量 `SDF_KIND` 与
// `MATERIAL_KIND`。在这里钉死编号，把意外的重新编号变成编译错误，而不是错误的图像。
static_assert(static_cast<std::uint32_t>(SdfKind::Box) == 0);
static_assert(static_cast<std::uint32_t>(SdfKind::Ellipse) == 1);
static_assert(static_cast<std::uint32_t>(SdfKind::ConvexPolygon) == 2);
static_assert(static_cast<std::uint32_t>(SdfKind::Texture) == 3);
static_assert(static_cast<std::uint32_t>(MaterialKind::Solid) == 0);
static_assert(static_cast<std::uint32_t>(MaterialKind::Linear) == 1);
static_assert(static_cast<std::uint32_t>(MaterialKind::Radial) == 2);
static_assert(static_cast<std::uint32_t>(MaterialKind::Image) == 3);

/// @brief 一个实例可承载的凸多边形半平面数
///
/// 取自共享的形状上限，使细分器与实例布局不会各自漂移；凹多边形走路径回退，
/// 该回退尚未实现。
inline constexpr std::uint32_t kMaxPolygonEdges =
    static_cast<std::uint32_t>(jewel::kMaxPolygonEdges);
/// @brief 一个实例承载的渐变停靠点数，更长的渐变会被重采样
inline constexpr std::uint32_t kMaxGradientStops = 4;
/// @brief 一个实例承载的虚线段数，更长的虚线图案按实线绘制
inline constexpr std::uint32_t kMaxDashRuns = 4;

/// @brief 条目绘制形状轮廓的方式
///
/// 同样是专化常量，因此一次绘制不会同时包含描边与填充。
enum class ShapePaint : std::uint32_t {
    Fill = 0, ///< 填充形状内部。
    /// @brief 以轮廓为中心、宽度恒定的带
    Stroke = 1,
    /// @brief 共用一条连续带的四条独立边
    Border = 2,
    /// @brief 形状投下的软阴影，不绘制形状本身
    ///
    /// 颜色取 `stopColors[0]`，`stroke.x` 是边缘过渡半径（场景 DIP）。
    Shadow = 3,
};

/// @brief 一个 SDF 四边形对应的 GPU 实例
///
/// 布局与 shaders/ui.hlsl 中的 `Instance` 完全一致：每个成员都从 16 字节边界
/// 开始，保证 HLSL 结构化缓冲的布局相同。
///
/// 所有长度都是形状局部空间中的 DIP；`transform` 把它们映射到场景空间。
/// @return 不适用：该结构只描述内存布局，没有返回值。
struct alignas(16) InstanceData {
    float localBounds[4]; ///< 图元局部包围盒的 x、y、宽、高。
    float radii[4];       ///< 四角半径，从左上角起顺时针。
    float smoothing[4];   ///< 四角平滑度，从左上角起顺时针。

    float transform[4];   ///< 局部到场景的线性部分，列主序：m11、m12、m21、m22。
    float translation[4]; ///< dx、dy、不透明度、未使用。

    /// @brief 凸多边形的半平面
    ///
    /// 每个槽位为 nx、ny、偏移与切点原点；未使用的槽位存放零法线与一个很大的
    /// 正偏移，使它们永远不会在取最大值时胜出。
    float edges[kMaxPolygonEdges][4];

    float stopColors[kMaxGradientStops][4]; ///< 渐变停靠点颜色，线性直通 alpha 空间。
    /// @brief 渐变停靠点位置，按升序排列
    ///
    /// 首项不大于 0、末项不小于 1，以支持 clamp 扩展方式。
    float stopOffsets[kMaxGradientStops];

    float axis[4];  ///< 线性：起点 xy、终点 xy；径向：圆心 xy、半径 xy。
    float extra[4]; ///< 径向焦点 xy、渐变扩展方式、有效停靠点数量。

    /// @brief 描边参数
    ///
    /// 依次为局部 DIP 单位的线宽、有效虚线段数、虚线相位与标志位
    /// （bit 0 表示线宽不随变换缩放）。阴影（`ShapePaint::Shadow`）复用前三个槽位：
    /// x 是过渡半径，yz 是场景空间的偏移——实例平移里已经加过一次偏移，片元着色器
    /// 再用它把坐标搬回控件自己，求出控件轮廓以裁掉落在控件内部的阴影。
    float stroke[4];
    float dashPattern[kMaxDashRuns];  ///< 虚线的实线与空白长度，超出有效段数补零。
    float borderWidths[4];            ///< 四边宽度：上、右、下、左，单位局部 DIP。
    float borderColors[4][4];         ///< 四边颜色：上、右、下、左。
    /// @brief 四边各自的虚线模式
    ///
    /// 上、右、下、左各有独立模式，超过有效段数的槽位补零。
    float borderDashPattern[4][kMaxDashRuns];
    /// @brief 四边各自的虚线参数
    ///
    /// x 有效段数（0 表示实线）、y 相位、z 与 w 备用。
    float borderDashInfo[4][4];
    float edgeStarts[kMaxPolygonEdges]; ///< 每条多边形边起点处的累计弧长。
    float metrics[4];                 ///< 轮廓周长，另含三个备用槽位。

    /// @brief 图像采样：源矩形 u0、v0、u1、v1（归一化）
    ///
    /// 以下六组字段只在 `MaterialKind::Image` 时被读取，由
    /// `describeImageSampling()` 从画刷算出。
    float imageRect[4];
    /// @brief 图像采样：拉伸适配的 x、y 缩放，平铺方式与标志位
    ///
    /// z 是 `TileMode` 的数值，w 是 `kImageFlag*` 位掩码。
    float imageScale[4];
    float imageBreak[4];      ///< 图像采样：九宫格在目标空间的断点 x1、x2、y1、y2。
    float imageSource[4];     ///< 图像采样：九宫格在源矩形空间的断点 x1、x2、y1、y2。
    float imageTransform[4];  ///< 图像采样：画刷变换线性部分 m11、m12、m21、m22。
    float imageOffset[4];     ///< 图像采样：画刷平移 dx、dy，位图像素宽、高。

    /// @brief 距离场贴图：覆盖的局部 DIP 范围 x、y、宽、高
    ///
    /// 只在 `SdfKind::Texture` 时被读取；贴图与图像画刷共用同一条纹理槽。
    float sdfRect[4];
    /// @brief 距离场贴图：编码范围 DIP、纹素边长 DIP、备用
    float sdfInfo[4];
    /// @brief 描边中线相对轮廓的偏移（局部 DIP，正值外扩），y、z、w 备用
    ///
    /// 解析距离场（矩形/椭圆/凸多边形）在片元着色器里把等宽带整体推出去，因此
    /// "外扩一圈描边"既不改几何也不用放大变换；任意路径在 CPU 侧展开描边，用的也是
    /// `StrokeStyle::offset`。
    float strokeOffset[4];
};

static_assert(std::is_trivially_copyable_v<InstanceData>);
static_assert(sizeof(InstanceData) == 752, "InstanceData must match shaders/ui.hlsl");
static_assert(offsetof(InstanceData, localBounds) == 0);
static_assert(offsetof(InstanceData, radii) == 16);
static_assert(offsetof(InstanceData, smoothing) == 32);
static_assert(offsetof(InstanceData, transform) == 48);
static_assert(offsetof(InstanceData, translation) == 64);
static_assert(offsetof(InstanceData, edges) == 80);
static_assert(offsetof(InstanceData, stopColors) == 208);
static_assert(offsetof(InstanceData, stopOffsets) == 272);
static_assert(offsetof(InstanceData, axis) == 288);
static_assert(offsetof(InstanceData, extra) == 304);
static_assert(offsetof(InstanceData, stroke) == 320);
static_assert(offsetof(InstanceData, dashPattern) == 336);
static_assert(offsetof(InstanceData, borderWidths) == 352);
static_assert(offsetof(InstanceData, borderColors) == 368);
static_assert(offsetof(InstanceData, borderDashPattern) == 432);
static_assert(offsetof(InstanceData, borderDashInfo) == 496);
static_assert(offsetof(InstanceData, edgeStarts) == 560);
static_assert(offsetof(InstanceData, metrics) == 592);
static_assert(offsetof(InstanceData, imageRect) == 608);
static_assert(offsetof(InstanceData, imageScale) == 624);
static_assert(offsetof(InstanceData, imageBreak) == 640);
static_assert(offsetof(InstanceData, imageSource) == 656);
static_assert(offsetof(InstanceData, imageTransform) == 672);
static_assert(offsetof(InstanceData, imageOffset) == 688);
static_assert(offsetof(InstanceData, sdfRect) == 704);
static_assert(offsetof(InstanceData, sdfInfo) == 720);
static_assert(offsetof(InstanceData, strokeOffset) == 736);

/// @brief 字形图集页面的采样方式
///
/// 取值来自共享的字形格式，作为专化常量烘进字形管线，渲染器与光栅化器因此不会
/// 产生分歧。

/// @brief SDF 编码在像素上的展开宽度
///
/// FreeType 的 SDF 渲染器写入 `128 +- distance / spread * 127`，着色器必须使用与
/// 光栅化器相同的常量。
inline constexpr float kGlyphSdfSpread = 8.0f;

/// @brief 一个定位好的字形四边形
///
/// 布局与 shaders/text.hlsl 中的 `Glyph` 完全一致：80 字节，按 16 字节对齐分块。
/// @return 不适用：该结构只描述内存布局，没有返回值。
struct alignas(16) GlyphInstance {
    float rect[4];      ///< 四边形在字形自身空间中的 x、y、宽、高。
    float uv[4];        ///< 图集页面内的 u0、v0、u1、v1。
    float transform[4]; ///< 字形到场景的线性部分，列主序：m11、m12、m21、m22。
    float color[4];     ///< 直通 alpha 的绘制颜色。

    float translation[2];    ///< 线性变换之后施加的场景偏移，单位 DIP。
    std::uint32_t layer = 0; ///< 四边形采样的图集数组层，0..3。
    std::uint32_t flags = 0; ///< 该四边形所采样页面的 `GlyphFormat`。
};

static_assert(std::is_trivially_copyable_v<GlyphInstance>);
static_assert(sizeof(GlyphInstance) == 80, "GlyphInstance must match shaders/text.hlsl");
static_assert(offsetof(GlyphInstance, rect) == 0);
static_assert(offsetof(GlyphInstance, uv) == 16);
static_assert(offsetof(GlyphInstance, transform) == 32);
static_assert(offsetof(GlyphInstance, color) == 48);
static_assert(offsetof(GlyphInstance, translation) == 64);
static_assert(offsetof(GlyphInstance, layer) == 72);
static_assert(offsetof(GlyphInstance, flags) == 76);

} // namespace jewel::render
