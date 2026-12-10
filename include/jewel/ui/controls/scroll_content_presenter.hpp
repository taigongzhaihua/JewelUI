#pragma once

/// @file
/// @brief 滚动视口的正文容器 `ScrollContentPresenter`。

// MSVC 未启用 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/core/geometry.hpp>
#include <jewel/ui/content_control.hpp>

#include <cstdint>

namespace jewel {

/// @brief 滚动视口的正文容器：偏移的唯一持有者。
///
/// 它自己的边界就是视口：内容按 `-scrollOffset()` 摆在里面，多出来的部分被
/// `clipToBounds()` 同时挡在绘制和命中之外。因此滚动条只要画在它旁边，就不会被溢出的
/// 内容盖住，也不需要额外的裁剪 API。
///
/// @par 偏移是核心状态
/// `scrollTo()`/`scrollBy()` 写入的偏移会被夹到 `[0, extent - viewport]`，然后
/// `invalidateArrange()`：内容要挪位置，这是一次排列变化，不是重绘。
///
/// @par 线程安全
/// 仅限 UI 线程。
class JEWEL_API ScrollContentPresenter : public ContentControl {
public:
    /// @brief 构造正文容器，两个轴都可滚。
    ScrollContentPresenter();

    /// @brief 在指定调度器上构造正文容器。
    /// @param[in] dispatcher 绑定到 UI 线程的调度器。
    explicit ScrollContentPresenter(Dispatcher& dispatcher);

    /// @brief 销毁正文容器。
    ~ScrollContentPresenter() override;

    /// @brief 该类型的运行时标识。
    /// @return `ScrollContentPresenter` 的 `TypeId`。
    static TypeId typeTag() noexcept { return typeIdOf<ScrollContentPresenter>(); }

    /// @brief 实例的运行时类型标识。
    /// @return 恒为 `typeTag()`。
    TypeId typeId() const noexcept override { return typeTag(); }

    /// @brief 把视图移动到指定偏移。
    ///
    /// 偏移量夹在可滚范围内：调用方无法滚过内容边界。
    /// @param offset 目标偏移，单位 DIP，原点在内容左上角。
    void scrollTo(Point offset);

    /// @brief 在当前偏移上累加增量。
    /// @param delta 增量，单位 DIP。
    void scrollBy(Point delta);

    /// @brief 当前滚动偏移。
    /// @return 偏移量，单位 DIP。
    Point scrollOffset() const noexcept { return offset_; }

    /// @brief 内容期望的尺寸。
    /// @return 尺寸，单位 DIP。
    Size scrollExtent() const noexcept { return extent_; }

    /// @brief 可见区域。
    /// @return 尺寸，单位 DIP；排列后才有值。
    Size viewport() const noexcept { return viewport_; }

    /// @brief 设置垂直轴是否可滚。
    ///
    /// 不可滚的轴按视口测量内容，偏移固定为 0。
    /// @param value `true` 表示可滚。
    /// @return 自身引用，便于链式调用。
    ScrollContentPresenter& verticalScrollable(bool value);

    /// @brief 设置水平轴是否可滚。
    /// @param value `true` 表示可滚。
    /// @return 自身引用，便于链式调用。
    ScrollContentPresenter& horizontalScrollable(bool value);

    /// @brief 垂直轴是否可滚。
    /// @return 可滚时为 `true`。
    bool verticalScrollable() const noexcept { return verticalScrollable_; }

    /// @brief 水平轴是否可滚。
    /// @return 可滚时为 `true`。
    bool horizontalScrollable() const noexcept { return horizontalScrollable_; }

    /// @brief 把偏移夹到可滚范围。
    ///
    /// 宿主用它预判一次滚动有没有效果（例如平滑滚动的目标是否已经到位）。
    /// @param offset 目标偏移，单位 DIP。
    /// @return 夹取后的偏移。
    Point clampOffset(Point offset) const;

protected:
    Size measure(Size availableSize) override;
    void arrange(Rect finalRect) override;
    /// @brief 内容变化后把已构建的控件挂成子节点。
    ///
    /// 控件通道的内容没有元素可协调，必须由持有者自己挂上，否则它永远不会参与布局。
    void onContentChanged() override;

private:
    // 按当前内容与视口夹取偏移。
    Point clamped(Point offset) const;
    // 应用夹取后的偏移；变化时返回 `true`。
    bool applyOffset(Point value);

    Point offset_;
    // 最近一次测量/排列的产出，供宿主读取。
    Size extent_;
    Size viewport_;
    bool verticalScrollable_ = true;
    bool horizontalScrollable_ = true;
};

} // namespace jewel
