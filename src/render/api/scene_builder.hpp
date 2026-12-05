#pragma once

/// @file
/// @brief 场景压平内部接口：剔除、实例化与批次划分
///
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。

#include <cstdint>
#include <optional>
#include <jewel/graphics/bitmap.hpp>
#include <render/api/instance.hpp>
#include <render/api/scene.hpp>
#include <vector>

/// @brief 渲染层：把场景快照压平为 GPU 实例与绘制批次
namespace jewel::render {

/// @brief 不属于任何离屏合成组的实例标记
inline constexpr std::uint32_t kRootLayerSpan = 0xFFFFFFFFu;

/// @brief 一个离屏合成组在实例流中的范围
///
/// 场景构建器把图层覆盖的条目区间换算成实例区间，后端据此把这一段渲染到离屏纹理，
/// 再按 `opacity` 合成回父目标。嵌套组只在自己的父组范围内出现。
struct LayerSpan {
    std::uint32_t parent = kRootLayerSpan; ///< 外层组的下标；顶层组为 `kRootLayerSpan`。
    std::uint32_t firstInstance = 0;       ///< 组内第一个实例。
    std::uint32_t instanceCount = 0;       ///< 组内实例数量，含嵌套组。
    std::uint32_t depth = 0;               ///< 嵌套深度，顶层组为 0。
    float opacity = 1.0f;                  ///< 整组不透明度，0..1。
    float blurRadius = 0.0f;               ///< 整组模糊半径，单位 DIP；0 表示不模糊。
    /// @brief 组内实例的场景空间包围盒
    ///
    /// 模糊与合成都限制在它外扩 `blurRadius` 之后的范围内：模糊效果不会渗到组之外。
    Rect bounds;
    /// @brief 组打开时生效的裁剪矩形
    ///
    /// 有裁剪时合成只在这个矩形内发生，模糊不会溢出被裁剪的容器（例如卡片边框）。
    std::optional<Rect> clip;
};

/// @brief 一个批次绘制的内容种类
///
/// 字形与形状使用不同的管线与实例流，因此种类排在批次键的首位。
enum class DrawKind : std::uint8_t {
    Shape, ///< 解析形状。
    Glyph  ///< 字形四边形。
};

/// @brief 在同一目标内强制切换绘制调用的全部条件
struct BatchKey {
    DrawKind kind = DrawKind::Shape;                ///< 批次种类。
    SdfKind sdfKind = SdfKind::Box;                 ///< 仅形状批次：距离函数种类。
    MaterialKind materialKind = MaterialKind::Solid; ///< 仅形状批次：材质。
    ShapePaint paint = ShapePaint::Fill;            ///< 仅形状批次：绘制部位。
    /// @brief 仅形状批次：所属的离屏合成组
    ///
    /// 图层边界必须切断批次，否则合成组无法按实例区间离屏渲染；
    /// `kRootLayerSpan` 表示不在任何组内。
    std::uint32_t layer = kRootLayerSpan;
    GlyphFormat glyphFormat = GlyphFormat::Alpha8;  ///< 仅字形批次：管线采样的图集格式。
    /// @brief 仅形状批次：图像纹理槽
    ///
    /// 图像材质在描述符集里绑定纹理，因此槽位不同必须换批次。
    std::uint32_t imageSlot = 0;
    /// @brief 是否启用剪裁
    ///
    /// 为 `false` 时下面四个边界字段无意义。
    bool clipped = false;
    std::int32_t left = 0;   ///< 剪裁矩形左边，单位像素。
    std::int32_t top = 0;    ///< 剪裁矩形上边，单位像素。
    std::int32_t right = 0;  ///< 剪裁矩形右边，单位像素。
    std::int32_t bottom = 0; ///< 剪裁矩形下边，单位像素。

    friend bool operator==(const BatchKey&, const BatchKey&) = default;
};

/// @brief 一个绘制批次覆盖的实例区间
struct DrawBatch {
    BatchKey key; ///< 批次的绘制状态。
    /// @brief 首个实例的下标
    ///
    /// 形状批次指向 `BuiltScene::instances`，字形批次指向
    /// `BuiltScene::glyphInstances`。
    std::uint32_t firstInstance = 0;
    std::uint32_t instanceCount = 0; ///< 实例数量。
};

/// @brief 一帧的压平统计，用于诊断与性能分析
struct SceneStats {
    std::uint32_t submitted = 0;     ///< 快照携带的条目数。
    std::uint32_t drawn = 0;         ///< 进入实例缓冲的条目数。
    std::uint32_t dropped = 0;       ///< 因不可绘制或被剔除而丢弃的条目数。
    std::uint32_t clipped = 0;       ///< 带剪裁矩形的已绘制条目数。
    std::uint32_t glyphs = 0;        ///< 进入字形实例缓冲的字形数。
    std::uint32_t glyphsDropped = 0; ///< 因空或被剪掉而丢弃的字形数。
};

/// @brief 一帧可以同时采样的图像数量
///
/// 每个槽对应一个描述符集，槽位越多绑定开销越大；超出的图像按丢弃处理。
inline constexpr std::uint32_t kMaxImageSlots = 16;

/// @brief `SceneSnapshot` 压平后的 GPU 就绪形式
///
/// 实例按提交顺序排列，绘制顺序保持不变：相邻且键相同的条目合并为一个批次，任何
/// 条目都不会被重排。
struct BuiltScene {
    std::vector<InstanceData> instances;       ///< 形状实例。
    std::vector<GlyphInstance> glyphInstances; ///< 字形实例。
    std::vector<DrawBatch> batches;            ///< 覆盖上述实例的绘制调用。
    /// @brief 本帧要采样的位图
    ///
    /// 下标就是 `BatchKey::imageSlot`：按位图身份去重，同一张图在一帧内只占一个槽。
    std::vector<Bitmap> images;
    /// @brief 离屏合成组的实例范围
    ///
    /// 按 `SceneSnapshot::layers` 的顺序排列，父组总在子组之前。
    std::vector<LayerSpan> layers;
    SceneStats stats; ///< 压平统计。
};

/// @brief 把 DIP 长度向上取整到整设备像素
///
/// 剪裁与包围盒都向外取整，保证不会因为取整而收缩。
/// @param[in] dip 待取整的长度，单位 DIP。
/// @param[in] dpiScale 设备像素与 DIP 的比值。
/// @return 不小于输入值的整数像素数。
std::int32_t pixelCeil(float dip, float dpiScale) noexcept;

/// @brief 把 DIP 长度向下取整到整设备像素
/// @param[in] dip 待取整的长度，单位 DIP。
/// @param[in] dpiScale 设备像素与 DIP 的比值。
/// @return 不大于输入值的整数像素数。
std::int32_t pixelFloor(float dip, float dpiScale) noexcept;

/// @brief 纯 CPU 的压平过程：剔除、形状压平、渐变重采样与分批
///
/// 每帧对全部条目做一次线性遍历，调用方应固定在渲染线程上调用。
/// @param[in] scene 待压平的场景快照。
/// @return 实例与批次；空场景返回空实例列表与空批次列表。
BuiltScene buildScene(const SceneSnapshot& scene);

} // namespace jewel::render
