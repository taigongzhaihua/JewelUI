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
#include <jewel/text/text_layout.hpp>
#include <jewel/ui/control.hpp>
#include <jewel/ui/input.hpp>
#include <jewel/ui/property_key.hpp>

#include <cstddef>
#include <memory>
#include <string>
#include <string_view>

namespace jewel {

/// Single-line text editor (design 05 §7.1, §9.4).
///
/// What works today: typing (including text delivered by the platform IME), caret
/// movement, backspace/delete, shift-selection, click-to-place-caret and drag
/// selection, plus a placeholder shown while the text is empty. Clipboard, undo and
/// preedit underlines are declared in §9.4 and land with the input milestone.
///
/// The control paints itself with the theme's `BodyLarge` step on a filled MD3 text
/// field surface; the caret is a 2 DIP rule in `Primary`.
class JEWEL_API TextBox : public Control {
public:
    TextBox() noexcept;
    explicit TextBox(std::string text);
    explicit TextBox(Dispatcher& dispatcher);

    static TypeId typeTag() noexcept { return typeIdOf<TextBox>(); }

    TypeId typeId() const noexcept override { return typeTag(); }

    /// Sets the text and puts the caret at its end, like a programmatic reset.
    TextBox& text(std::string value);
    /// Shown while the text is empty and the box is not focused.
    TextBox& placeholder(std::string value);

    const std::string& text() const noexcept { return text_; }

    const std::string& placeholder() const noexcept { return placeholder_; }

    /// Caret position as a byte offset into `text()`.
    std::size_t caretIndex() const noexcept { return caret_; }

    /// Start of the selection, i.e. the smaller of anchor and caret.
    std::size_t selectionStart() const noexcept;

    /// Selection length in bytes; 0 when only the caret is visible.
    std::size_t selectionLength() const noexcept;

    /// Selects everything; the caret moves to the end.
    void selectAll();

private:
    std::string textValue() const { return text_; }
    std::string placeholderValue() const { return placeholder_; }
    void writeText(std::string value);
    void writePlaceholder(std::string value);

public:
    // Property identities (design 05 §3.4).
    static inline const PropertyKey<std::string> TextKey =
        detail::makeProperty<std::string, TextBox, &TextBox::writeText, &TextBox::textValue>(
            "TextBox.Text", Invalidation::Measure);
    static inline const PropertyKey<std::string> PlaceholderKey =
        detail::makeProperty<std::string,
                             TextBox,
                             &TextBox::writePlaceholder,
                             &TextBox::placeholderValue>("TextBox.Placeholder",
                                                         Invalidation::Paint);

protected:
    Size measure(Size availableSize) override;
    void paint(PaintContext& context) override;
    void onPointerEvent(PointerEventArgs& args) override;
    void onKeyEvent(KeyEventArgs& args) override;
    void onTextInput(TextInputEventArgs& args) override;
    void onFocusChanged(FocusEventArgs& args) override;
    void collectProperties(std::vector<PropertyEntry>& properties) const override;

private:
    /// Layout of `text_` (or the placeholder) inside `width`.
    TextLayout buildLayout(float width, bool usePlaceholder) const;
    /// Removes the selection, if any, and returns the offset it started at.
    std::size_t eraseSelection();
    /// Inserts `utf8` at the caret, replacing the selection.
    void insertAtCaret(std::string_view utf8);
    /// Moves the caret one cluster left/right, extending the selection when asked.
    void moveCaret(bool forward, bool extend);
    void moveCaretTo(std::size_t offset, bool extend);
    /// Byte offset of the cluster boundary before/after `offset`.
    std::size_t previousBoundary(std::size_t offset) const;
    std::size_t nextBoundary(std::size_t offset) const;

    std::string text_;
    std::string placeholder_;
    /// Byte offset; always on a cluster boundary.
    std::size_t caret_ = 0;
    /// Other end of the selection. Equal to `caret_` when nothing is selected.
    std::size_t anchor_ = 0;
    bool dragging_ = false;
};

} // namespace jewel
