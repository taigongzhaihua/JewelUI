#include "ui/internal.hpp"

#include <jewel/ui/window.hpp>

#include <algorithm>
#include <cstddef>
#include <vector>

namespace jewel::detail {

namespace {

std::vector<Window*>& registry() {
    static std::vector<Window*> windows;
    return windows;
}

Window*& activeSlot() {
    static Window* active = nullptr;
    return active;
}

bool isOwned(const Window& window) {
    return window.options().owner != nullptr;
}

} // namespace

void registerWindow(Window& window) {
    registry().push_back(&window);
}

void unregisterWindow(Window& window) {
    std::vector<Window*>& windows = registry();
    windows.erase(std::remove(windows.begin(), windows.end(), &window), windows.end());
    if (activeSlot() == &window) {
        // 回退到最后一个独立窗口：浮层不该因为"最后注册"就成为活动窗口。
        activeSlot() = nullptr;
        for (auto it = windows.rbegin(); it != windows.rend(); ++it) {
            if (*it != nullptr && !isOwned(**it)) {
                activeSlot() = *it;
                break;
            }
        }
    }
}

std::span<Window* const> openWindows() {
    return registry();
}

std::size_t primaryWindowCount() {
    return static_cast<std::size_t>(
        std::count_if(registry().begin(), registry().end(), [](Window* window) {
            return window != nullptr && !isOwned(*window);
        }));
}

void closeOwnedWindows(Window& owner) {
    // 先收集再关闭：浮层的 `close()` 会改注册表，边遍历边改会踩到迭代器。
    std::vector<Window*> owned;
    for (Window* window : registry()) {
        if (window != nullptr && window->options().owner == &owner) {
            owned.push_back(window);
        }
    }
    for (Window* window : owned) {
        window->close();
    }
}

Window* activeWindow() {
    return activeSlot();
}

void setActiveWindow(Window* window) {
    activeSlot() = window;
}

} // namespace jewel::detail
