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

std::string_view Element::part() const noexcept {
    return data_ != nullptr ? std::string_view(data_->part) : std::string_view{};
}

Element Element::withKey(std::string_view key) const {
    if (data_ == nullptr) {
        return Element{};
    }
    auto data = std::make_shared<detail::ElementData>(*data_);
    data->key = key;
    return detail::ElementAccess::adopt(std::move(data));
}

Element Element::withPart(std::string_view name) const {
    return detail::ElementAccess::withPart(*this, name);
}

Element Element::withCommand(Command command) const {
    if (data_ == nullptr) {
        return Element{};
    }
    auto data = std::make_shared<detail::ElementData>(*data_);
    data->command = std::make_shared<const Command>(std::move(command));
    return detail::ElementAccess::adopt(std::move(data));
}

const Command* Element::command() const noexcept {
    return detail::ElementAccess::command(*this);
}

Element Element::withAttached(TypeId property, AttachedValue value) const {
    if (data_ == nullptr || !property.isValid()) {
        return *this;
    }
    auto data = std::make_shared<detail::ElementData>(*data_);
    for (auto& entry : data->attachments) {
        if (entry.first == property) {
            entry.second = value;
            return detail::ElementAccess::adopt(std::move(data));
        }
    }
    data->attachments.emplace_back(property, value);
    return detail::ElementAccess::adopt(std::move(data));
}

namespace detail {

Element ElementAccess::withProperty(const Element& element,
                                    const PropertyKeyBase& key,
                                    std::shared_ptr<const void> value,
                                    std::shared_ptr<const void> binding) {
    if (ElementAccess::get(element) == nullptr) {
        return Element{};
    }
    auto data = std::make_shared<ElementData>(*ElementAccess::get(element));
    const auto previous = properties(element);
    auto entries = std::make_shared<std::vector<PropertyEntry>>();
    entries->reserve(previous.size() + 1);
    entries->assign(previous.begin(), previous.end());
    data->properties = entries;
    for (PropertyEntry& entry : *entries) {
        if (entry.key == &key) {
            entry.value = std::move(value);
            entry.binding = std::move(binding);
            return ElementAccess::adopt(std::move(data));
        }
    }
    entries->push_back(PropertyEntry{&key, std::move(value), std::move(binding)});
    return ElementAccess::adopt(std::move(data));
}

Element ElementAccess::withPart(const Element& element, std::string_view name) {
    if (ElementAccess::get(element) == nullptr) {
        return Element{};
    }
    auto data = std::make_shared<ElementData>(*ElementAccess::get(element));
    data->part = name;
    return ElementAccess::adopt(std::move(data));
}

} // namespace detail

Element Element::withPropertyValue(const PropertyKeyBase& key,
                                   std::shared_ptr<const void> value) const {
    return detail::ElementAccess::withProperty(*this, key, std::move(value), nullptr);
}

Element Element::withBindingValue(const PropertyKeyBase& key,
                                  std::shared_ptr<const void> binding) const {
    return detail::ElementAccess::withProperty(*this, key, nullptr, std::move(binding));
}

AttachedValue Element::attached(TypeId property) const noexcept {    if (data_ != nullptr) {
        for (const auto& entry : data_->attachments) {
            if (entry.first == property) {
                return entry.second;
            }
        }
    }
    return AttachedValue{};
}

std::size_t Element::attachmentCount() const noexcept {
    return data_ != nullptr ? data_->attachments.size() : 0u;
}

} // namespace jewel
