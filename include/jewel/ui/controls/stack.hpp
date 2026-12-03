#pragma once

// MSVC reports 199711L for __cplusplus unless /Zc:__cplusplus is passed.
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/ui/panel.hpp>
#include <jewel/ui/property_key.hpp>

#include <cstdint>
#include <memory>
#include <vector>

namespace jewel {

/// Which axis a `LinearPanel` stacks along.
enum class StackAxis : std::uint8_t { Vertical, Horizontal };

/// Children laid out one after another along `axis` (design 05 §5.2).
///
/// Measurement follows one rule for both axes: children are measured with an
/// unbounded main axis and the content box extent on the cross axis, so a child
/// always gets its natural main size and the panel reports the total. A child's
/// own alignment still applies inside the cross extent it is given.
///
/// `Column` and `Row` are the named specializations; deriving from this class is
/// how a caller asks for the axis at runtime.
class JEWEL_API LinearPanel : public Panel {
public:
    /// Gap between consecutive visible children, in DIP. Negative is treated as 0.
    LinearPanel& spacing(float value);
    float spacing() const noexcept { return spacing_; }

    StackAxis axis() const noexcept { return axis_; }

protected:
    LinearPanel(Dispatcher& dispatcher, StackAxis axis);
    LinearPanel() noexcept = default;

    Size measure(Size availableSize) override;
    void arrange(Rect finalRect) override;
    void collectProperties(std::vector<PropertyEntry>& properties) const override;

private:
    void writeSpacing(float value);

public:
    // Property identity (design 05 §3.4).
    static inline const PropertyKey<float> SpacingKey =
        detail::makeProperty<float,
                             LinearPanel,
                             &LinearPanel::writeSpacing,
                             &LinearPanel::spacing>("LinearPanel.Spacing",
                                                    Invalidation::Measure);

private:
    StackAxis axis_ = StackAxis::Vertical;
    float spacing_ = 0.0f;
};

/// Vertical stack: children keep their measured height and share the content width.
class JEWEL_API Column : public LinearPanel {
public:
    Column() noexcept = default;
    explicit Column(Dispatcher& dispatcher);

    static TypeId typeTag() noexcept { return typeIdOf<Column>(); }

    TypeId typeId() const noexcept override { return typeTag(); }
};

/// Horizontal stack: children keep their measured width and share the content height.
class JEWEL_API Row : public LinearPanel {
public:
    Row() noexcept = default;
    explicit Row(Dispatcher& dispatcher);

    static TypeId typeTag() noexcept { return typeIdOf<Row>(); }

    TypeId typeId() const noexcept override { return typeTag(); }
};

/// Children stacked into the same slot (design 05 §5.2).
///
/// The panel is as large as its largest child; every child is arranged over the
/// whole content box, so alignment and `zIndex` decide what covers what.
class JEWEL_API Stack : public Panel {
public:
    Stack() noexcept = default;
    explicit Stack(Dispatcher& dispatcher);

    static TypeId typeTag() noexcept { return typeIdOf<Stack>(); }

    TypeId typeId() const noexcept override { return typeTag(); }

protected:
    Size measure(Size availableSize) override;
    void arrange(Rect finalRect) override;
};

} // namespace jewel
