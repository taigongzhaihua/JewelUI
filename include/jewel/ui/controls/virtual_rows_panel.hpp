#pragma once

/// @file
/// @brief 按可见窗口实例化行的面板 `VirtualRowsPanel`。

// MSVC 未启用 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/ui/element.hpp>
#include <jewel/ui/panel.hpp>
#include <jewel/ui/property_descriptor.hpp>

#include <cstddef>
#include <cstdint>
#include <vector>

namespace jewel {

/// @brief 属主重复器：数据源、行距与行装饰都在它那里，面板只负责按窗口实例化。
class Repeat;

/// @brief 只实例化可见窗口内行的面板（设计 05 §5.4、§7.1.8）。
///
/// 这是**布局期**的虚拟化：窗口不是构建前的猜测，而是在 `measure()` 里按当下的滚动
/// 位置算出来——行就在这一步被挂载、被回收。`Repeat` 因此不必为了换窗口而重建整棵
/// 元素树，滚动时只有这个面板重新测量一次。
///
/// 面板自己不做"数据 → 元素"的转换：数据源、行距、装饰（`List` 往行里写选中态）都在
/// 父控件 `Repeat` 那边，面板通过 `parent()` 问它要一段行元素。这也让面板在同一份
/// 实现上同时服务 `Repeat` 与 `List`。
///
/// @par 固定行高与变高
/// `itemExtent > 0` 时走固定行高：窗口与偏移都用行距算术算出。否则走变高模式：每行
/// 按实测高度排列并缓存，没测过的行先用 `Repeat::estimatedItemExtent()`（未设时
/// 56 DIP）估计；可见窗口按前缀和与滚动偏移算出，测量后若实测高度让窗口偏移或覆盖
/// 不足，同一趟测量里会迭代调整窗口。
///
/// @par 行的复用
/// 窗口平移时重叠的行按**数据下标**复用同一个控件（不是重建），滚出去的进回收池，
/// 滚进来的优先从池里取同类型控件重新绑定。因此滚动不会每秒创建上千个控件。
///
/// @par 线程安全
/// 仅限 UI 线程。
class JEWEL_API VirtualRowsPanel final : public Panel {
public:
    /// @brief 构造空面板。
    VirtualRowsPanel() noexcept;

    /// @brief 在指定调度器上构造空面板。
    /// @param[in] dispatcher 绑定到 UI 线程的调度器。
    explicit VirtualRowsPanel(Dispatcher& dispatcher);

    /// @brief 该类型的运行时标识。
    /// @return `VirtualRowsPanel` 的 `TypeId`。
    static TypeId typeTag() noexcept { return typeIdOf<VirtualRowsPanel>(); }

    /// @brief 实例的运行时类型标识。
    /// @return 恒为 `typeTag()`。
    TypeId typeId() const noexcept override { return typeTag(); }
    JEWEL_INSTANCE_FACTORY(VirtualRowsPanel)

    /// @brief 当前实例化窗口的起始下标（含）。
    /// @return 数据下标。
    std::size_t realizedFirst() const noexcept { return first_; }

    /// @brief 当前实例化窗口的结束下标（不含）。
    /// @return 数据下标。
    std::size_t realizedLast() const noexcept { return last_; }

    /// @brief 当前实例化的行数。
    /// @return 行数。
    std::size_t realizedCount() const noexcept { return children().size(); }

    /// @brief 数据或配置变了：下一趟测量要重新算窗口并重新绑定每一行。
    ///
    /// 供 `Repeat` 在数据源结构变更时调用——内容变了但窗口没变，光靠窗口比较
    /// 是发现不了的。
    void invalidateRealization();

protected:
    /// @brief 算出可见窗口、实例化其中的行，并测量它们。
    /// @param[in] availableSize 可用尺寸（可滚轴上可能是无界的）。
    /// @return 期望尺寸：宽度跟随视口，高度是全量高度（变高模式为前缀和）。
    Size measure(Size availableSize) override;

    /// @brief 把实例化的行按各自的数据下标绝对定位。
    /// @param[in] finalRect 最终矩形，被忽略（尺寸来自测量）。
    void arrange(Rect finalRect) override;

private:
    // 父控件（属主重复器）；不是 `Repeat` 时面板什么也不做。
    Repeat* owner() const;
    // 按 `[first, last)` 重建子控件列表：重叠的下标复用原控件，其余走回收池。
    void realize(std::size_t first, std::size_t last);
    // 把一个控件放进回收池（会先当成卸载）。
    void recycle(Ref<Widget> widget);
    // 从回收池里取一个指定类型的控件；没有就返回空。
    Ref<Widget> takeFromPool(TypeId type);
    // 清空子控件，全部收进回收池。
    void releaseAll();

    std::uint64_t generationValue() const noexcept { return generation_; }
    void writeGeneration(std::uint64_t value);

    std::size_t first_ = 0;
    std::size_t last_ = 0;
    // 上一趟测量用到的行距：`arrange` 不该再问一遍父控件。
    float extent_ = 0.0f;
    // 上一趟测量请求的窗口末端（含被数据截断的情况），用来判断要不要重新实例化。
    std::size_t requestedLast_ = 0;
    // 已绑定内容的代数；与属性对不上就说明数据变了，哪怕窗口没动也要重新绑定。
    std::uint64_t generation_ = 0;
    // 数据变了但还没重新绑定窗口（内容脏标记）。
    bool contentDirty_ = false;
    // 变高虚拟化状态。
    bool variableMode_ = false;
    float estimate_ = 56.0f;
    bool hasMeasuredWidth_ = false;
    float measuredWidth_ = 0.0f;
    // 每项实测高度；`< 0` 表示还没测过（用估计行高）。
    std::vector<float> heights_;
    // 每项前缀和：`offsets_[i]` 是第 i 项顶部，`offsets_[total]` 是总高度。
    std::vector<float> offsets_;
    std::vector<Ref<Widget>> pool_;

public:
    /// @brief 属性标识：内容代数。
    ///
    /// 数据源每次结构变更由 `Repeat` 加一。面板据此知道"窗口没变但内容变了"，
    /// 从而重新绑定行元素（而不是复用旧内容）。
    static inline const PropertyDescriptor<std::uint64_t> GenerationProperty =
        detail::makeProperty<std::uint64_t, VirtualRowsPanel, &VirtualRowsPanel::writeGeneration,
                             &VirtualRowsPanel::generationValue>(
            "VirtualRowsPanel.Generation", Invalidation::Measure);
};

} // namespace jewel
