#include <jewel/ui/layout.hpp>

#include "ui/layout_data.hpp"

namespace jewel {

bool LayoutSnapshot::isValid() const noexcept {
    return data_ != nullptr;
}

std::span<const LayoutNode> LayoutSnapshot::nodes() const noexcept {
    return data_ != nullptr ? std::span<const LayoutNode>(data_->nodes)
                            : std::span<const LayoutNode>{};
}

Size LayoutSnapshot::availableSize() const noexcept {
    return data_ != nullptr ? data_->availableSize : Size{};
}

float LayoutSnapshot::dpiScale() const noexcept {
    return data_ != nullptr ? data_->dpiScale : 1.0f;
}

std::uint64_t LayoutSnapshot::themeVersion() const noexcept {
    return data_ != nullptr ? data_->themeVersion : 0u;
}

} // namespace jewel
