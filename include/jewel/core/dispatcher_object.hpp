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
class JEWEL_API DispatcherObject : public Object {
public:
    ~DispatcherObject() override;

    Dispatcher& dispatcher() const noexcept;
    bool checkAccess() const noexcept;

    /// Aborts in debug builds when the caller is not on the owning thread;
    /// compiles to nothing in release builds.
    void verifyAccess() const;

protected:
    explicit DispatcherObject(Dispatcher& dispatcher);

private:
    Dispatcher* dispatcher_;
};

} // namespace jewel
