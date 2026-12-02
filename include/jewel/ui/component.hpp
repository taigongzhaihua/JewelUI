#pragma once

// MSVC reports 199711L for __cplusplus unless /Zc:__cplusplus is passed.
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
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

    /// True between invalidate() and the next rebuild.
    bool rebuildRequested() const noexcept { return rebuildRequested_; }

    /// Number of rebuilds requested so far; diagnostics and tests use it.
    std::uint64_t buildVersion() const noexcept { return buildVersion_; }

    /// Called by the reconciler once the subtree it built has been mounted.
    void clearRebuildRequest() noexcept { rebuildRequested_ = false; }

protected:
    explicit Component(Dispatcher& dispatcher);

    /// Builds the subtree. Called on the UI thread.
    virtual Element build() = 0;

    /// Called after the built subtree has been mounted.
    virtual void onMounted() {}

    /// Called before the built subtree is unmounted.
    virtual void onUnmounted() {}

private:
    friend class detail::ComponentAccess;

    bool rebuildRequested_ = false;
    std::uint64_t buildVersion_ = 0;
};

} // namespace jewel
