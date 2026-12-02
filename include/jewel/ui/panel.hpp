#pragma once

// MSVC reports 199711L for __cplusplus unless /Zc:__cplusplus is passed.
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/ui/widget.hpp>

#include <cstddef>
#include <utility>
#include <vector>

namespace jewel {

/// Base of the built-in layout containers (design 05 §5.2).
///
/// A panel owns nothing but its child list: measuring and arranging children is
/// what each container decides, so the only code that would otherwise be copied
/// into every one of them lives here.
///
/// Panels are not controls: a container is never a tab stop or a pointer target
/// of its own, only its children are.
class JEWEL_API Panel : public Widget {
public:
    ~Panel() override;

    Panel(const Panel&) = delete;
    Panel& operator=(const Panel&) = delete;
    /// Appends `child`. Order is the layout order and the paint order.
    Panel& add(Ref<Widget> child);
    /// Appends every child in `children`.
    Panel& addAll(std::vector<Ref<Widget>> children);
    /// Replaces the child list; public because a panel has no other content.
    using Widget::setChildren;
    /// Drops every child.
    void removeAll();

    std::size_t childCount() const noexcept { return children().size(); }

    /// Child at `index`, or an empty reference when out of range.
    Ref<Widget> childAt(std::size_t index) const;

protected:
    explicit Panel(Dispatcher& dispatcher);
    Panel() noexcept = default;
};

} // namespace jewel
