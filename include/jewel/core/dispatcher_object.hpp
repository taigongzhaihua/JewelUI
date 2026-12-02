#pragma once

// MSVC reports 199711L for __cplusplus unless /Zc:__cplusplus is passed.
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/dispatcher.hpp>
#include <jewel/core/object.hpp>

namespace jewel {

/// Object bound to the thread that owns a Dispatcher.
///
/// Public members require access from the owning thread unless documented
/// otherwise. The last reference must be released on that thread; a debug
/// build asserts it. The dispatcher must outlive its objects.
///
/// A detached object (`isAttached()` is false) has no owning thread: declarative
/// builders use that mode to record properties without a dispatcher, and a
/// reconciled widget is created attached. Thread checks are no-ops while detached.
class JEWEL_API DispatcherObject : public Object {
public:
    ~DispatcherObject() override;

    Dispatcher& dispatcher() const noexcept;
    /// False for a builder that has not been mounted yet.
    bool isAttached() const noexcept { return dispatcher_ != nullptr; }

    bool checkAccess() const noexcept;

    /// Aborts in debug builds when the caller is not on the owning thread;
    /// compiles to nothing in release builds and does nothing while detached.
    void verifyAccess() const;

protected:
    explicit DispatcherObject(Dispatcher& dispatcher);
    /// Detached construction, for declarative builders.
    DispatcherObject() noexcept = default;

private:
    Dispatcher* dispatcher_ = nullptr;
};

} // namespace jewel
