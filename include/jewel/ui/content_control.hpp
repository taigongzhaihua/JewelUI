#pragma once

// MSVC reports 199711L for __cplusplus unless /Zc:__cplusplus is passed.
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/ui/control.hpp>
#include <jewel/ui/element.hpp>

#include <utility>

namespace jewel {

/// Control with a single piece of content.
///
/// The content is an `Element`, not a mounted widget: the reconciler materializes
/// it (M3-S3.2) and inserts the resulting widget as the only child. Until then the
/// value is stored and does not affect the measured size, which is why a content
/// control behaves like an empty control in M3-S3.1.
class JEWEL_API ContentControl : public Control {
public:
    ~ContentControl() override;

    ContentControl(const ContentControl&) = delete;
    ContentControl& operator=(const ContentControl&) = delete;

    ContentControl& content(Element value);
    /// Template used to present the content; null uses the design language default.
    ContentControl& contentTemplate(ControlTemplate value);

    const Element& content() const noexcept { return content_; }

    const ControlTemplate& contentTemplate() const noexcept { return contentTemplate_; }

protected:
    explicit ContentControl(Dispatcher& dispatcher);
    /// Detached construction for declarative builders.
    ContentControl() noexcept = default;

    /// Measures the content child inside the padding box, so a content control is
    /// as large as its content plus padding.
    Size measure(Size availableSize) override;
    /// Arranges the content child inside the padding box.
    void arrange(Rect finalRect) override;

private:
    Element content_;
    ControlTemplate contentTemplate_;
};

} // namespace jewel
