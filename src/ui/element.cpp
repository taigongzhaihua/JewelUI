#include <jewel/ui/element.hpp>
#include <jewel/ui/properties.hpp>

#include <algorithm>
#include <iterator>
#include <string_view>
#include <unordered_set>
#include <utility>

#include "ui/behaviors/behavior_collection.hpp"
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

namespace {

using BehaviorList = std::shared_ptr<const detail::BehaviorAccess::Declarations>;
const auto& behaviorKey = detail::BehaviorAccess::declarationsProperty;

BehaviorList mergeBehavior(const void* value, std::shared_ptr<const detail::BehaviorDeclaration> config) {
    if (!config) {
        throw LogicError("A consumed behavior declaration cannot be reused");
    }
    auto list = std::make_shared<detail::BehaviorAccess::Declarations>();
    if (const auto* stored = static_cast<const BehaviorList*>(value); stored && *stored) {
        const auto& previous = *stored;
        list->reserve(previous->size() + 1);
        list->assign(previous->begin(), previous->end());
    }
    const auto existing = std::ranges::find(*list, config->type, &detail::BehaviorDeclaration::type);
    if (existing == list->end()) {
        list->push_back(std::move(config));
    } else {
        *existing = std::move(config);
    }
    return list;
}

} // namespace

void detail::PropertyPipe::addBehavior(std::shared_ptr<const BehaviorDeclaration> config) {
    prepareEntries();
    const auto found = std::ranges::find(entries_, &behaviorKey, &PropertyEntry::key);
    const auto* previous = found == entries_.end() ? nullptr : found->value.get();
    auto value = std::make_shared<const BehaviorList>(mergeBehavior(previous, std::move(config)));
    if (found == entries_.end()) {
        entries_.push_back({&behaviorKey, std::move(value), {}});
    } else {
        found->value = std::move(value);
    }
}

Element Element::withBehaviorConfig(std::shared_ptr<const detail::BehaviorDeclaration> config) const {
    const auto entries = detail::ElementAccess::properties(*this);
    const auto found = std::ranges::find(entries, &behaviorKey, &PropertyEntry::key);
    const auto* previous = found == entries.end() ? nullptr : found->value.get();
    return withProperty<BehaviorList>(behaviorKey, mergeBehavior(previous, std::move(config)));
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

namespace detail {

std::shared_ptr<const std::vector<PropertyEntry>>
ElementAccess::freezeProperties(std::vector<PropertyEntry> entries, std::span<PropertyEntry> changes) {
    // 逆序只保留每个键最后一项，标记完成后再压实，避免改变有效声明的相对顺序。
    const auto mark = [&](auto firstSeen) {
        bool compact = false;
        for (std::size_t i = entries.size(); i > 0; --i) {
            auto& entry = entries[i - 1];
            if (!entry.key || (!entry.value && !entry.isBinding()) || !firstSeen(i - 1)) {
                entry.key = nullptr;
                compact = true;
            }
        }
        return compact;
    };
    // 复用去重索引覆盖已有属性。新附加项按第一次出现的位置追加，后续同键仅换值。
    auto extra = changes.first(0);
    const auto merge = [&](auto lookup) {
        for (auto& change : changes) {
            if (auto* existing = lookup(change.key)) {
                *existing = std::move(change);
            } else if (const auto found = std::ranges::find(extra, change.key, &PropertyEntry::key);
                       found != extra.end()) {
                *found = std::move(change);
            } else {
                extra = changes.first(extra.size() + 1);
                if (&extra.back() != &change) {
                    extra.back() = std::move(change);
                }
            }
        }
    };
    bool compact;
    if (entries.size() <= PropertySlots::capacity) {
        PropertySlots slots;
        compact = mark([&](std::size_t i) {
            auto& position = slots.slot(entries, entries[i].key);
            if (position) {
                return false;
            }
            position = static_cast<std::uint8_t>(i + 1);
            return true;
        });
        merge([&](const auto* key) {
            const auto position = slots.slot(entries, key);
            return position ? &entries[position - 1] : nullptr;
        });
    } else {
        std::unordered_set<const PropertyDescriptorBase*> seen;
        compact = mark([&](std::size_t i) { return seen.insert(entries[i].key).second; });
        merge([&](const auto* key) {
            const auto found = std::ranges::find(entries, key, &PropertyEntry::key);
            return found == entries.end() ? nullptr : &*found;
        });
    }
    if (compact) {
        std::erase_if(entries, [](const auto& entry) { return !entry.key; });
    }
    if (!extra.empty()) {
        entries.reserve(entries.size() + extra.size());
        std::move(extra.begin(), extra.end(), std::back_inserter(entries));
    }
    if (entries.empty()) {
        return {};
    }
    return std::make_shared<const std::vector<PropertyEntry>>(std::move(entries));
}

Element ElementAccess::withProperty(const Element& element,
                                    const PropertyDescriptorBase& key,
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

Element Element::withPropertyValue(const PropertyDescriptorBase& key,
                                   std::shared_ptr<const void> value) const {
    return detail::ElementAccess::withProperty(*this, key, std::move(value), nullptr);
}

Element Element::withBindingValue(const PropertyDescriptorBase& key,
                                  std::shared_ptr<const void> binding) const {
    return detail::ElementAccess::withProperty(*this, key, nullptr, std::move(binding));
}

} // namespace jewel
