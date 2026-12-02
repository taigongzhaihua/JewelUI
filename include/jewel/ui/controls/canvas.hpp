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

namespace jewel {

/// Absolute positioning (design 05 §5.2).
///
/// A child's slot is its own measured size placed at the attached `left`/`top`
/// offset, so a canvas never stretches its children; unset offsets are 0. The
/// canvas itself is as large as the farthest right/bottom child, which is what makes
/// it usable inside a `ScrollViewer`.
class JEWEL_API Canvas : public Panel {
public:
    Canvas() noexcept = default;
    explicit Canvas(Dispatcher& dispatcher);

    static TypeId typeTag() noexcept { return typeIdOf<Canvas>(); }

    TypeId typeId() const noexcept override { return typeTag(); }

    /// Declarative placement: `child` at `left`/`top` inside its canvas. Same as the
    /// attached properties below, but usable inside `children({...})`.
    static Element place(Element child, float left, float top);

    /// Attached horizontal offset of `child` inside its canvas, in DIP.
    static void left(Widget& child, float value);
    /// Attached vertical offset of `child` inside its canvas, in DIP.
    static void top(Widget& child, float value);

    static float left(const Widget& child);
    static float top(const Widget& child);

protected:
    Size measure(Size availableSize) override;
    void arrange(Rect finalRect) override;

private:
    static TypeId leftProperty() noexcept;
    static TypeId topProperty() noexcept;
};

} // namespace jewel
