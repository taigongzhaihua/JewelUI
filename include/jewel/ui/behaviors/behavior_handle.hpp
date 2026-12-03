#pragma once

// MSVC reports 199711L for __cplusplus unless /Zc:__cplusplus is passed.
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/core/ref.hpp>

#include <cstdint>

namespace jewel {

class Control;

namespace detail {
class BehaviorAccess;
}

/// Owning handle returned by `Control::attach` (design 05 §7.5).
///
/// The handle *is* the attachment: dropping it detaches the behavior, and the control
/// going away first makes the handle inert. That makes a behavior's lifetime follow the
/// scope that created it, the same way `Subscription` follows a binding.
class JEWEL_API BehaviorHandle {
public:
    BehaviorHandle() noexcept = default;

    BehaviorHandle(const BehaviorHandle&) = delete;
    BehaviorHandle& operator=(const BehaviorHandle&) = delete;

    BehaviorHandle(BehaviorHandle&& other) noexcept;
    BehaviorHandle& operator=(BehaviorHandle&& other) noexcept;

    /// Detaches now when the behavior is still attached and its control is alive.
    ~BehaviorHandle();

    bool isValid() const noexcept { return id_ != 0; }

    explicit operator bool() const noexcept { return isValid(); }

    /// Attachment this handle refers to; 0 when empty or released.
    std::uint64_t id() const noexcept { return id_; }

    /// Gives up ownership without detaching; pass `id()` to `Control::detachById`.
    std::uint64_t release() noexcept {
        const std::uint64_t id = id_;
        id_ = 0;
        control_.reset();
        return id;
    }

    friend bool operator==(const BehaviorHandle& lhs, const BehaviorHandle& rhs) noexcept {
        return lhs.id_ == rhs.id_;
    }

private:
    friend class Control;
    friend class detail::BehaviorAccess;

    BehaviorHandle(Control* control, std::uint64_t id) noexcept;

    WeakRef<Control> control_;
    std::uint64_t id_ = 0;
};

} // namespace jewel
