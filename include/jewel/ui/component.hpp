#pragma once

// MSVC reports 199711L for __cplusplus unless /Zc:__cplusplus is passed.
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/graphics/geometry.hpp>
#include <jewel/ui/widget.hpp>

#include <functional>
#include <utility>

namespace jewel {

namespace detail {
class ComponentAccess;
} // namespace detail

/// Widget whose subtree is produced by a build function (design 05 §3.3).
///
/// State lives in members; `setState` mutates it and asks for a rebuild. The
/// reconciler calls `build()` on the next pass and reconciles the returned element
/// as this component's only child; until then `invalidate()` only records the
/// request, which is what keeps building side-effect free.
class JEWEL_API Component : public Widget {
public:
    ~Component() override;

    Component(const Component&) = delete;
    Component& operator=(const Component&) = delete;

    /// Requests a rebuild of the subtree on the next pass.
    void invalidate();
    /// Runs `mutate` and then requests a rebuild.
    void setState(std::function<void()> mutate);

    /// True before the first build and between invalidate() and the next rebuild.
    /// A freshly constructed component has never produced a subtree, so the first pass
    /// always builds; without that a directly hosted component would stay empty.
    bool rebuildRequested() const noexcept { return rebuildRequested_ || !built_; }

    /// Number of rebuilds requested so far; diagnostics and tests use it.
    std::uint64_t buildVersion() const noexcept { return buildVersion_; }

    /// Called by the reconciler once the subtree it built has been mounted.
    void clearRebuildRequest() noexcept {
        rebuildRequested_ = false;
        built_ = true;
    }

protected:
    explicit Component(Dispatcher& dispatcher);

    /// The built subtree is the component's content: it is measured inside the padding
    /// box and arranged into it, exactly like a content control. Without these overrides
    /// a component would measure to zero and its subtree would never be laid out.
    Size measure(Size availableSize) override;
    void arrange(Rect finalRect) override;

    /// Builds the subtree. Called on the UI thread.
    virtual Element build() = 0;

    /// Called after the built subtree has been mounted.
    virtual void onMounted() {}

    /// Called before the built subtree is unmounted.
    virtual void onUnmounted() {}

private:
    friend class detail::ComponentAccess;

    bool rebuildRequested_ = false;
    bool built_ = false;
    std::uint64_t buildVersion_ = 0;
};

} // namespace jewel
