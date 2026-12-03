#pragma once

// Painting pieces the interactive controls share: resolving the theme foreground
// and drawing the interaction feedback. Keeping them here is what stops every
// control from re-deriving the same state layer or focus ring.

#include <jewel/graphics/brush.hpp>
#include <jewel/graphics/shape.hpp>
#include <jewel/style/theme.hpp>
#include <jewel/ui/control.hpp>
#include <jewel/ui/paint_context.hpp>

namespace jewel::detail {

/// Foreground a control paints with: the explicit brush when set, otherwise the
/// role from the current theme.
inline Brush resolveForeground(const Brush& explicitBrush,
                               const Theme& theme,
                               style::ColorRole role) {
    return explicitBrush.isNone() ? theme.brush(role) : explicitBrush;
}

/// Interaction feedback for one control (design 08 §5.5, §8.4).
///
/// Pressed and hovered paint the state layer the theme defines; focus paints a ring
/// instead of the 12% layer so a focused control stays readable on its own surface.
/// `overlay` is the layer colour (usually `OnSurface` or `OnPrimary`), `ring` the
/// focus colour (usually `Primary`).
void paintInteraction(PaintContext& context,
                      const Control& control,
                      const Shape& shape,
                      style::ColorRole overlay,
                      style::ColorRole ring);

} // namespace jewel::detail
