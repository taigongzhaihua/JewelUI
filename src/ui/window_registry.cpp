#include "ui/internal.hpp"

#include <jewel/ui/window.hpp>

#include <algorithm>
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

} // namespace

void registerWindow(Window& window) {
    registry().push_back(&window);
}

void unregisterWindow(Window& window) {
    std::vector<Window*>& windows = registry();
    windows.erase(std::remove(windows.begin(), windows.end(), &window), windows.end());
    if (activeSlot() == &window) {
        activeSlot() = windows.empty() ? nullptr : windows.back();
    }
}

std::span<Window* const> openWindows() {
    return registry();
}

Window* activeWindow() {
    return activeSlot();
}

void setActiveWindow(Window* window) {
    activeSlot() = window;
}

} // namespace jewel::detail
