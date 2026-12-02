#pragma once

// Payloads behind LayoutSnapshot and LayoutResult, plus the access class the
// public headers friend-declare.

#include <jewel/ui/layout.hpp>

#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

namespace jewel::detail {

struct LayoutSnapshotData {
    std::vector<LayoutNode> nodes;
    Size availableSize;
    float dpiScale = 1.0f;
    std::uint64_t themeVersion = 0;
};

struct LayoutResultData {
    std::vector<LayoutNodeResult> nodes;
    Size size;
    std::shared_ptr<const LayoutSnapshotData> snapshot;
};

class LayoutAccess {
public:
    static const LayoutSnapshotData* get(const LayoutSnapshot& snapshot) noexcept {
        return snapshot.data_.get();
    }

    static const LayoutResultData* get(const LayoutResult& result) noexcept {
        return result.data_.get();
    }

    static LayoutSnapshot adopt(std::shared_ptr<const LayoutSnapshotData> data) {
        LayoutSnapshot snapshot;
        snapshot.data_ = std::move(data);
        return snapshot;
    }

    static LayoutResult adopt(std::shared_ptr<const LayoutResultData> data) {
        LayoutResult result;
        result.data_ = std::move(data);
        return result;
    }
};

} // namespace jewel::detail
