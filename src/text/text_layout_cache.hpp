#pragma once

// Layout cache diagnostics. The cache itself lives in text_layout.cpp; these are
// the entry points the tests and the profiler use.

#include <cstddef>
#include <cstdint>

namespace jewel::detail {

struct LayoutCacheStats {
    std::uint64_t hits = 0;
    std::uint64_t misses = 0;
    std::size_t entries = 0;
    std::size_t capacity = 0;
};

LayoutCacheStats layoutCacheStats();
/// Drops every cached layout. Layouts already handed out stay valid.
void clearLayoutCache();
/// Caps how many layouts are kept; at least one.
void setLayoutCacheCapacity(std::size_t capacity);

} // namespace jewel::detail
