#include "platform/api/system.hpp"

#include <windows.h>

namespace jewel::platform {

CaretPreferences caretPreferences() noexcept {
    CaretPreferences preferences;
    // GetCaretBlinkTime 返回一次"亮 → 灭"的间隔；用户把闪烁速率调成"无"时为 0。
    const UINT blink = ::GetCaretBlinkTime();
    if (blink != 0U && blink != INFINITE) {
        preferences.blinkInterval = std::chrono::milliseconds{blink};
    }
    // SM_CXBORDER 就是经典编辑控件用的插入符宽度，随 DPI 与主题变化。
    const int border = ::GetSystemMetrics(SM_CXBORDER);
    preferences.widthPixels = border > 0 ? static_cast<float>(border) : 1.0f;
    return preferences;
}

} // namespace jewel::platform
