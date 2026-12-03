#include <algorithm>
#include <numeric>
#include <utility>

#include "ui/behaviors/behavior_collection.hpp"

namespace jewel {

Behavior::~Behavior() = default;

namespace {

/// One extra reference, immediately handed to the weak handle: the control keeps
/// owning itself, the handle only observes.
WeakRef<Control> observe(Control* control) {
    if (control == nullptr) {
        return {};
    }
    control->addRef();
    const Ref<Control> keep(control);
    return WeakRef<Control>(keep);
}

} // namespace

BehaviorHandle::BehaviorHandle(Control* control, std::uint64_t id) noexcept
    : control_(observe(control)), id_(id) {}

BehaviorHandle::BehaviorHandle(BehaviorHandle&& other) noexcept
    : control_(std::move(other.control_)), id_(other.id_) {
    other.id_ = 0;
    other.control_.reset();
}

BehaviorHandle& BehaviorHandle::operator=(BehaviorHandle&& other) noexcept {
    if (this != &other) {
        if (id_ != 0) {
            if (Control* control = detail::BehaviorAccess::controlOf(*this)) {
                detail::BehaviorAccess::detach(*control, id_);
            }
        }
        control_ = std::move(other.control_);
        id_ = other.id_;
        other.id_ = 0;
        other.control_.reset();
    }
    return *this;
}

BehaviorHandle::~BehaviorHandle() {
    if (id_ != 0) {
        if (Control* control = detail::BehaviorAccess::controlOf(*this)) {
            detail::BehaviorAccess::detach(*control, id_);
        }
    }
}

} // namespace jewel
