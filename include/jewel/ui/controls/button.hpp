#pragma once

// MSVC reports 199711L for __cplusplus unless /Zc:__cplusplus is passed.
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/graphics/brush.hpp>
#include <jewel/graphics/shape.hpp>
#include <jewel/ui/content_control.hpp>
#include <jewel/ui/element.hpp>
#include <jewel/ui/input.hpp>
#include <jewel/ui/command.hpp>
#include <jewel/ui/property_key.hpp>

#include <functional>
#include <memory>
#include <string>

namespace jewel {

/// Push button (design 05 §7.1).
///
/// The default visual is the MD3 filled button: `Primary` surface, `OnPrimary` label,
/// fully rounded corners, state layer on hover/press and a focus ring. Every colour
/// and radius comes from the theme, so the button follows a mode switch without
/// storing a single literal.
///
/// The button owns no paint properties of its own: fill, label colour, outline, font
/// and corners are the `Control::styleOverrides()` fields (design 05 §8.3). An
/// outlined or tonal variant is therefore data, not another setter:
///
/// ```cpp
/// Button("Save").styleOverrides(StyleOverrides{.border = StrokeStyle{2.0f}});
/// ```
///
/// Two content forms exist. With `text()` the button paints its own label in the
/// theme's `LabelLarge` step; with `content()` an ordinary child is mounted and paints
/// itself (its brushes are its own until template binding lands in S4.4).
class JEWEL_API Button : public ContentControl {
public:
    /// Click callback. `args` carries the source widget, so one handler can serve a
    /// list of buttons.
    using ClickHandler = std::function<void(const RoutedEventArgs&)>;

    Button() noexcept = default;
    explicit Button(std::string text);
    explicit Button(Element content);
    explicit Button(Dispatcher& dispatcher);

    static TypeId typeTag() noexcept { return typeIdOf<Button>(); }

    TypeId typeId() const noexcept override { return typeTag(); }

    /// Label painted by the button itself.
    Button& text(std::string value);
    Button& onClick(ClickHandler handler);

    const std::string& text() const noexcept { return text_; }

private:
    std::string textValue() const { return text_; }
    void writeText(std::string value);

public:
    // Property identity (design 05 §3.4). The click handler stays in the payload: a
    // key cannot compare `std::function`, and behaviour is not a value to observe.
    static inline const PropertyKey<std::string> TextKey =
        detail::makeProperty<std::string, Button, &Button::writeText, &Button::textValue>(
            "Button.Text", Invalidation::Measure);

    /// Raises a click like a completed press would; pointer and keyboard input both
    /// end up here, which keeps one path for the handler.
    void performClick();

protected:
    Size measure(Size availableSize) override;
    void paint(PaintContext& context) override;
    void onPointerEvent(PointerEventArgs& args) override;
    void onKeyEvent(KeyEventArgs& args) override;
    void collectProperties(std::vector<PropertyEntry>& properties) const override;
    void applyCommand(const Command& command) override;
    std::shared_ptr<const detail::ElementPayload> snapshotPayload() const override;
    void applyElement(const detail::ElementPayload& payload) override;

private:
    Shape surface() const;
    Brush resolvedBackground() const;
    Brush resolvedForeground() const;
    /// Label layout in the theme's `LabelLarge` step, wrapped to `width`.
    TextLayout labelLayout(float width) const;

    std::string text_;
    ClickHandler click_;
};

} // namespace jewel
