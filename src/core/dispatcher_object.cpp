#include <jewel/core/dispatcher_object.hpp>

#include <jewel/core/log.hpp>

namespace jewel {

DispatcherObject::DispatcherObject(Dispatcher& dispatcher) : dispatcher_(&dispatcher) {
    JEWEL_ASSERT(dispatcher.checkAccess());
}

DispatcherObject::~DispatcherObject() {
#if !defined(NDEBUG)
    if (dispatcher_ != nullptr && !dispatcher_->checkAccess()) {
        detail::assertionFailed("DispatcherObject released off the owning thread", __FILE__,
                                __LINE__, __func__);
    }
#endif
}

Dispatcher& DispatcherObject::dispatcher() const noexcept {
    return *dispatcher_;
}

bool DispatcherObject::checkAccess() const noexcept {
    return dispatcher_ != nullptr && dispatcher_->checkAccess();
}

void DispatcherObject::verifyAccess() const {
#if !defined(NDEBUG)
    if (!checkAccess()) {
        detail::assertionFailed("DispatcherObject::checkAccess()", __FILE__, __LINE__, __func__);
    }
#endif
}

} // namespace jewel
