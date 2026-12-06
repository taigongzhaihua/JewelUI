#pragma once

/// @file
/// @brief 场景快照内部接口：UI 线程向渲染线程传递的帧描述
///
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。

#include <jewel/graphics/border_style.hpp>
#include <jewel/graphics/brush.hpp>
#include <jewel/graphics/color.hpp>
#include <jewel/graphics/composited_opacity.hpp>
#include <jewel/graphics/geometry.hpp>
#include <jewel/graphics/shadow_style.hpp>
#include <jewel/graphics/shape.hpp>
#include <jewel/graphics/stroke_style.hpp>
#include <jewel/graphics/transform.hpp>

#include <algorithm>
#include <cstdint>
#include <memory>
#include <optional>
#include <render/api/instance.hpp>
#include <vector>

/// @brief 渲染层：场景项、图集快照与帧快照
namespace jewel::render {

/// @brief 线性 RGBA 颜色
///
/// 后端负责把它编码为交换链的图像格式。
struct ClearColor {
    float r = 0.0f; ///< 红分量，取值 0..1。
    float g = 0.0f; ///< 绿分量，取值 0..1。
    float b = 0.0f; ///< 蓝分量，取值 0..1。
    float a = 1.0f; ///< alpha 分量，取值 0..1。

    friend bool operator==(const ClearColor&, const ClearColor&) = default;
};

/// @brief 画入场景的一个解析形状
///
/// UI 层生成这些条目，渲染线程只把它们转成 GPU 实例，从不访问可视化树。
///
/// 一个条目就是一次绘制操作：带描边的卡片会依次发布填充条目与描边条目，使批次键、
/// 剔除与实例布局保持一致。
struct ShapeItem {
    Shape shape; ///< 形状几何，单位 DIP。
    /// @brief 直通 alpha 画刷
    ///
    /// 画刷为 `Brush::None` 时该条目被剔除。
    Brush brush;
    Transform2D transform = Transform2D::identity(); ///< 形状空间到场景空间，单位 DIP。
    float opacity = 1.0f;     ///< 与画刷不透明度相乘，0 会剔除该条目。
    std::optional<Rect> clip; ///< 场景空间中的轴对齐剪裁，按剪刀矩形应用。
    ShapePaint paint = ShapePaint::Fill; ///< 该条目绘制形状的哪个部位。
    /// @brief `ShapePaint::Stroke` 使用的线宽、连接与虚线
    ///
    /// 描边自带画刷，此时上面的 `brush` 不再使用。
    StrokeStyle stroke;
    BorderStyle border; ///< `ShapePaint::Border` 使用的逐边宽度、画刷与虚线。
    ShadowStyle shadow; ///< `ShapePaint::Shadow` 的颜色、过渡半径与偏移。
};

/// @brief 采样图集页面某一区域的定位字形四边形
struct GlyphQuad {
    Rect bounds{}; ///< 字形自身空间中的四边形，通常是 (0, 0, 宽, 高)，单位 DIP。
    Rect uv{};     ///< 页面内的归一化区域。
    Transform2D transform = Transform2D::identity(); ///< 字形空间到场景空间，单位 DIP。
    Color color{1.0f, 1.0f, 1.0f, 1.0f}; ///< 直通 alpha 颜色。
    std::uint32_t layer = 0;             ///< 要采样的数组层，0..3，由图集构建方决定。
};

/// @brief 共用一种图集格式与剪裁矩形的字形集合
///
/// 同一集合内的字形会合批。
struct GlyphItem {
    GlyphFormat format = GlyphFormat::Alpha8; ///< 图集页面格式。
    std::optional<Rect> clip; ///< 场景空间中的轴对齐剪裁，按剪刀矩形应用。
    std::vector<GlyphQuad> glyphs; ///< 按提交顺序排列的字形。
};

/// @brief 一张纹理数组容纳的图集层数
///
/// 生产方必须把 `GlyphQuad::layer` 与 `AtlasPageSnapshot::layer` 保持在该值以下，
/// 超出部分由后端静默丢弃。
inline constexpr std::uint32_t kMaxAtlasLayers = 4;

/// @brief 一张 CPU 图集页的快照
///
/// 后端只在版本号变化时重新上传，静态帧因此只需复制指针。
struct AtlasPageSnapshot {
    std::uint32_t id = 0;     ///< 生产方页面标识，仅用于跟踪已上传版本。
    std::uint32_t layer = 0;  ///< 所在数组层，0..3，由 `GlyphQuad::layer` 选择。
    std::uint32_t width = 0;  ///< 页面宽度，单位像素。
    std::uint32_t height = 0; ///< 页面高度，单位像素。
    GlyphFormat format = GlyphFormat::Alpha8; ///< 页面像素格式。
    std::uint64_t version = 0; ///< 内容版本号，递增即表示像素已更新。
    /// @brief 页面像素，按行紧密排列
    ///
    /// Alpha8 与 Distance 格式每像素 1 字节，Color 格式每像素 4 字节；多个快照
    /// 可以共享同一个缓冲区。
    std::shared_ptr<const std::vector<std::uint8_t>> pixels;
};

/// @brief 由 `PaintContext::pushLayer` 产生的一个离屏合成组
///
/// 层可以嵌套：`parent` 指向外层，`kRootLayer` 表示目标本身。`firstItem` 与
/// `itemCount` 按画家顺序圈定该层覆盖的形状条目，后端可以把这一片段渲染到离屏
/// 纹理，再用 `opacity` 与 `blurRadius` 合成。尚未实现层合成的后端可以忽略这个
/// 列表；生产方会保持逐条目透明度的保守取值，使画面仍然正确。
struct SceneLayer {
    /// @brief 顶层组的父层标识
    static constexpr std::uint32_t kRootLayer = 0xFFFFFFFFu;

    std::uint32_t parent = kRootLayer; ///< 外层层的下标，顶层组为 `kRootLayer`。
    float opacity = 1.0f;              ///< 整组不透明度，取值 0..1。
    float blurRadius = 0.0f;           ///< 类高斯模糊半径，单位 DIP，0 表示不模糊。
    /// @brief 背景模糊（模糊画刷）半径，单位 DIP，0 表示不模糊
    ///
    /// 模糊的对象是组之前已经画好的父层内容；组内容随后叠加在模糊后的背景之上。
    float backdropBlurRadius = 0.0f;
    /// @brief 亚克力噪点的不透明度，0 表示不加噪点
    ///
    /// 合成时按设备像素叠加单像素噪点，是 `AcrylicBrush` 材质的一部分。
    float noiseOpacity = 0.0f;
    /// @brief 背景的明度修正，取值 -1..1，0 表示不修正
    ///
    /// 在 tint 之前作用在模糊后的背景上：正数向白色提亮，负数向黑色压暗。
    float luminosity = 0.0f;
    /// @brief 背景的饱和度修正，1 表示不改变，0 表示完全去饱和
    float saturation = 1.0f;
    /// @brief 背景采样越界时的边缘方式（模糊画刷）
    EdgeMode edge = EdgeMode::Clamp;
    std::optional<Rect> clip;          ///< 组打开时生效的场景空间剪刀矩形。
    /// @brief 组打开时生效的裁剪形状（场景空间）
    ///
    /// 条目几何已经与它求交，这里给合成器用来生成形状遮罩：模糊扩散到裁剪几何
    /// 之外的部分由遮罩裁掉。空形状表示直角矩形（剪刀矩形已经精确）。
    Shape clipShape;
    std::uint32_t firstItem = 0;       ///< 该组覆盖的第一个形状条目下标。
    std::uint32_t itemCount = 0;       ///< 该组覆盖的条目数量。
};

/// @brief 合成器动画通道：某个条目的一项合成属性由渲染线程逐帧采样
///
/// UI 线程记录一次就退出，渲染线程按共享的 `FrameClock` 求值并写回条目，因此过渡
/// 期间既不需要重建场景，也不需要重录显示列表。
struct AnimationChannel {
    std::uint32_t item = 0; ///< `SceneSnapshot::items` 中的下标。
    CompositorFade fade;    ///< 该条目的合成不透明度过渡。
};

/// @brief 合成器动画通道表
///
/// 按条目下标索引；每帧呈现前由渲染线程采样写回 `ShapeItem::opacity`。
struct AnimationChannelTable {
    std::vector<AnimationChannel> channels; ///< 本帧要采样的通道。

    /// @brief 通道表是否为空。
    /// @return 没有任何通道时为 `true`。
    bool empty() const noexcept { return channels.empty(); }

    /// @brief 把某一时刻的采样值写回条目。
    ///
    /// 越界的条目（场景已被替换）直接跳过。
    /// @param[in,out] items 场景条目，按通道下标写入合成不透明度。
    /// @param[in] now 采样时刻。
    void apply(std::vector<ShapeItem>& items, FrameTimePoint now) const {
        for (const AnimationChannel& channel : channels) {
            if (channel.item < items.size()) {
                items[channel.item].opacity = channel.fade.sample(now);
            }
        }
    }

    /// @brief 是否还有通道在采样。
    /// @param[in] now 判断时刻。
    /// @return 至少一个通道尚未结束时为 `true`。
    bool liveAt(FrameTimePoint now) const {
        for (const AnimationChannel& channel : channels) {
            if (!channel.fade.finished(now)) {
                return true;
            }
        }
        return false;
    }
};

/// @brief 渐变查找纹理表
///
/// 在合成器于渲染线程重采样渐变（M6-S6.5）之前保持为空；此前场景构建器把渐变
/// 色标直接烘进形状实例。
struct GradientTable {};

/// @brief 自上一帧以来目标上发生变化的区域
///
/// 用于失效缓存背景与按剪刀矩形清屏。
struct DamageRegion {
    /// @brief 是否需要重新合成整个目标
    ///
    /// 为 `true` 时 `rects` 仅供参考。
    bool entireTarget = true;
    /// @brief 全部受损矩形的并集
    ///
    /// 没有受损内容时为空矩形。
    Rect bounds;
    /// @brief 逐个受损矩形
    ///
    /// 允许用粗略的并集代替精确区域。
    std::vector<Rect> rects;

    /// @brief 加入一个矩形并扩展 `bounds`
    ///
    /// 宽或高非正的矩形被忽略，调用方无需预先过滤。
    /// @param[in] rect 新增的受损矩形，单位 DIP。
    void add(Rect rect) {
        if (!(rect.width > 0.0f) || !(rect.height > 0.0f)) {
            return;
        }
        if (rects.empty()) {
            bounds = rect;
        } else {
            const float left = std::min(bounds.x, rect.x);
            const float top = std::min(bounds.y, rect.y);
            const float right = std::max(bounds.right(), rect.right());
            const float bottom = std::max(bounds.bottom(), rect.bottom());
            bounds = Rect{left, top, right - left, bottom - top};
        }
        rects.push_back(rect);
    }

    /// @brief 重置为“整个目标受损”并清空矩形列表
    void clear() {
        entireTarget = true;
        bounds = Rect{};
        rects.clear();
    }
};

/// @brief 交给渲染线程的不可变逐帧描述
///
/// 层、剪裁栈与受损区域随合成器逐步补齐；快照本身不持有任何 GPU 资源。
struct SceneSnapshot {
    ClearColor clearColor{0.055f, 0.063f, 0.078f, 1.0f}; ///< 清屏颜色。
    /// @brief 视口派生状态的版本号
    ///
    /// 每次缩放、DPI 或主题变化都会递增，后端据此丢弃按旧视口推导出的状态。
    std::uint64_t epoch = 0;
    Size viewport; ///< 目标尺寸，单位 DIP；场景坐标同样使用 DIP。
    /// @brief 构建场景时使用的布局尺寸
    ///
    /// 在布局与呈现解耦（异步缩放，M6-S7.2）之前与 `viewport` 相等。
    Size layoutSize;
    float dpiScale = 1.0f; ///< 每 DIP 的设备像素数，编码器用它换算剪裁与抗锯齿宽度。
    std::vector<ShapeItem> items; ///< 画家顺序：后面的条目覆盖前面的条目。
    std::vector<SceneLayer> layers; ///< 合成组，每组覆盖 `items` 的一段连续区间。
    /// @brief 字形运行
    ///
    /// 字形在 `items` 之后绘制；形状与文本交错需要合成器的统一条目流（M5），在
    /// 此之前文本总是位于最上层。
    std::vector<GlyphItem> glyphs;
    /// @brief `glyphs` 引用的图集页面
    ///
    /// 以页面标识关联，同一页面在一帧内只需出现一次。
    std::vector<AtlasPageSnapshot> atlasPages;
    AnimationChannelTable channels; ///< 合成器动画通道，每帧由渲染线程采样。
    GradientTable gradients;        ///< 渐变查找纹理，M6-S6.5 前为空。
    DamageRegion damage;            ///< 自上一帧以来的变化。
};

} // namespace jewel::render
