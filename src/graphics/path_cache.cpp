#include "graphics/path_cache.hpp"

#include <algorithm>
#include <mutex>
#include <vector>

namespace jewel::detail {

namespace {

// 缓存容量上限。
//
// 布尔运算一次只为一个控件服务，几十条的容量足以覆盖“同一组图形每帧重算”的
// 场景，又不会让不可变路径长期占住内存。
constexpr std::size_t kCapacity = 64;

struct Entry {
    Path a;
    Path b;
    Path result;
    BooleanOp op = BooleanOp::Union;
};

std::mutex& cacheMutex() noexcept {
    static std::mutex instance;
    return instance;
}

std::vector<Entry>& entries() noexcept {
    static std::vector<Entry> instance;
    return instance;
}

bool matches(const Entry& entry, const Path& a, const Path& b, BooleanOp op) noexcept {
    return entry.op == op && entry.a == a && entry.b == b;
}

} // namespace

std::optional<Path> lookupBoolean(const Path& a, const Path& b, BooleanOp op) {
    const std::lock_guard<std::mutex> lock(cacheMutex());
    std::vector<Entry>& list = entries();
    for (std::size_t index = 0; index < list.size(); ++index) {
        if (!matches(list[index], a, b, op)) {
            continue;
        }
        // 命中即认为最近使用过：移到末尾，容量压力下由头部先被淘汰。
        if (index + 1 != list.size()) {
            Entry hit = std::move(list[index]);
            list.erase(list.begin() + static_cast<std::ptrdiff_t>(index));
            list.push_back(std::move(hit));
            return list.back().result;
        }
        return list[index].result;
    }
    return std::nullopt;
}

void storeBoolean(const Path& a, const Path& b, BooleanOp op, const Path& result) {
    const std::lock_guard<std::mutex> lock(cacheMutex());
    std::vector<Entry>& list = entries();
    if (list.size() >= kCapacity) {
        list.erase(list.begin());
    }
    list.push_back(Entry{a, b, result, op});
}

void clearPathCache() noexcept {
    const std::lock_guard<std::mutex> lock(cacheMutex());
    entries().clear();
}

std::size_t pathCacheSize() noexcept {
    const std::lock_guard<std::mutex> lock(cacheMutex());
    return entries().size();
}

} // namespace jewel::detail
