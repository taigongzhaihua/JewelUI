#include <jewel/core/dispatcher.hpp>

#include <jewel/core/log.hpp>
#include <jewel/core/result.hpp>

namespace jewel {
namespace {

thread_local Dispatcher* t_currentDispatcher = nullptr;

} // namespace

Dispatcher::Dispatcher() noexcept : threadId_(std::this_thread::get_id()) {
    JEWEL_ASSERT(t_currentDispatcher == nullptr);
    t_currentDispatcher = this;
}

Dispatcher::~Dispatcher() {
    if (t_currentDispatcher == this) {
        t_currentDispatcher = nullptr;
    }
}

Dispatcher& Dispatcher::current() {
    JEWEL_ASSERT(t_currentDispatcher != nullptr);
    if (t_currentDispatcher == nullptr) {
        throw LogicError("Dispatcher::current() called on a thread without a dispatcher");
    }
    return *t_currentDispatcher;
}

Dispatcher* Dispatcher::tryCurrent() noexcept {
    return t_currentDispatcher;
}

bool Dispatcher::checkAccess() const noexcept {
    return std::this_thread::get_id() == threadId_;
}

void Dispatcher::verifyAccess() const {
#if !defined(NDEBUG)
    if (!checkAccess()) {
        detail::assertionFailed("checkAccess()", __FILE__, __LINE__, __func__);
    }
#endif
}

std::thread::id Dispatcher::threadId() const noexcept {
    return threadId_;
}

} // namespace jewel
