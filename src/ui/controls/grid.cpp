#include <jewel/ui/controls/grid.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <memory>
#include <utility>

#include "ui/controls/panel_support.hpp"

namespace jewel {

namespace {

/// Normalises a span to at least one track.
int spanValue(int span) noexcept {
    return (std::max)(span, 1);
}

/// Definition of `index`, or an auto track when the caller declared fewer tracks
/// than the children use.
GridLength definitionAt(const std::vector<GridLength>& definitions, std::size_t index) {
    return index < definitions.size() ? definitions[index] : GridLength::automatic();
}

/// Records a child's requirement on the tracks it covers. A child spanning several
/// tracks contributes an equal share to each of them, which is the cheapest rule
/// that keeps a spanning child from overflowing its own cell.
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

/// Turns track definitions plus content requirements into concrete sizes.
///
/// `available` is the constraint on this axis; a non-finite value makes star tracks
/// fall back to their content, which is what keeps the desired size finite.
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

/// Start offset of every track inside a content box.
std::vector<float> trackOffsets(const std::vector<float>& sizes, float spacing) {
    std::vector<float> offsets(sizes.size(), 0.0f);
    float offset = 0.0f;
    for (std::size_t index = 0; index < sizes.size(); ++index) {
        offsets[index] = offset;
        offset += sizes[index] + spacing;
    }
    return offsets;
}

/// Extent covered by `span` tracks, gaps included.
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

/// Per-track content requirements, plus the track counts the children imply.
struct TrackRequirements {
    std::vector<float> columns;
    std::vector<float> rows;
};

/// Collects what the children ask of each track.
///
/// `measureChildren` is true during measure and false during arrange: arrange must
/// not measure, it reuses the sizes the measure pass produced.
TrackRequirements collectRequirements(const Grid& grid, Size constraint, bool measureChildren) {
    std::size_t columnCount = grid.columns().size();
    std::size_t rowCount = grid.rows().size();
    for (const Ref<Widget>& child : grid.children()) {
        if (!child->isVisible()) {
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
        if (!child->isVisible()) {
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

TypeId Grid::rowProperty() noexcept {
    static const char tag = 0;
    return TypeId(&tag);
}

TypeId Grid::columnProperty() noexcept {
    static const char tag = 0;
    return TypeId(&tag);
}

TypeId Grid::rowSpanProperty() noexcept {
    static const char tag = 0;
    return TypeId(&tag);
}

TypeId Grid::columnSpanProperty() noexcept {
    static const char tag = 0;
    return TypeId(&tag);
}

Grid::Grid(Dispatcher& dispatcher) : Panel(dispatcher) {}

Element Grid::cell(Element child, int row, int column, int rowSpan, int columnSpan) {
    const auto indexOf = [](int value) {
        return AttachedValue(static_cast<std::int64_t>((std::max)(value, 0)));
    };
    const auto spanOf = [](int value) {
        return AttachedValue(static_cast<std::int64_t>(spanValue(value)));
    };
    return child.withAttached(rowProperty(), indexOf(row))
        .withAttached(columnProperty(), indexOf(column))
        .withAttached(rowSpanProperty(), spanOf(rowSpan))
        .withAttached(columnSpanProperty(), spanOf(columnSpan));
}

void Grid::collectProperties(std::vector<PropertyEntry>& properties) const {
    Panel::collectProperties(properties);
    addProperty(properties, ColumnsKey, columns_);
    addProperty(properties, RowsKey, rows_);
    addProperty(properties, ColumnSpacingKey, columnSpacing_);
    addProperty(properties, RowSpacingKey, rowSpacing_);
}

Grid& Grid::columns(std::vector<GridLength> value) {
    return static_cast<Grid&>(setProperty(ColumnsKey, std::move(value)));
}

void Grid::writeColumns(std::vector<GridLength> value) {
    columns_ = std::move(value);
    invalidateMeasure();
}

Grid& Grid::rows(std::vector<GridLength> value) {
    return static_cast<Grid&>(setProperty(RowsKey, std::move(value)));
}

void Grid::writeRows(std::vector<GridLength> value) {
    rows_ = std::move(value);
    invalidateMeasure();
}

Grid& Grid::columnSpacing(float value) {
    // Clamping happens before the key compares, otherwise an out-of-range value would
    // report a change the writer then discards.
    return static_cast<Grid&>(setProperty(ColumnSpacingKey, (std::max)(value, 0.0f)));
}

void Grid::writeColumnSpacing(float value) {
    if (columnSpacing_ == value) {
        return;
    }
    columnSpacing_ = value;
    invalidateMeasure();
}

Grid& Grid::rowSpacing(float value) {
    return static_cast<Grid&>(setProperty(RowSpacingKey, (std::max)(value, 0.0f)));
}

void Grid::writeRowSpacing(float value) {
    if (rowSpacing_ == value) {
        return;
    }
    rowSpacing_ = value;
    invalidateMeasure();
}

void Grid::row(Widget& child, int value) {
    child.attached(rowProperty(), (std::max)(value, 0));
}

void Grid::column(Widget& child, int value) {
    child.attached(columnProperty(), (std::max)(value, 0));
}

void Grid::rowSpan(Widget& child, int value) {
    child.attached(rowSpanProperty(), spanValue(value));
}

void Grid::columnSpan(Widget& child, int value) {
    child.attached(columnSpanProperty(), spanValue(value));
}

int Grid::row(const Widget& child) {
    return (std::max)(child.attachedOr(rowProperty(), 0), 0);
}

int Grid::column(const Widget& child) {
    return (std::max)(child.attachedOr(columnProperty(), 0), 0);
}

int Grid::rowSpan(const Widget& child) {
    return spanValue(child.attachedOr(rowSpanProperty(), 1));
}

int Grid::columnSpan(const Widget& child) {
    return spanValue(child.attachedOr(columnSpanProperty(), 1));
}

Size Grid::measure(Size availableSize) {
    const Size inner = contentConstraint(availableSize);
    const TrackRequirements requirements = collectRequirements(*this, inner, true);
    const std::vector<float> columnSizes =
        resolveTracks(columns_, requirements.columns, inner.width, columnSpacing_);
    const std::vector<float> rowSizes =
        resolveTracks(rows_, requirements.rows, inner.height, rowSpacing_);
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
        if (!child->isVisible()) {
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
