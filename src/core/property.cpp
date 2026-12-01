#include <jewel/core/detail/property_core.hpp>

#include <algorithm>
#include <vector>

namespace jewel::detail {
namespace {

std::vector<const void*>& notificationStack() noexcept {
    thread_local std::vector<const void*> stack;
    return stack;
}

} // namespace

bool enterPropertyNotification(const void* owner) noexcept {
    std::vector<const void*>& stack = notificationStack();
    const auto depth = std::count(stack.begin(), stack.end(), owner);
    if (depth >= kMaxPropertyReentrancy) {
        return false;
    }
    stack.push_back(owner);
    return true;
}

void leavePropertyNotification(const void* owner) noexcept {
    std::vector<const void*>& stack = notificationStack();
    const auto it = std::find(stack.rbegin(), stack.rend(), owner);
    if (it != stack.rend()) {
        stack.erase(std::next(it).base());
    }
}

} // namespace jewel::detail
