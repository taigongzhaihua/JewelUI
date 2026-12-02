#include <jewel/ui/layout.hpp>

#include "ui/layout_data.hpp"

namespace jewel {

bool LayoutResult::isValid() const noexcept {
    return data_ != nullptr;
}

std::span<const LayoutNodeResult> LayoutResult::nodes() const noexcept {
    return data_ != nullptr ? std::span<const LayoutNodeResult>(data_->nodes)
                            : std::span<const LayoutNodeResult>{};
}

Size LayoutResult::size() const noexcept {
    return data_ != nullptr ? data_->size : Size{};
}

LayoutSnapshot LayoutResult::snapshot() const noexcept {
    if (data_ == nullptr || data_->snapshot == nullptr) {
        return LayoutSnapshot{};
    }
    return detail::LayoutAccess::adopt(data_->snapshot);
}

} // namespace jewel
