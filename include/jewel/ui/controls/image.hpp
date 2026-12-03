#pragma once

// MSVC reports 199711L for __cplusplus unless /Zc:__cplusplus is passed.
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/graphics/image_brush.hpp>
#include <jewel/ui/control.hpp>
#include <jewel/ui/property_key.hpp>

#include <memory>

namespace jewel {

/// Bitmap painted through an `ImageBrush` (design 05 §7.1).
///
/// The brush already owns the bitmap, source rectangle, stretch mode, tint and
/// sampling, so the control only decides the destination rectangle: its own bounds.
/// A source with no bitmap measures as empty and paints nothing.
class JEWEL_API Image : public Control {
public:
    Image() noexcept = default;
    explicit Image(ImageBrush source);
    explicit Image(Dispatcher& dispatcher);

    static TypeId typeTag() noexcept { return typeIdOf<Image>(); }

    TypeId typeId() const noexcept override { return typeTag(); }

    Image& source(ImageBrush value);
    /// How the bitmap fills the bounds; writes the brush's stretch mode.
    Image& stretch(Stretch value);

    const ImageBrush& source() const noexcept { return source_; }

    /// Natural size of the bitmap in DIP, i.e. what the control asks for.
    Size naturalSize() const noexcept;

private:
    // Raw writer/reader pairs the keys below are built from; declared first because a
    // static member initializer can only name members that are already declared.
    void writeSource(ImageBrush value);
    void writeStretch(Stretch value);
    ImageBrush sourceValue() const { return source_; }
    Stretch stretchValue() const noexcept { return source_.stretch; }

public:
    // Property identities (design 05 §3.4).
    static inline const PropertyKey<ImageBrush> SourceKey =
        detail::makeProperty<ImageBrush, Image, &Image::writeSource, &Image::sourceValue>(
            "Image.Source", Invalidation::Measure);
    static inline const PropertyKey<Stretch> StretchKey =
        detail::makeProperty<Stretch, Image, &Image::writeStretch, &Image::stretchValue>(
            "Image.Stretch", Invalidation::Paint);

protected:
    Size measure(Size availableSize) override;
    void paint(PaintContext& context) override;
    void collectProperties(std::vector<PropertyEntry>& properties) const override;

private:
    ImageBrush source_;
};

} // namespace jewel
