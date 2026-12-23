#pragma once

/// @file
/// @brief 线性堆叠 `LinearPanel`、具名 `Column`/`Row` 与同槽堆叠 `Stack`。

// MSVC 未启用 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/ui/panel.hpp>
#include <jewel/ui/property_descriptor.hpp>

#include <cstdint>
#include <memory>
#include <vector>

namespace jewel {

/// @brief `LinearPanel` 堆叠的方向。
enum class StackAxis : std::uint8_t {
    Vertical,  ///< 自上而下堆叠。
    Horizontal ///< 自左而右堆叠。
};

/// @brief 沿 `axis` 依次排列子元素的线性面板（设计 05 §5.2）。
///
/// 两个轴遵循同一条测量规则：主轴以无界约束测量子元素，交叉轴给内容区尺寸，
/// 因此子元素总能拿到自然的主轴尺寸，面板上报总和。子元素自己的对齐仍然在分到的
/// 交叉轴范围内生效。
///
/// `Column` 与 `Row` 是具名特化；需要在运行时决定方向时从本类派生。
///
/// @par 生命周期
/// 子元素由面板的子元素列表持有。
/// @par 线程安全
/// 仅限 UI 线程。
class JEWEL_API LinearPanel : public Panel {
public:
    /// @brief 设置相邻可见子元素之间的间距。
    ///
    /// 负值按 0 处理。
    /// @param value 间距，单位 DIP。
    /// @return 自身引用，便于链式调用。
    LinearPanel& spacing(float value);

    /// @brief 当前间距。
    /// @return 间距，单位 DIP；默认 0。
    float spacing() const noexcept { return spacing_; }

    /// @brief 堆叠方向。
    /// @return 构造时确定的方向。
    StackAxis axis() const noexcept { return axis_; }

protected:
    /// @brief 在指定调度器上构造指定方向的线性面板。
    /// @param[in] dispatcher 绑定到 UI 线程的调度器。
    /// @param axis 堆叠方向。
    LinearPanel(Dispatcher& dispatcher, StackAxis axis);

    /// @brief 构造纵向的线性面板，供派生类的默认构造使用。
    LinearPanel() noexcept = default;

    Size measure(Size availableSize) override;
    void arrange(Rect finalRect) override;
    void collectProperties(std::vector<PropertyEntry>& properties) const override;

private:
    void writeSpacing(float value);

public:
    // 属性标识（设计 05 §3.4）。
    /// @brief 属性标识：子元素间距。
    ///
    /// 写入该键会触发重新测量。
    /// @param Spacing 名称实参 `"LinearPanel.Spacing"` 的末段，仅参与标识比较。
    /// @param Measure 失效实参，写入后触发重新测量。
    /// @return 以 `"LinearPanel.Spacing"` 为名的属性标识。
    static inline const PropertyDescriptor<float> SpacingProperty =
        detail::makeProperty<float,
                             LinearPanel,
                             &LinearPanel::writeSpacing,
                             &LinearPanel::spacing>("LinearPanel.Spacing",
                                                    Invalidation::Measure);

private:
    StackAxis axis_ = StackAxis::Vertical;
    float spacing_ = 0.0f;
};

/// @brief 纵向堆叠：子元素保持自身高度并共享内容宽度。
///
/// @par 线程安全
/// 仅限 UI 线程。
class JEWEL_API Column : public LinearPanel {
public:
    /// @brief 构造空纵向堆叠。
    Column() noexcept = default;

    /// @brief 在指定调度器上构造空纵向堆叠。
    /// @param[in] dispatcher 绑定到 UI 线程的调度器。
    explicit Column(Dispatcher& dispatcher);

    /// @brief 该类型的运行时标识。
    /// @return `Column` 的 `TypeId`。
    static TypeId typeTag() noexcept { return typeIdOf<Column>(); }

    /// @brief 实例的运行时类型标识。
    /// @return 恒为 `typeTag()`。
    TypeId typeId() const noexcept override { return typeTag(); }
    JEWEL_INSTANCE_FACTORY(Column)
};

/// @brief 横向堆叠：子元素保持自身宽度并共享内容高度。
///
/// @par 线程安全
/// 仅限 UI 线程。
class JEWEL_API Row : public LinearPanel {
public:
    /// @brief 构造空横向堆叠。
    Row() noexcept = default;

    /// @brief 在指定调度器上构造空横向堆叠。
    /// @param[in] dispatcher 绑定到 UI 线程的调度器。
    explicit Row(Dispatcher& dispatcher);

    /// @brief 该类型的运行时标识。
    /// @return `Row` 的 `TypeId`。
    static TypeId typeTag() noexcept { return typeIdOf<Row>(); }

    /// @brief 实例的运行时类型标识。
    /// @return 恒为 `typeTag()`。
    TypeId typeId() const noexcept override { return typeTag(); }
    JEWEL_INSTANCE_FACTORY(Row)
};

/// @brief 把子元素堆叠在同一槽位（设计 05 §5.2）。
///
/// 面板与最大的子元素同大；每个子元素都被安排在完整内容区上，因此由对齐方式与
/// `zIndex` 决定谁覆盖谁。
///
/// @par 生命周期
/// 子元素由面板的子元素列表持有。
/// @par 线程安全
/// 仅限 UI 线程。
class JEWEL_API Stack : public Panel {
public:
    /// @brief 构造空堆叠。
    Stack() noexcept = default;

    /// @brief 在指定调度器上构造空堆叠。
    /// @param[in] dispatcher 绑定到 UI 线程的调度器。
    explicit Stack(Dispatcher& dispatcher);

    /// @brief 该类型的运行时标识。
    /// @return `Stack` 的 `TypeId`。
    static TypeId typeTag() noexcept { return typeIdOf<Stack>(); }

    /// @brief 实例的运行时类型标识。
    /// @return 恒为 `typeTag()`。
    TypeId typeId() const noexcept override { return typeTag(); }
    JEWEL_INSTANCE_FACTORY(Stack)

protected:
    Size measure(Size availableSize) override;
    void arrange(Rect finalRect) override;
};

} // namespace jewel
