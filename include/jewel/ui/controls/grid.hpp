#pragma once

/// @file
/// @brief 行列网格 `Grid`、轨道定义 `GridLength` 与定位附加属性。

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

#include <cstdint>
#include <memory>
#include <vector>

namespace jewel {

/// @brief `GridLength` 数值的解释方式。
enum class GridUnitType : std::uint8_t {
    Auto,  ///< 取起始于该轨道的最大子元素尺寸。
    Pixel, ///< 固定 DIP。
    Star   ///< 分配像素与自动轨道之后剩余空间中的份额。
};

/// @brief 一行或一列的定义。
///
/// 值类型：`value` 按 `unit` 解释，两个字段分别相等即两条定义相等。
struct GridLength {
    float value = 0.0f;                     ///< 数值，含义由 `unit` 决定。
    GridUnitType unit = GridUnitType::Auto; ///< 数值的单位。

    /// @brief 自动尺寸轨道。
    /// @return 数值为 0 的 `Auto` 定义。
    static constexpr GridLength automatic() noexcept {
        return GridLength{0.0f, GridUnitType::Auto};
    }

    /// @brief 固定长度轨道。
    /// @param size 轨道长度，单位 DIP。
    /// @return `Pixel` 定义。
    static constexpr GridLength pixels(float size) noexcept {
        return GridLength{size, GridUnitType::Pixel};
    }

    /// @brief 比例轨道。
    ///
    /// `weight` 是剩余空间的份额，`star()` 等价于 `star(1.0f)`。
    /// @param weight 份额；负值按 0 处理。
    /// @return `Star` 定义。
    static constexpr GridLength star(float weight = 1.0f) noexcept {
        return GridLength{weight, GridUnitType::Star};
    }

    friend bool operator==(const GridLength&, const GridLength&) = default;
};

/// @brief 行列表格布局（设计 05 §5.2）。
///
/// 轨道由 `rows()`/`columns()` 声明；子元素引用超出声明的轨道时，网格自动补足
/// 自动尺寸轨道。子元素通过附加属性 `Grid::row/column/rowSpan/columnSpan` 定位，
/// 下标从 0 开始，默认落在第一个单元格。
///
/// 尺寸计算在一次测量中完成：
/// - `Pixel` 轨道固定；`Auto` 轨道取起始于该轨道的最大子元素，跨多条自动轨道的
///   子元素向每条轨道均摊一份；
/// - `Star` 轨道分配固定与自动轨道之后剩下的空间，约束无界时回退为内容尺寸，
///   因此放在滚动容器里的网格仍有有限大小。
///
/// @par 生命周期
/// 子元素由面板的子元素列表持有；行列位置保存在子元素自己的属性表中。
/// @par 线程安全
/// 仅限 UI 线程。
class JEWEL_API Grid : public Panel {
public:
    /// @brief 构造无轨道的空网格。
    Grid() noexcept = default;

    /// @brief 在指定调度器上构造空网格。
    /// @param[in] dispatcher 绑定到 UI 线程的调度器。
    explicit Grid(Dispatcher& dispatcher);

    /// @brief 该类型的运行时标识。
    /// @return `Grid` 的 `TypeId`。
    static TypeId typeTag() noexcept { return typeIdOf<Grid>(); }

    /// @brief 实例的运行时类型标识。
    /// @return 恒为 `typeTag()`。
    TypeId typeId() const noexcept override { return typeTag(); }
    JEWEL_INSTANCE_FACTORY(Grid)

    /// @brief 设置列定义。
    /// @param value 列定义列表，顺序即从左到右。
    /// @return 自身引用，便于链式调用。
    Grid& columns(std::vector<GridLength> value);

    /// @brief 设置行定义。
    /// @param value 行定义列表，顺序即从上到下。
    /// @return 自身引用，便于链式调用。
    Grid& rows(std::vector<GridLength> value);

    /// @brief 设置列间距。
    /// @param value 间距，单位 DIP；负值按 0 处理。
    /// @return 自身引用，便于链式调用。
    Grid& columnSpacing(float value);

    /// @brief 设置行间距。
    /// @param value 间距，单位 DIP；负值按 0 处理。
    /// @return 自身引用，便于链式调用。
    Grid& rowSpacing(float value);

    /// @brief 当前列定义。
    /// @return 列定义列表的引用；未设置时为空。
    const std::vector<GridLength>& columns() const noexcept { return columns_; }

    /// @brief 当前行定义。
    /// @return 行定义列表的引用；未设置时为空。
    const std::vector<GridLength>& rows() const noexcept { return rows_; }

    /// @brief 当前列间距。
    /// @return 间距，单位 DIP；默认 0。
    float columnSpacing() const noexcept { return columnSpacing_; }

    /// @brief 当前行间距。
    /// @return 间距，单位 DIP；默认 0。
    float rowSpacing() const noexcept { return rowSpacing_; }

    /// @brief 声明式定位：把 `child` 放进 `row`/`column` 并覆盖指定轨道数。
    ///
    /// 与下面的附加属性等价，但可以直接用在 `children({...})` 中。
    /// @param child 待放置的子元素。
    /// @param row 起始行下标，从 0 开始；负值按 0 处理。
    /// @param column 起始列下标，从 0 开始；负值按 0 处理。
    /// @param rowSpan 覆盖的行数；小于 1 时按 1 处理。
    /// @param columnSpan 覆盖的列数；小于 1 时按 1 处理。
    /// @return 带附加属性的子元素，便于继续链式调用。
    static Element cell(Element child,
                        int row,
                        int column,
                        int rowSpan = 1,
                        int columnSpan = 1);

    /// @brief 设置子元素的附加行下标。
    /// @param[in,out] child 目标子元素，附加属性写入它的属性表。
    /// @param value 行下标，从 0 开始；负值按 0 处理。
    static void row(Widget& child, int value);

    /// @brief 设置子元素的附加列下标。
    /// @param[in,out] child 目标子元素，附加属性写入它的属性表。
    /// @param value 列下标，从 0 开始；负值按 0 处理。
    static void column(Widget& child, int value);

    /// @brief 设置子元素跨越的行数。
    /// @param[in,out] child 目标子元素，附加属性写入它的属性表。
    /// @param value 行数；小于 1 时按 1 处理。
    static void rowSpan(Widget& child, int value);

    /// @brief 设置子元素跨越的列数。
    /// @param[in,out] child 目标子元素，附加属性写入它的属性表。
    /// @param value 列数；小于 1 时按 1 处理。
    static void columnSpan(Widget& child, int value);

    /// @brief 读取子元素的附加行下标。
    /// @param[in] child 目标子元素。
    /// @return 行下标；未设置时为 0。
    static int row(const Widget& child);

    /// @brief 读取子元素的附加列下标。
    /// @param[in] child 目标子元素。
    /// @return 列下标；未设置时为 0。
    static int column(const Widget& child);

    /// @brief 读取子元素跨越的行数。
    /// @param[in] child 目标子元素。
    /// @return 行数；未设置或小于 1 时为 1。
    static int rowSpan(const Widget& child);

    /// @brief 读取子元素跨越的列数。
    /// @param[in] child 目标子元素。
    /// @return 列数；未设置或小于 1 时为 1。
    static int columnSpan(const Widget& child);

    /// @brief Grid 子项的 Row 附加属性。
    static inline const AttachedProperty<int> RowProperty{"Grid.Row", 0, Invalidation::Measure};
    /// @brief Grid 子项的 Column 附加属性。
    static inline const AttachedProperty<int> ColumnProperty{"Grid.Column", 0, Invalidation::Measure};
    /// @brief Grid 子项的 RowSpan 附加属性。
    static inline const AttachedProperty<int> RowSpanProperty{"Grid.RowSpan", 1, Invalidation::Measure};
    /// @brief Grid 子项的 ColumnSpan 附加属性。
    static inline const AttachedProperty<int> ColumnSpanProperty{"Grid.ColumnSpan", 1, Invalidation::Measure};

    static inline constexpr auto& Row = RowProperty;               ///< 子项行号。
    static inline constexpr auto& Column = ColumnProperty;         ///< 子项列号。
    static inline constexpr auto& RowSpan = RowSpanProperty;       ///< 子项跨行数。
    static inline constexpr auto& ColumnSpan = ColumnSpanProperty; ///< 子项跨列数。

protected:
    Size measure(Size availableSize) override;
    void arrange(Rect finalRect) override;
    void collectProperties(std::vector<PropertyEntry>& properties) const override;

private:
    // 属性键下方的原始写入函数与按值读取函数：公开 getter 返回引用，
    // 而键的读取函数只能按值返回。
    void writeColumns(std::vector<GridLength> value);
    void writeRows(std::vector<GridLength> value);
    void writeColumnSpacing(float value);
    void writeRowSpacing(float value);
    std::vector<GridLength> columnsValue() const { return columns_; }
    std::vector<GridLength> rowsValue() const { return rows_; }

public:
    // 属性标识（设计 05 §3.4）。
    /// @brief 属性标识：列定义。
    ///
    /// 写入该键会触发重新测量。
    /// @param Columns 名称实参 `"Grid.Columns"` 的末段，仅参与标识比较。
    /// @param Measure 失效实参，写入后触发重新测量。
    /// @return 以 `"Grid.Columns"` 为名的属性标识。
    static inline const PropertyDescriptor<std::vector<GridLength>> ColumnsProperty =
        detail::makeProperty<std::vector<GridLength>,
                             Grid,
                             &Grid::writeColumns,
                             &Grid::columnsValue>("Grid.Columns", Invalidation::Measure);

    /// @brief 属性标识：行定义。
    ///
    /// 写入该键会触发重新测量。
    /// @param Rows 名称实参 `"Grid.Rows"` 的末段，仅参与标识比较。
    /// @param Measure 失效实参，写入后触发重新测量。
    /// @return 以 `"Grid.Rows"` 为名的属性标识。
    static inline const PropertyDescriptor<std::vector<GridLength>> RowsProperty =
        detail::makeProperty<std::vector<GridLength>,
                             Grid,
                             &Grid::writeRows,
                             &Grid::rowsValue>("Grid.Rows", Invalidation::Measure);

    /// @brief 属性标识：列间距。
    ///
    /// 写入该键会触发重新测量。
    /// @param ColumnSpacing 名称实参 `"Grid.ColumnSpacing"` 的末段，仅参与标识比较。
    /// @param Measure 失效实参，写入后触发重新测量。
    /// @return 以 `"Grid.ColumnSpacing"` 为名的属性标识。
    static inline const PropertyDescriptor<float> ColumnSpacingProperty =
        detail::makeProperty<float, Grid, &Grid::writeColumnSpacing, &Grid::columnSpacing>(
            "Grid.ColumnSpacing", Invalidation::Measure);

    /// @brief 属性标识：行间距。
    ///
    /// 写入该键会触发重新测量。
    /// @param RowSpacing 名称实参 `"Grid.RowSpacing"` 的末段，仅参与标识比较。
    /// @param Measure 失效实参，写入后触发重新测量。
    /// @return 以 `"Grid.RowSpacing"` 为名的属性标识。
    static inline const PropertyDescriptor<float> RowSpacingProperty =
        detail::makeProperty<float, Grid, &Grid::writeRowSpacing, &Grid::rowSpacing>(
            "Grid.RowSpacing", Invalidation::Measure);

private:

    std::vector<GridLength> columns_;
    std::vector<GridLength> rows_;
    float columnSpacing_ = 0.0f;
    float rowSpacing_ = 0.0f;
};

} // namespace jewel
