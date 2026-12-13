#pragma once

/// @file
/// @brief 把控件树或显示列表合成为场景快照的内部接口。
///
/// 控件只知道 `PaintContext`，渲染器只知道 `render::SceneSnapshot`，本文件是
/// 两者之间的接缝，仅属于 `jewel_ui` 内部。
///
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。

#include <jewel/ui/paint_context.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <render/api/scene.hpp>

/// @brief JewelUI 顶层命名空间
namespace jewel {

/// @brief 控件树中的运行时对象，定义在公开的 `ui` 模块
class Widget;

/// @brief 场景构建的内部实现细节
namespace detail {

/// @brief 字形缓存，定义在 `text` 模块
class GlyphCache;

/// @brief 场景构建中不来自录制内容的输入
struct SceneBuildOptions {
    Size viewport; ///< 目标尺寸，单位 DIP。
    float dpiScale = 1.0f; ///< DPI 缩放，默认 1。
    std::uint64_t epoch = 0; ///< 场景纪元，默认 0，供后端丢弃视口相关状态。
    render::ClearColor clearColor{}; ///< 清屏色。
    /// @brief 是否输出增量脏区
    ///
    /// 为 `true` 时脏区列出录制触及的区域，而不是整个目标；帧循环切换到
    /// 增量重绘后才启用。
    bool incrementalDamage = false;
};

/// @brief 一次场景构建的统计，供诊断与测试使用
struct PaintStats {
    std::size_t commands = 0; ///< 显示列表携带的指令数。
    std::size_t shapes = 0; ///< 形状实例数。
    std::size_t strokes = 0; ///< 描边实例数。
    std::size_t borders = 0; ///< 逐边边框实例数。
    std::size_t shadows = 0; ///< 阴影实例数。
    std::size_t texts = 0; ///< 文本绘制数。
    std::size_t glyphs = 0; ///< 进入场景的字形四边形数。
    std::size_t layers = 0; ///< 图层数。
    std::size_t clips = 0; ///< 裁剪数。
    std::size_t droppedPaints = 0; ///< 当前管线无法绘制其画刷的指令数。
    std::size_t clippedOut = 0; ///< 被裁剪完全移除的指令数。
};

/// @brief 记录绘制过程并把记录转换为场景快照
///
/// 拥有字形缓存，因此文本在构建不可变场景时完成光栅化，而不是在控件绘制时。
/// @par 线程安全
/// 仅限 UI 线程。
/// @par 生命周期
/// 快照按值持有几何数据；图集页由合成器维护，渲染前不得销毁合成器。
class SceneComposer {
public:
    /// @brief 构造合成器，自带一份字形图集
    ///
    /// 单独使用（测试、单窗口工具）时够用。窗口不这样建：同一台设备上的所有窗口必须共用
    /// 一份图集，否则各窗口的页号与图层号会互相覆盖（见 `SceneComposer(GlyphCache&)`）。
    SceneComposer();

    /// @brief 构造合成器，使用外部提供的共享字形图集
    ///
    /// 设备端的图集纹理与页账本本来就是全局一份（`uploadedVersion` 按页号记账，图层数
    /// 固定），因此页的分配也必须是全局一份。窗口据此共用渲染服务的图集。
    /// @param[in] glyphs 共享字形缓存，必须比合成器活得久。
    explicit SceneComposer(GlyphCache& glyphs);

    /// @brief 销毁合成器及其字形缓存
    ~SceneComposer();

    /// @brief 禁止复制：合成器持有字形缓存
    SceneComposer(const SceneComposer&) = delete;

    /// @brief 禁止复制赋值：合成器持有字形缓存
    SceneComposer& operator=(const SceneComposer&) = delete;

    /// @brief 绘制控件树并构建一帧
    /// @pre 控件树已完成布局。
    /// @param[in] root 绘制根控件。
    /// @param[in] options 构建参数。
    /// @return 不可变场景；根控件没有包围盒时返回空场景。
    render::SceneSnapshot build(Widget& root, const SceneBuildOptions& options);

    /// @brief 从已有显示列表构建一帧
    ///
    /// 除填写字形缓存外，结果是列表与 `options` 的纯函数。
    /// @param[in] list 要构建的显示列表。
    /// @param[in] options 构建参数。
    /// @return 不可变场景。
    render::SceneSnapshot build(const DisplayList& list, const SceneBuildOptions& options);

    /// @brief 最近一次构建的统计
    /// @return 统计结果的引用，在下一次构建前有效。
    const PaintStats& stats() const noexcept;

    /// @brief 最近一帧引用的图集页数
    /// @return 图集页数。
    std::size_t atlasPageCount() const noexcept;

private:
    /// @brief 合成器实现，定义在 `scene_builder.cpp`
    class Impl;
    std::unique_ptr<Impl> impl_; ///< 实现指针，构造时创建。
};

} // namespace detail
} // namespace jewel
