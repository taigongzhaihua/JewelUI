#pragma once

// The payload behind Element. The public header only forward declares these types,
// so internal code (widgets, the reconciler) includes this file to build elements
// without exposing control internals in the public API.

#include <jewel/ui/element.hpp>

#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace jewel::detail {

/// Opaque hook for control specific property snapshots. Controls derive from it
/// (M3-S3.5); the public headers only see the forward declaration.
struct ElementPayload {
    virtual ~ElementPayload() = default;
};

struct ElementData {
    TypeId type;
    std::string key;
    std::uint64_t version = 0;
    std::vector<Element> children;
    std::shared_ptr<const ElementPayload> payload;
    /// Attached layout properties, in declaration order (design 05 §5.2).
    std::vector<std::pair<TypeId, AttachedValue>> attachments;
};

class ElementAccess {
public:
    static const ElementData* get(const Element& element) noexcept { return element.data_.get(); }

    /// Declarative property snapshot of `element`, or null when it carries none.
    static std::shared_ptr<const ElementPayload> payload(const Element& element) noexcept {
        return element.data_ != nullptr ? element.data_->payload : nullptr;
    }

    static std::span<const std::pair<TypeId, AttachedValue>>
    attachments(const Element& element) noexcept {
        if (element.data_ == nullptr) {
            return {};
        }
        return element.data_->attachments;
    }

    static Element adopt(std::shared_ptr<const ElementData> data) {
        Element element;
        element.data_ = std::move(data);
        return element;
    }

    static Element make(TypeId type,
                        std::string key,
                        std::uint64_t version,
                        std::vector<Element> children,
                        std::shared_ptr<const ElementPayload> payload) {
        auto data = std::make_shared<ElementData>();
        data->type = type;
        data->key = std::move(key);
        data->version = version;
        data->children = std::move(children);
        data->payload = std::move(payload);
        return adopt(std::move(data));
    }
};

} // namespace jewel::detail
