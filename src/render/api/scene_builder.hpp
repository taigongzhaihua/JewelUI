#pragma once

/// @file
/// @brief 场景压平内部接口：剔除、实例化与批次划分
///
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。

#include <cstdint>
#include <memory>
#include <optional>
#include <jewel/graphics/bitmap.hpp>
#include <render/api/instance.hpp>
#include <render/api/scene.hpp>
#include <vector>

/// @brief 渲染层：把场景快照压平为 GPU 实例与绘制批次
namespace jewel::render {

/// @brief 不属于任何离屏合成组的实例标记
inline constexpr std::uint32_t kRootLayerSpan = 0xFFFFFFFFu;

/// @brief 图层裁剪遮罩的解析种类
///
/// 合成时用它把内容与模糊遮罩在裁剪几何内：条目几何已经与裁剪求交，遮罩裁的是
/// 模糊扩散到形状之外的那一部分。
enum class ClipMaskKind : std::uint8_t {
    Rect,    ///< 直角矩形：剪刀矩形已经精确，不需要遮罩。
    Box,     ///< 圆角矩形：四角半径见 `LayerSpan::clipRadii`。
    Ellipse, ///< 椭圆：内切于裁剪矩形。
    Sdf      ///< 路径距离场贴图：任意路径与布尔结果。
};

/// @brief 一个离线合成组在实例流中的范围
///
/// 场景构建器把图层覆盖的条目区间换算成实例区间，后端据此把这一段渲染到离屏纹理，
/// 再按 `opacity` 合成回父目标。嵌套组只在自己的父组范围内出现。
struct LayerSpan {
    std::uint32_t parent = kRootLayerSpan; ///< 外层组的下标；顶层组为 `kRootLayerSpan`。
    std::uint32_t firstInstance = 0;       ///< 组内第一个实例。
    std::uint32_t instanceCount = 0;       ///< 组内实例数量，含嵌套组。
    std::uint32_t firstGlyph = 0;          ///< 组内第一个字形实例。
    std::uint32_t glyphCount = 0;          ///< 组内字形实例数量，含嵌套组。
    std::uint32_t depth = 0;               ///< 嵌套深度，顶层组为 0。
    float opacity = 1.0f;                  ///< 整组不透明度，0..1。
    float blurRadius = 0.0f;               ///< 整组模糊半径，单位 DIP；0 表示不模糊。
    /// @brief 背景模糊（模糊画刷）半径，单位 DIP；0 表示不模糊
    ///
    /// 模糊对象是组之前已经画好的父目标内容：先把它拷贝出来模糊，再按组裁剪填回，
    /// 组内容最后叠加在上面。
    float backdropBlurRadius = 0.0f;
    /// @brief 亚克力噪点的不透明度，0 表示不加噪点
    float noiseOpacity = 0.0f;
    /// @brief 背景的明度修正，取值 -1..1，0 表示不修正
    float luminosity = 0.0f;
    /// @brief 背景的饱和度修正，1 表示不改变，0 表示完全去饱和
    float saturation = 1.0f;
    /// @brief 背景采样越界时的边缘方式
    EdgeMode edge = EdgeMode::Clamp;
    /// @brief 组内实例的场景空间包围盒
    ///
    /// 模糊与合成都限制在它外扩 `blurRadius` 之后的范围内：模糊效果不会渗到组之外。
    Rect bounds;
    /// @brief 组打开时生效的裁剪矩形
    ///
    /// 有裁剪时合成只在这个矩形内发生，模糊不会溢出被裁剪的容器（例如卡片边框）。
    std::optional<Rect> clip;
    /// @brief 裁剪遮罩的解析种类
    ///
    /// 非 `Rect` 时合成用形状覆盖度遮罩代替直角边界：模糊与组内容因此落在裁剪
    /// 几何内。`Sdf` 用路径距离场贴图，覆盖任意路径与布尔结果。
    ClipMaskKind clipMask = ClipMaskKind::Rect;
    /// @brief 圆角矩形的四角半径，单位 DIP；仅 `ClipMaskKind::Box` 使用。
    CornerRadii clipRadii;
    /// @brief 距离场遮罩的位图槽；仅 `ClipMaskKind::Sdf` 使用。
    std::uint32_t clipMaskSlot = 0;
    /// @brief 距离场遮罩覆盖的场景空间范围，单位 DIP；仅 `ClipMaskKind::Sdf` 使用。
    Rect clipMaskCover;
    /// @brief 距离场遮罩的编码范围，单位 DIP；仅 `ClipMaskKind::Sdf` 使用。
    float clipMaskRange = 1.0f;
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
    /// @brief 因图像纹理槽用尽而丢弃的条目数
    ///
    /// 非 0 表示这一帧的位图种类超过 `kMaxImageSlots`，属于降级路径。
    std::uint32_t imageOverflow = 0;
};

/// @brief 一帧可以同时采样的图像数量
///
/// 每个槽是着色器里纹理数组的一个下标，槽位多了只多占描述符，不再带来批次断裂。
/// 超出的图像按丢弃处理。
inline constexpr std::uint32_t kMaxImageSlots = 64;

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

/// @brief 压平缓存生效的条目数门槛
///
/// 小场景逐帧全量压平只要几十微秒，缓存查找反而更贵；条目多到这个量级时，一次
/// 全量压平开始进入毫秒级，按块复用才划算。
inline constexpr std::size_t kFlattenCacheMinItems = 1024;

/// @brief 压平缓存保留的块数上限
///
/// 单帧块数超限时直接线性压平，跨帧累计超限时丢弃最久未用的块。
/// 块本身由共享指针持有，因此缓存时长也决定了这些条目
/// 序列的存活时间。
inline constexpr std::size_t kFlattenCacheMaxBlocks = 512;

/// @brief 按块跨帧复用压平结果的压平器
///
/// 场景条目由不可变块拼成，没变过的子树跨帧共享同一块指针。压平器因此把每个冻结
/// 块的压平结果（实例、批次、图像槽、图层包围盒与统计）缓存下来，下一帧遇到同一个
/// 块时只把实例整块搬过去，跳过逐条目的形状解析、剔除、SDF 烘焙与渐变重采样。
///
/// 可缓存的块必须与周围场景无关，因此拼接时会校验三件事：DPI 与视口一致、条目归属
/// 的图层游程一致、图层父链一致。任一不符就丢掉该块的缓存并就地重压；整帧图像槽
/// 超过 `kMaxImageSlots` 时整体退回一次全量压平，结果与不缓存时逐字节相同。
///
/// @par 线程安全
/// 绑定渲染线程：内部持有跨帧状态，不可并发调用。
class SceneFlattenCache {
public:
    /// @brief 构造空缓存
    SceneFlattenCache();
    /// @brief 析构
    ~SceneFlattenCache();
    /// @brief 移动构造
    /// @param[in,out] other 被移动的缓存。
    SceneFlattenCache(SceneFlattenCache&& other) noexcept;
    /// @brief 移动赋值
    /// @param[in,out] other 被移动的缓存。
    /// @return 自身引用。
    SceneFlattenCache& operator=(SceneFlattenCache&& other) noexcept;
    /// @brief 复制构造被删除：缓存持有跨帧状态
    SceneFlattenCache(const SceneFlattenCache&) = delete;
    /// @brief 复制赋值被删除：缓存持有跨帧状态
    /// @return 自身引用。
    SceneFlattenCache& operator=(const SceneFlattenCache&) = delete;

    /// @brief 压平一帧场景
    ///
    /// 结果写入 `out`，`out` 的容量跨帧保留，避免每帧重新分配实例缓冲。
    /// @param[in] scene 待压平的场景快照。
    /// @param[out] out 本帧的输出；调用前的内容被覆盖。
    void build(const SceneSnapshot& scene, BuiltScene& out);

    /// @brief 丢弃全部缓存块
    void clear();

    /// @brief 最近一次统计中命中缓存的块数
    /// @return 块数。
    std::uint32_t reusedBlocks() const noexcept;

    /// @brief 最近一次统计中重压的块数
    /// @return 块数。
    std::uint32_t rebuiltBlocks() const noexcept;

    /// @brief 当前保留的缓存块数
    /// @return 块数。
    std::uint32_t cachedBlocks() const noexcept;

private:
    struct State;
    std::unique_ptr<State> state_;
};


} // namespace jewel::render
