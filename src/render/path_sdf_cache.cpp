#include "render/path_sdf.hpp"

#include <algorithm>
#include <mutex>
#include <vector>

namespace jewel::render {

namespace {

// 缓存容量：一屏最多几十条路径，再多就让最久未用的重新烘焙。
constexpr std::size_t kCapacity = 32;

struct Entry {
    Path path;
    float texelDip = 0.0f;
    float range = 0.0f;
    std::shared_ptr<const PathSdf> sdf;
};

std::mutex& cacheMutex() noexcept {
    static std::mutex instance;
    return instance;
}

std::vector<Entry>& entries() noexcept {
    static std::vector<Entry> instance;
    return instance;
}

} // namespace

std::shared_ptr<const PathSdf> pathSdfFor(const Path& path, float texelDip, float range) {
    {
        const std::lock_guard<std::mutex> lock(cacheMutex());
        std::vector<Entry>& list = entries();
        for (std::size_t index = 0; index < list.size(); ++index) {
            const Entry& entry = list[index];
            if (entry.texelDip != texelDip || entry.range != range || entry.path != path) {
                continue;
            }
            std::shared_ptr<const PathSdf> hit = entry.sdf;
            if (index + 1 != list.size()) {
                // 命中即视为最近使用：移到末尾，容量压力下由头部先被淘汰。
                Entry moved = list[index];
                list.erase(list.begin() + static_cast<std::ptrdiff_t>(index));
                list.push_back(std::move(moved));
            }
            return hit;
        }
    }

    // 烘焙可能耗时，放在锁外进行；两个线程同时烘焙同一条路径只会多算一次。
    std::shared_ptr<const PathSdf> baked = bakePathSdf(path, texelDip, range);
    if (baked == nullptr) {
        return nullptr;
    }
    const std::lock_guard<std::mutex> lock(cacheMutex());
    std::vector<Entry>& list = entries();
    if (list.size() >= kCapacity) {
        list.erase(list.begin());
    }
    list.push_back(Entry{path, texelDip, range, baked});
    return baked;
}

void clearPathSdfCache() noexcept {
    const std::lock_guard<std::mutex> lock(cacheMutex());
    entries().clear();
}

std::size_t pathSdfCacheSize() noexcept {
    const std::lock_guard<std::mutex> lock(cacheMutex());
    return entries().size();
}

} // namespace jewel::render
