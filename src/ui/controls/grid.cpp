#include <jewel/ui/controls/grid.hpp>
#include <jewel/ui/properties.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <memory>
#include <utility>

#include "ui/controls/panel_support.hpp"
#include "ui/property_snapshot.hpp"

namespace jewel {

namespace {

// 把跨度规范化为至少一条轨道。
int spanValue(int span) noexcept {
    return (std::max)(span, 1);
}

// 返回 `index` 的定义；调用方声明的轨道少于子控件使用数量时返回自动轨道。
GridLength definitionAt(const std::vector<GridLength>& definitions, std::size_t index) {
    return index < definitions.size() ? definitions[index] : GridLength::automatic();
}

// 记录子控件对其覆盖轨道的需求。跨多条轨道的子控件向每条轨道贡献相等份额，
// 这是避免跨轨道子控件溢出自身单元格的最便宜规则。
void recordRequirement(std::vector<float>& requirements,
                       std::size_t start,
                       std::size_t span,
                       float extent) {
    if (span == 0 || start >= requirements.size()) {
        return;
    }
    const std::size_t end = (std::min)(start + span, requirements.size());
    const float share = detail::finiteExtent(extent) / static_cast<float>(end - start);
    for (std::size_t index = start; index < end; ++index) {
        requirements[index] = (std::max)(requirements[index], share);
    }
}

// 把轨道定义与内容需求转换为具体尺寸。
//
// `available` 是该轴上的约束；非有限值使星号轨道退回内容尺寸，从而保证期望
// 尺寸有限。
std::vector<float> resolveTracks(const std::vector<GridLength>& definitions,
                                 const std::vector<float>& requirements,
                                 float available,
                                 float spacing) {
    const std::size_t count = requirements.size();
    std::vector<float> sizes(count, 0.0f);
    if (count == 0) {
        return sizes;
    }

    float fixedTotal = 0.0f;
    float starWeight = 0.0f;
    for (std::size_t index = 0; index < count; ++index) {
        const GridLength definition = definitionAt(definitions, index);
        switch (definition.unit) {
        case GridUnitType::Pixel:
            sizes[index] = detail::finiteExtent(definition.value);
            break;
        case GridUnitType::Auto:
            sizes[index] = requirements[index];
            break;
        case GridUnitType::Star:
            starWeight += (std::max)(definition.value, 0.0f);
            break;
        }
        fixedTotal += sizes[index];
    }
    if (starWeight <= 0.0f) {
        return sizes;
    }

    const float gaps = spacing * static_cast<float>(count - 1);
    const float leftover =
        std::isfinite(available) ? (std::max)(available - fixedTotal - gaps, 0.0f) : -1.0f;
    for (std::size_t index = 0; index < count; ++index) {
        if (definitionAt(definitions, index).unit != GridUnitType::Star) {
            continue;
        }
        if (leftover < 0.0f) {
            // Unbounded constraint: a star track cannot be a share of nothing.
            sizes[index] = requirements[index];
        } else {
            sizes[index] = leftover * definitionAt(definitions, index).value / starWeight;
        }
    }
    return sizes;
}

// 内容盒内每条轨道的起始偏移。
std::vector<float> trackOffsets(const std::vector<float>& sizes, float spacing) {
    std::vector<float> offsets(sizes.size(), 0.0f);
    float offset = 0.0f;
    for (std::size_t index = 0; index < sizes.size(); ++index) {
        offsets[index] = offset;
        offset += sizes[index] + spacing;
    }
    return offsets;
}

// `span` 条轨道覆盖的范围，含间隙。
float spannedExtent(const std::vector<float>& sizes,
                    std::size_t start,
                    std::size_t span,
                    float spacing) {
    const std::size_t end = (std::min)(start + span, sizes.size());
    float extent = 0.0f;
    for (std::size_t index = start; index < end; ++index) {
        extent += sizes[index];
    }
    if (end > start + 1) {
        extent += spacing * static_cast<float>(end - start - 1);
    }
    return extent;
}

float totalExtent(const std::vector<float>& sizes, float spacing) {
    if (sizes.empty()) {
        return 0.0f;
    }
    float total = spacing * static_cast<float>(sizes.size() - 1);
    for (const float size : sizes) {
        total += size;
    }
    return total;
}

// 每条轨道的内容需求，以及子控件隐含的轨道数量。
struct TrackRequirements {
    std::vector<float> columns;
    std::vector<float> rows;
};

// 收集子控件对每条轨道的要求。
//
// `measureChildren` 在测量阶段为 `true`，在排列阶段为 `false`：排列不得测量，
// 而是复用测量阶段产出的尺寸。
TrackRequirements collectRequirements(const Grid& grid, Size constraint, bool measureChildren) {
    std::size_t columnCount = grid.columns().size();
    std::size_t rowCount = grid.rows().size();
    for (const Ref<Widget>& child : grid.children()) {
        if (!child->participatesInLayout()) {
            continue;
        }
        columnCount =
            (std::max)(columnCount,
                       static_cast<std::size_t>(Grid::column(*child) + Grid::columnSpan(*child)));
        rowCount = (std::max)(rowCount,
                              static_cast<std::size_t>(Grid::row(*child) + Grid::rowSpan(*child)));
    }

    TrackRequirements requirements{std::vector<float>(columnCount, 0.0f),
                                   std::vector<float>(rowCount, 0.0f)};
    for (const Ref<Widget>& child : grid.children()) {
        if (!child->participatesInLayout()) {
            continue;
        }
        if (measureChildren) {
            detail::measureWidget(*child, constraint);
        }
        const Size outer = detail::outerSize(*child);
        recordRequirement(requirements.columns,
                          static_cast<std::size_t>(Grid::column(*child)),
                          static_cast<std::size_t>(Grid::columnSpan(*child)),
                          outer.width);
        recordRequirement(requirements.rows,
                          static_cast<std::size_t>(Grid::row(*child)),
                          static_cast<std::size_t>(Grid::rowSpan(*child)),
                          outer.height);
    }
    return requirements;
}

} // namespace

Grid::Grid(Dispatcher& dispatcher) : Panel(dispatcher) {}

Element Grid::cell(Element child, int row, int column, int rowSpan, int columnSpan) {
    return child
        | Grid::Row << (std::max)(row, 0)
        | Grid::Column << (std::max)(column, 0)
        | Grid::RowSpan << spanValue(rowSpan)
        | Grid::ColumnSpan << spanValue(columnSpan);
}

void Grid::collectProperties(std::vector<PropertyEntry>& properties) const {
    Panel::collectProperties(properties);
    addProperty(properties, ColumnsProperty, columns_);
    addProperty(properties, RowsProperty, rows_);
    detail::snapshotProperties(*this, properties, ColumnSpacingProperty, RowSpacingProperty);
}

Grid& Grid::columns(std::vector<GridLength> value) {
    return static_cast<Grid&>(setProperty(ColumnsProperty, std::move(value)));
}

void Grid::writeColumns(std::vector<GridLength> value) {
    columns_ = std::move(value);
    invalidateMeasure();
}

Grid& Grid::rows(std::vector<GridLength> value) {
    return static_cast<Grid&>(setProperty(RowsProperty, std::move(value)));
}

void Grid::writeRows(std::vector<GridLength> value) {
    rows_ = std::move(value);
    invalidateMeasure();
}

Grid& Grid::columnSpacing(float value) {
    // Clamping happens before the key compares, otherwise an out-of-range value would
    // report a change the writer then discards.
    return static_cast<Grid&>(setProperty(ColumnSpacingProperty, (std::max)(value, 0.0f)));
}

void Grid::writeColumnSpacing(float value) {
    if (columnSpacing_ == value) {
        return;
    }
    columnSpacing_ = value;
    invalidateMeasure();
}

Grid& Grid::rowSpacing(float value) {
    return static_cast<Grid&>(setProperty(RowSpacingProperty, (std::max)(value, 0.0f)));
}

void Grid::writeRowSpacing(float value) {
    if (rowSpacing_ == value) {
        return;
    }
    rowSpacing_ = value;
    invalidateMeasure();
}

void Grid::row(Widget& child, int value) {
    child.setProperty(RowProperty, (std::max)(value, 0));
}

void Grid::column(Widget& child, int value) {
    child.setProperty(ColumnProperty, (std::max)(value, 0));
}

void Grid::rowSpan(Widget& child, int value) {
    child.setProperty(RowSpanProperty, spanValue(value));
}

void Grid::columnSpan(Widget& child, int value) {
    child.setProperty(ColumnSpanProperty, spanValue(value));
}

int Grid::row(const Widget& child) {
    return (std::max)(child.getProperty(RowProperty), 0);
}

int Grid::column(const Widget& child) {
    return (std::max)(child.getProperty(ColumnProperty), 0);
}

int Grid::rowSpan(const Widget& child) {
    return spanValue(child.getProperty(RowSpanProperty));
}

int Grid::columnSpan(const Widget& child) {
    return spanValue(child.getProperty(ColumnSpanProperty));
}

Size Grid::measure(Size availableSize) {
    const Size inner = contentConstraint(availableSize);
    TrackRequirements requirements = collectRequirements(*this, inner, true);
    const std::vector<float> columnSizes =
        resolveTracks(columns_, requirements.columns, inner.width, columnSpacing_);

    // 星号列的实际宽度只有在列解析后才确定；按最终列宽重测一次，自动换行的文本
    // 才能报告正确高度，行高与排列结果也才能跟上换行后的尺寸。
    std::vector<float> rowRequirements(requirements.rows.size(), 0.0f);
    for (const Ref<Widget>& child : children()) {
        if (!child->participatesInLayout()) {
            continue;
        }
        const auto columnIndex = static_cast<std::size_t>(column(*child));
        const float width = spannedExtent(
            columnSizes, columnIndex, static_cast<std::size_t>(columnSpan(*child)),
            columnSpacing_);
        detail::measureWidget(*child, Size{width, inner.height});
        recordRequirement(rowRequirements, static_cast<std::size_t>(row(*child)),
                          static_cast<std::size_t>(rowSpan(*child)),
                          detail::outerSize(*child).height);
    }
    const std::vector<float> rowSizes =
        resolveTracks(rows_, rowRequirements, inner.height, rowSpacing_);
    return Size{totalExtent(columnSizes, columnSpacing_), totalExtent(rowSizes, rowSpacing_)};
}

void Grid::arrange(Rect finalRect) {
    (void)finalRect;
    const Rect content = contentSlot();
    const TrackRequirements requirements = collectRequirements(*this, Size{}, false);

    // Star tracks are resolved against the arranged box, not the measure-time
    // constraint, so a grid stretched by its parent fills it.
    const std::vector<float> columnSizes =
        resolveTracks(columns_, requirements.columns, content.width, columnSpacing_);
    const std::vector<float> rowSizes =
        resolveTracks(rows_, requirements.rows, content.height, rowSpacing_);
    const std::vector<float> columnOffsets = trackOffsets(columnSizes, columnSpacing_);
    const std::vector<float> rowOffsets = trackOffsets(rowSizes, rowSpacing_);

    for (const Ref<Widget>& child : children()) {
        if (!child->participatesInLayout()) {
            continue;
        }
        const auto columnIndex = static_cast<std::size_t>(column(*child));
        const auto rowIndex = static_cast<std::size_t>(row(*child));
        if (columnIndex >= columnSizes.size() || rowIndex >= rowSizes.size()) {
            continue;
        }
        const float width = spannedExtent(
            columnSizes, columnIndex, static_cast<std::size_t>(columnSpan(*child)), columnSpacing_);
        const float height = spannedExtent(
            rowSizes, rowIndex, static_cast<std::size_t>(rowSpan(*child)), rowSpacing_);
        const Rect slot{content.x + columnOffsets[columnIndex],
                        content.y + rowOffsets[rowIndex],
                        width,
                        height};
        detail::arrangeWidget(*child, slot);
    }
}

} // namespace jewel
