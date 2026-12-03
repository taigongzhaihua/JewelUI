#pragma once

// MSVC reports 199711L for __cplusplus unless /Zc:__cplusplus is passed.
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/graphics/brush.hpp>
#include <jewel/graphics/geometry.hpp>
#include <jewel/graphics/shape.hpp>
#include <jewel/graphics/stroke_style.hpp>
#include <jewel/ui/content_control.hpp>
#include <jewel/ui/element.hpp>
#include <jewel/ui/property_key.hpp>

#include <memory>

namespace jewel {

/// Filled, outlined box around a single child (design 05 §7.2).
///
/// The geometry is one `Shape`, so a rounded rectangle, a custom shape and a clipped
/// surface all paint through the same SDF path. Corners are plain geometry: the four
/// values are independent, and `cornerRadius(float)` only writes all of them at once.
///
/// `background()`, `border()` and `cornerRadius()` are typed forwards onto the
/// control's `StyleOverrides` (design 05 §8.3); they exist because a border frame *is*
/// its fill and outline, not because the control keeps a second copy. `shape()` is the
/// one member of its own, because geometry is not a style override. The border is a
/// centred stroke, i.e. half of it sits inside the bounds.
class JEWEL_API Border : public ContentControl {
public:
    Border() noexcept = default;
    explicit Border(Element child);
    explicit Border(Dispatcher& dispatcher);

    static TypeId typeTag() noexcept { return typeIdOf<Border>(); }

    TypeId typeId() const noexcept override { return typeTag(); }

    /// Surface fill; `Brush::none()` leaves it transparent.
    Border& background(Brush value);
    /// Outline geometry and paint; width 0 or an empty brush paints nothing.
    Border& border(StrokeStyle value);
    /// Four independent radii, clockwise from the top left.
    Border& cornerRadius(CornerRadii value);
    /// Shorthand for four identical radii; negative values are treated as 0.
    Border& cornerRadius(float value);
    /// Explicit geometry; an empty shape returns to the generated rectangle.
    Border& shape(Shape value);

    Brush background() const;

    StrokeStyle border() const;

    CornerRadii cornerRadius() const;

    const Shape& shape() const noexcept { return shape_; }

    // Property identities (design 05 §3.4). One key per appearance property; the
    // setters, an Element value and a Binding all write through these.
    static const PropertyKey<Brush> BackgroundKey;
    static const PropertyKey<StrokeStyle> BorderKey;
    static const PropertyKey<CornerRadii> CornerRadiusKey;
    static const PropertyKey<Shape> ShapeKey;

protected:
    void paint(PaintContext& context) override;
    /// Properties this class declares on its element (design 05 §3.4).
    void collectProperties(std::vector<PropertyEntry>& properties) const override;

private:
    /// Explicit shape when set, the rounded rectangle of the local box otherwise.
    Shape outline() const;

    // Raw writes: the single implementation behind each key. The public setters call
    // `setProperty`, which lands here and then notifies observers; the key adapters
    // call these directly, which is why there is no recursion.
    void writeBackground(Brush value);
    void writeBorder(StrokeStyle value);
    void writeCornerRadius(CornerRadii value);
    void writeShape(Shape value);

    // Type-erased adapters behind the property keys. Static members so they can reach
    // the private writers; a static member function is an ordinary function pointer,
    // which is what `PropertyKey<T>` stores.
    static bool applyBackground(Widget& widget, const Brush& value);
    static bool applyBorder(Widget& widget, const StrokeStyle& value);
    static bool applyCornerRadius(Widget& widget, const CornerRadii& value);
    static bool applyShape(Widget& widget, const Shape& value);
    static Brush readBackground(const Widget& widget);
    static StrokeStyle readBorder(const Widget& widget);
    static CornerRadii readCornerRadius(const Widget& widget);
    static Shape readShape(const Widget& widget);

    Shape shape_;
};

} // namespace jewel
