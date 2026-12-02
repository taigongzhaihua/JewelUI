#include <jewel/ui/element.hpp>

#include <string_view>
#include <utility>

#include "ui/element_internal.hpp"

namespace jewel {

TypeId Element::type() const noexcept {
    return data_ != nullptr ? data_->type : TypeId{};
}

std::string_view Element::key() const noexcept {
    return data_ != nullptr ? std::string_view(data_->key) : std::string_view{};
}

std::span<const Element> Element::children() const noexcept {
    return data_ != nullptr ? std::span<const Element>(data_->children)
                            : std::span<const Element>{};
}

std::uint64_t Element::version() const noexcept {
    return data_ != nullptr ? data_->version : 0u;
}

Element Element::withKey(std::string_view key) const {
    if (data_ == nullptr) {
        return Element{};
    }
    auto data = std::make_shared<detail::ElementData>(*data_);
    data->key = key;
    return detail::ElementAccess::adopt(std::move(data));
}

} // namespace jewel
