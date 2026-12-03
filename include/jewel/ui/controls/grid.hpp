#pragma once

// MSVC reports 199711L for __cplusplus unless /Zc:__cplusplus is passed.
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/ui/element.hpp>
#include <jewel/ui/panel.hpp>
#include <jewel/ui/property_key.hpp>

#include <cstdint>
#include <memory>
#include <vector>

namespace jewel {

/// How a `GridLength` is interpreted.
enum class GridUnitType : std::uint8_t {
    /// Sized to the largest child that starts in the track.
    Auto,
    /// Fixed DIP.
    Pixel,
    /// Share of the space left after the pixel and auto tracks.
    Star
};

/// One row or column definition.
struct GridLength {
    float value = 0.0f;
    GridUnitType unit = GridUnitType::Auto;

    static constexpr GridLength automatic() noexcept {
        return GridLength{0.0f, GridUnitType::Auto};
    }

    static constexpr GridLength pixels(float size) noexcept {
        return GridLength{size, GridUnitType::Pixel};
    }

    /// `weight` is the share of the leftover space; `star()` is `star(1.0f)`.
    static constexpr GridLength star(float weight = 1.0f) noexcept {
        return GridLength{weight, GridUnitType::Star};
    }

    friend bool operator==(const GridLength&, const GridLength&) = default;
};

/// Row/column grid (design 05 §5.2).
///
/// Tracks come from `rows()`/`columns()`; a child that names a track beyond them
/// extends the grid with auto tracks. Children place themselves with the attached
/// `Grid::row/column/rowSpan/columnSpan`, which are 0 based and default to the first
/// cell.
///
/// Sizing is one measurement pass:
/// - `Pixel` tracks are fixed, `Auto` tracks take the largest child that starts in
///   them (a child spanning several auto tracks contributes an equal share to each),
/// - `Star` tracks split what is left after the fixed and auto tracks, and fall back
///   to their content size when the constraint is unbounded, so a grid inside a
///   scroller still has a finite size.
class JEWEL_API Grid : public Panel {
public:
    Grid() noexcept = default;
    explicit Grid(Dispatcher& dispatcher);

    static TypeId typeTag() noexcept { return typeIdOf<Grid>(); }

    TypeId typeId() const noexcept override { return typeTag(); }

    Grid& columns(std::vector<GridLength> value);
    Grid& rows(std::vector<GridLength> value);
    /// Gap between columns, in DIP.
    Grid& columnSpacing(float value);
    /// Gap between rows, in DIP.
    Grid& rowSpacing(float value);

    const std::vector<GridLength>& columns() const noexcept { return columns_; }
    const std::vector<GridLength>& rows() const noexcept { return rows_; }
    float columnSpacing() const noexcept { return columnSpacing_; }
    float rowSpacing() const noexcept { return rowSpacing_; }

    /// Declarative placement: `child` placed in `row`/`column`, covering
    /// `rowSpan`/`columnSpan` tracks. Identical to the attached properties below,
    /// but usable inside `children({...})`.
    static Element cell(Element child,
                        int row,
                        int column,
                        int rowSpan = 1,
                        int columnSpan = 1);

    static void row(Widget& child, int value);
    static void column(Widget& child, int value);
    /// Number of rows the child covers; values below 1 mean 1.
    static void rowSpan(Widget& child, int value);
    static void columnSpan(Widget& child, int value);

    static int row(const Widget& child);
    static int column(const Widget& child);
    static int rowSpan(const Widget& child);
    static int columnSpan(const Widget& child);

protected:
    Size measure(Size availableSize) override;
    void arrange(Rect finalRect) override;
    void collectProperties(std::vector<PropertyEntry>& properties) const override;

private:
    static TypeId rowProperty() noexcept;
    static TypeId columnProperty() noexcept;
    static TypeId rowSpanProperty() noexcept;
    static TypeId columnSpanProperty() noexcept;

    // Raw writers and by-value readers behind the keys below: the getters return
    // references, which a key's read function cannot use.
    void writeColumns(std::vector<GridLength> value);
    void writeRows(std::vector<GridLength> value);
    void writeColumnSpacing(float value);
    void writeRowSpacing(float value);
    std::vector<GridLength> columnsValue() const { return columns_; }
    std::vector<GridLength> rowsValue() const { return rows_; }

public:
    // Property identities (design 05 §3.4).
    static inline const PropertyKey<std::vector<GridLength>> ColumnsKey =
        detail::makeProperty<std::vector<GridLength>,
                             Grid,
                             &Grid::writeColumns,
                             &Grid::columnsValue>("Grid.Columns", Invalidation::Measure);
    static inline const PropertyKey<std::vector<GridLength>> RowsKey =
        detail::makeProperty<std::vector<GridLength>,
                             Grid,
                             &Grid::writeRows,
                             &Grid::rowsValue>("Grid.Rows", Invalidation::Measure);
    static inline const PropertyKey<float> ColumnSpacingKey =
        detail::makeProperty<float, Grid, &Grid::writeColumnSpacing, &Grid::columnSpacing>(
            "Grid.ColumnSpacing", Invalidation::Measure);
    static inline const PropertyKey<float> RowSpacingKey =
        detail::makeProperty<float, Grid, &Grid::writeRowSpacing, &Grid::rowSpacing>(
            "Grid.RowSpacing", Invalidation::Measure);

private:

    std::vector<GridLength> columns_;
    std::vector<GridLength> rows_;
    float columnSpacing_ = 0.0f;
    float rowSpacing_ = 0.0f;
};

} // namespace jewel
