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
#include <jewel/ui/content_control.hpp>
#include <jewel/ui/input.hpp>
#include <jewel/ui/property_key.hpp>

#include <cstdint>

namespace jewel {

/// Whether an axis scrolls and whether its scroll bar shows (design 05 §5.2).
enum class ScrollBarVisibility : std::uint8_t {
    /// The axis does not scroll; content is measured against the viewport.
    Disabled,
    /// The axis scrolls but shows no bar.
    Hidden,
    /// The bar appears only while the content overflows.
    Auto,
    /// The bar is always there.
    Visible
};

/// Scrolling viewport around a single piece of content.
///
/// The content is measured with an unbounded scrollable axis, so it can be larger
/// than the viewport; the viewer clips it and moves it by `scrollOffset()`. Wheel,
/// arrow, page and home/end keys scroll it, and the offset is always clamped to the
/// scrollable range, so a caller cannot scroll past the content.
///
/// Virtualization hooks in through `viewport()`/`scrollExtent()`/`scrollOffset()`
/// and `onScrollChanged()`: a data driven container inside the viewer queries the
/// visible range instead of instantiating every item (M5).
///
/// Scroll bar visuals are provisional: a single thumb per axis painted with
/// `scrollBarBrush()`. The design language replaces them with template parts and
/// theme tokens in M4.
class JEWEL_API ScrollViewer : public ContentControl {
public:
    ScrollViewer();
    explicit ScrollViewer(Dispatcher& dispatcher);
    ~ScrollViewer() override;

    static TypeId typeTag() noexcept { return typeIdOf<ScrollViewer>(); }

    TypeId typeId() const noexcept override { return typeTag(); }

    ScrollViewer& verticalScrollBarVisibility(ScrollBarVisibility value);
    ScrollViewer& horizontalScrollBarVisibility(ScrollBarVisibility value);
    /// Thickness of a scroll bar in DIP; 0 hides the bars but keeps scrolling.
    ScrollViewer& scrollBarThickness(float value);
    /// Brush of the scroll bar thumbs.
    ScrollViewer& scrollBarBrush(Brush value);

    ScrollBarVisibility verticalScrollBarVisibility() const noexcept { return verticalVisibility_; }

    ScrollBarVisibility horizontalScrollBarVisibility() const noexcept {
        return horizontalVisibility_;
    }

    float scrollBarThickness() const noexcept { return scrollBarThickness_; }

    const Brush& scrollBarBrush() const noexcept { return scrollBarBrush_; }

    /// Hosts an already built widget as the scrolled content. The declarative
    /// `content(Element)` overload takes over once the reconciler can materialize
    /// elements; the last call wins.
    ScrollViewer& content(Ref<Widget> view);
    using ContentControl::content;

    /// Moves the view, clamped to the scrollable range.
    void scrollTo(Point offset);
    /// Adds `delta` to the current offset, clamped the same way.
    void scrollBy(Point delta);

    Point scrollOffset() const noexcept { return offset_; }

    /// Size the content wants, scroll bars excluded.
    Size scrollExtent() const noexcept { return extent_; }

    /// Visible part of the content, scroll bars excluded.
    Size viewport() const noexcept { return viewport_; }

protected:
    Size measure(Size availableSize) override;
    void arrange(Rect finalRect) override;
    void paint(PaintContext& context) override;
    void onPointerEvent(PointerEventArgs& args) override;
    void onKeyEvent(KeyEventArgs& args) override;
    void collectProperties(std::vector<PropertyEntry>& properties) const override;

    /// Called when scrolling moved the offset. The default does nothing; a
    /// virtualizing container overrides it to refresh the items in view.
    virtual void onScrollChanged(Point previous, Point current);

private:
    struct BarLayout {
        bool vertical = false;
        bool horizontal = false;
        /// Visible content area, scroll bars already removed.
        Size viewport;
    };

    /// Resolves which bars show for `inner` (the padding box) and the content
    /// extent, iterating because a bar takes space from the other axis.
    BarLayout resolveBars(Size inner) const;
    /// Clamped offset for the current extent and viewport.
    Point clamped(Point offset) const;
    bool canScrollVertically() const noexcept;
    bool canScrollHorizontally() const noexcept;
    /// Applies a clamped offset; returns true when it changed.
    bool applyOffset(Point value);
    void paintThumb(PaintContext& context, Rect track, float visibleRatio, float offsetRatio) const;

    // Raw writers and a by-value reader behind the keys below: the getters return
    // references, which a key's read function cannot use.
    void writeVerticalVisibility(ScrollBarVisibility value);
    void writeHorizontalVisibility(ScrollBarVisibility value);
    void writeScrollBarThickness(float value);
    void writeScrollBarBrush(Brush value);
    Brush scrollBarBrushValue() const { return scrollBarBrush_; }

public:
    // Property identities (design 05 §3.4).
    static inline const PropertyKey<ScrollBarVisibility> VerticalScrollBarVisibilityKey =
        detail::makeProperty<ScrollBarVisibility,
                             ScrollViewer,
                             &ScrollViewer::writeVerticalVisibility,
                             &ScrollViewer::verticalScrollBarVisibility>(
            "ScrollViewer.VerticalScrollBarVisibility", Invalidation::Measure);
    static inline const PropertyKey<ScrollBarVisibility> HorizontalScrollBarVisibilityKey =
        detail::makeProperty<ScrollBarVisibility,
                             ScrollViewer,
                             &ScrollViewer::writeHorizontalVisibility,
                             &ScrollViewer::horizontalScrollBarVisibility>(
            "ScrollViewer.HorizontalScrollBarVisibility", Invalidation::Measure);
    static inline const PropertyKey<float> ScrollBarThicknessKey =
        detail::makeProperty<float,
                             ScrollViewer,
                             &ScrollViewer::writeScrollBarThickness,
                             &ScrollViewer::scrollBarThickness>("ScrollViewer.ScrollBarThickness",
                                                                Invalidation::Measure);
    static inline const PropertyKey<Brush> ScrollBarBrushKey =
        detail::makeProperty<Brush,
                             ScrollViewer,
                             &ScrollViewer::writeScrollBarBrush,
                             &ScrollViewer::scrollBarBrushValue>("ScrollViewer.ScrollBarBrush",
                                                                 Invalidation::Paint);

private:
    ScrollBarVisibility verticalVisibility_ = ScrollBarVisibility::Auto;
    ScrollBarVisibility horizontalVisibility_ = ScrollBarVisibility::Auto;
    float scrollBarThickness_ = 8.0f;
    Brush scrollBarBrush_;

    /// State of the last pass, read by the accessors and by the input handlers.
    Point offset_;
    Size extent_;
    Size viewport_;
    BarLayout bars_;
};

} // namespace jewel
