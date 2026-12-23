#pragma once

/// @file
/// @brief 边吸附容器 `Dock` 与吸附边 `DockSide`。

// MSVC 未启用 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/ui/element.hpp>
#include <jewel/ui/panel.hpp>

#include <cstdint>

namespace jewel {

/// @brief 子元素吸附的边（设计 05 §5.2）。
enum class DockSide : std::uint8_t {
    Left,   ///< 剩余区域左侧的整高条带。
    Top,    ///< 剩余区域顶部的整宽条带。
    Right,  ///< 剩余区域右侧的整高条带。
    Bottom, ///< 剩余区域底部的整宽条带。
    Fill    ///< 其他子元素取走条带后剩下的全部区域。
};

/// @brief 按子元素顺序把子元素吸附到内容区四边的容器。
///
/// 每个子元素沿自己声明的边取走剩余区域的一条条带，剩余区域随之缩小。`Fill`
/// 子元素取走轮到它时剩下的全部区域，因此“工具栏 + 状态栏 + 填充”这种布局
/// 无需 `lastChildFill` 标志即可表达。
///
/// @par 生命周期
/// 子元素由面板的子元素列表持有；吸附边保存在子元素自己的属性表中。
/// @par 线程安全
/// 仅限 UI 线程。
class JEWEL_API Dock : public Panel {
public:
    /// @brief 构造空容器。
    Dock() noexcept = default;

    /// @brief 在指定调度器上构造空容器。
    /// @param[in] dispatcher 绑定到 UI 线程的调度器。
    explicit Dock(Dispatcher& dispatcher);

    /// @brief 该类型的运行时标识。
    /// @return `Dock` 的 `TypeId`。
    static TypeId typeTag() noexcept { return typeIdOf<Dock>(); }

    /// @brief 实例的运行时类型标识。
    /// @return 恒为 `typeTag()`。
    TypeId typeId() const noexcept override { return typeTag(); }
    JEWEL_INSTANCE_FACTORY(Dock)

    /// @brief 声明式吸附：把 `child` 吸附到 `side`。
    ///
    /// 效果与下面的附加属性相同，但可以直接用在 `children({...})` 中。
    /// @param child 待吸附的子元素。
    /// @param side 吸附的边。
    /// @return 带附加属性的子元素，便于继续链式调用。
    static Element dock(Element child, DockSide side);

    /// @brief 设置子元素的附加吸附边。
    /// @param[in,out] child 目标子元素，附加属性写入它的属性表。
    /// @param value 吸附的边；未设置时为 `DockSide::Left`。
    static void side(Widget& child, DockSide value);

    /// @brief 读取子元素的附加吸附边。
    /// @param[in] child 目标子元素。
    /// @return 吸附的边；未设置时为 `DockSide::Left`。
    static DockSide side(const Widget& child);

    /// @brief Dock 子项的 Side 附加属性。
    static inline const AttachedProperty<DockSide> SideProperty{"Dock.Side", DockSide::Left, Invalidation::Measure};

    static inline constexpr auto& Side = SideProperty; ///< 子项吸附边。

protected:
    Size measure(Size availableSize) override;
    void arrange(Rect finalRect) override;
};

} // namespace jewel
