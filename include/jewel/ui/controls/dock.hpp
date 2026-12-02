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

#include <cstdint>

namespace jewel {

/// Edge a docked child reserves for itself (design 05 §5.2).
enum class DockSide : std::uint8_t {
    /// Full height strip on the left of what is left.
    Left,
    /// Full width strip at the top of what is left.
    Top,
    /// Full height strip on the right of what is left.
    Right,
    /// Full width strip at the bottom of what is left.
    Bottom,
    /// Whatever is left after the other children took their strips.
    Fill
};

/// Docks children to the edges of its content box, in child order.
///
/// Every child takes a strip of the remaining area along the side it declares,
/// and the remaining area shrinks accordingly. `Fill` children take what is left at
/// the point they are reached, which is what makes "toolbar + status bar + fill"
/// expressible without a `lastChildFill` flag.
class JEWEL_API Dock : public Panel {
public:
    Dock() noexcept = default;
    explicit Dock(Dispatcher& dispatcher);

    static TypeId typeTag() noexcept { return typeIdOf<Dock>(); }

    TypeId typeId() const noexcept override { return typeTag(); }

    /// Declarative placement: `child` docked to `side`. Same as the attached
    /// property below, but usable inside `children({...})`.
    static Element dock(Element child, DockSide side);

    /// Attached side of `child`, `DockSide::Left` when unset.
    static void side(Widget& child, DockSide value);
    static DockSide side(const Widget& child);

protected:
    Size measure(Size availableSize) override;
    void arrange(Rect finalRect) override;

private:
    static TypeId sideProperty() noexcept;
};

} // namespace jewel
