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
/// The content arrives one of two ways, and the last call wins:
///
/// * `content(Element)` — declarative. The value is stored as an element and the
///   reconciler materializes it into the only child, which is what builders use.
/// * `content(Ref<Widget>)` — an already built widget, for hosts that own a concrete
///   widget instance (a custom view, a sample page) instead of an element tree.
///
/// Until the content is mounted the value only affects the measured size through the
/// child list, so a content control behaves like an empty control before mounting.
class JEWEL_API ContentControl : public Control {
public:
    ~ContentControl() override;

    ContentControl(const ContentControl&) = delete;
    ContentControl& operator=(const ContentControl&) = delete;

    ContentControl& content(Element value);
    /// Hosts an already built widget as the single content child, replacing any element
    /// content. This is the escape hatch for content the reconciler cannot create.
    ContentControl& content(Ref<Widget> view);
    /// Template used to present the content; null uses the design language default.
    ContentControl& contentTemplate(ControlTemplate value);

    const Element& content() const noexcept { return content_; }
    /// Widget attached through `content(Ref<Widget>)`; null when the element channel
    /// holds the content instead.
    const Ref<Widget>& contentView() const noexcept { return contentView_; }

    const ControlTemplate& contentTemplate() const noexcept { return contentTemplate_; }

protected:
    explicit ContentControl(Dispatcher& dispatcher);
    /// Detached construction for declarative builders.
    ContentControl() noexcept = default;

    /// Runs after either content channel changed. Hosts that have to mount the content
    /// themselves (a window with a live surface, a scroller) override it; the default
    /// does nothing, which leaves mounting to the reconciler.
    virtual void onContentChanged() {}

    /// Measures the content child inside the padding box, so a content control is
    /// as large as its content plus padding.
    Size measure(Size availableSize) override;
    /// Arranges the content child inside the padding box.
    void arrange(Rect finalRect) override;

private:
    Element content_;
    Ref<Widget> contentView_;
    ControlTemplate contentTemplate_;
};

} // namespace jewel
