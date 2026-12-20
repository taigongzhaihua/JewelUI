#include <jewel/ui/templates/template_registry.hpp>

#include <algorithm>
#include <string_view>
#include <utility>

namespace jewel {

ControlTemplate& ControlTemplate::part(std::string name, TypeId type, bool required) {
    parts_.push_back(TemplatePart{std::move(name), type, required});
    return *this;
}

bool ControlTemplate::declaresPart(std::string_view name) const noexcept {
    for (const TemplatePart& part : parts_) {
        if (part.name == name) {
            return true;
        }
    }
    return false;
}

TemplateBindingBase::~TemplateBindingBase() = default;

void TemplateRegistry::add(TypeId control, std::string_view key, ControlTemplate value) {
    ++revision_;
    for (Entry& entry : entries_) {
        if (entry.control == control && entry.key == key) {
            entry.value = std::move(value);
            entry.revision = revision_;
            return;
        }
    }
    entries_.push_back(Entry{control, std::string(key), std::move(value), revision_});
}

const TemplateRegistry::Entry* TemplateRegistry::findEntry(TypeId control, std::string_view key) const {
    for (const Entry& entry : entries_) {
        if (entry.control == control && entry.key == key) {
            return &entry;
        }
    }
    return nullptr;
}

const ControlTemplate* TemplateRegistry::find(TypeId control, std::string_view key) const {
    const Entry* entry = findEntry(control, key);
    return entry ? &entry->value : nullptr;
}

bool TemplateRegistry::contains(TypeId control, std::string_view key) const {
    return find(control, key) != nullptr;
}

bool TemplateRegistry::remove(TypeId control, std::string_view key) {
    const auto found = std::find_if(entries_.begin(), entries_.end(), [&](const Entry& entry) {
        return entry.control == control && entry.key == key;
    });
    if (found == entries_.end()) {
        return false;
    }
    entries_.erase(found);
    ++revision_;
    return true;
}

void TemplateRegistry::clear() {
    if (entries_.empty()) {
        return;
    }
    entries_.clear();
    ++revision_;
}

TemplateRegistry& defaultTemplateRegistry() {
    static TemplateRegistry registry;
    return registry;
}

} // namespace jewel
