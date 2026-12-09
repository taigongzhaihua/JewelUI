// 基于 Win32 剪贴板的纯文本读写。
//
// 剪贴板是全进程（甚至跨进程）共享的资源：同一时刻只有一个进程能持有它，其它
// 进程可能刚打开就又被别人抢走。因此每次访问都要先 `OpenClipboard`，失败就按短
// 间隔重试几次再放弃——调用发生在按键处理里，不能长时间阻塞 UI 线程。

#include "win32_internal.hpp"

#include <platform/api/clipboard.hpp>

#include <chrono>
#include <cstring>
#include <string>
#include <thread>

namespace jewel::platform {

namespace {

// 打开剪贴板失败时的尝试次数与间隔：别的进程通常只占用几十毫秒。
constexpr int kOpenAttempts = 5;
constexpr auto kOpenRetryDelay = std::chrono::milliseconds(8);

// 剪贴板的所有者；构造时打开，析构时关闭，任何提前返回都不会漏掉 `CloseClipboard`。
class ClipboardScope {
public:
    ClipboardScope() {
        for (int attempt = 0; attempt < kOpenAttempts; ++attempt) {
            if (::OpenClipboard(nullptr) != FALSE) {
                opened_ = true;
                return;
            }
            std::this_thread::sleep_for(kOpenRetryDelay);
        }
    }

    ClipboardScope(const ClipboardScope&) = delete;
    ClipboardScope& operator=(const ClipboardScope&) = delete;

    ~ClipboardScope() {
        if (opened_) {
            ::CloseClipboard();
        }
    }

    bool opened() const noexcept { return opened_; }

private:
    bool opened_ = false;
};

// 读取 CF_UNICODETEXT；`GlobalLock` 拿到的内容长度未知，只能按 NUL 结尾处理。
std::string readUnicodeText() {
    HANDLE handle = ::GetClipboardData(CF_UNICODETEXT);
    if (handle == nullptr) {
        return {};
    }
    const auto* text = static_cast<const wchar_t*>(::GlobalLock(handle));
    if (text == nullptr) {
        return {};
    }
    const std::string utf8 = win32::toUtf8(text);
    ::GlobalUnlock(handle);
    return utf8;
}

// 老程序只提供 CF_TEXT：按系统 ANSI 代码页解码后再转 UTF-8。
std::string readAnsiText() {
    HANDLE handle = ::GetClipboardData(CF_TEXT);
    if (handle == nullptr) {
        return {};
    }
    const auto* text = static_cast<const char*>(::GlobalLock(handle));
    if (text == nullptr) {
        return {};
    }
    std::wstring wide;
    const int length = ::MultiByteToWideChar(CP_ACP, 0, text, -1, nullptr, 0);
    if (length > 1) {
        // 含结尾 NUL 一起换算，随后再把它去掉：这样不会因为差一个字符而越界写。
        wide.resize(static_cast<std::size_t>(length));
        ::MultiByteToWideChar(CP_ACP, 0, text, -1, wide.data(), length);
        wide.resize(static_cast<std::size_t>(length) - 1u);
    }
    ::GlobalUnlock(handle);
    return win32::toUtf8(wide);
}

} // namespace

bool hasClipboardText() {
    ClipboardScope scope;
    if (!scope.opened()) {
        return false;
    }
    return ::IsClipboardFormatAvailable(CF_UNICODETEXT) != FALSE ||
           ::IsClipboardFormatAvailable(CF_TEXT) != FALSE;
}

std::string readClipboardText() {
    ClipboardScope scope;
    if (!scope.opened()) {
        return {};
    }
    std::string text = readUnicodeText();
    if (text.empty()) {
        text = readAnsiText();
    }
    return text;
}

bool writeClipboardText(std::string_view utf8) {
    ClipboardScope scope;
    if (!scope.opened()) {
        return false;
    }
    if (::EmptyClipboard() == FALSE) {
        return false;
    }
    const std::wstring wide = win32::toUtf16(utf8);
    // `GlobalAlloc` 的字节数包含结尾的 NUL；资源管理器等消费方按 NUL 结尾读取。
    const std::size_t bytes = (wide.size() + 1) * sizeof(wchar_t);
    HGLOBAL buffer = ::GlobalAlloc(GMEM_MOVEABLE, bytes);
    if (buffer == nullptr) {
        return false;
    }
    if (void* target = ::GlobalLock(buffer); target != nullptr) {
        std::memcpy(target, wide.c_str(), bytes);
        ::GlobalUnlock(buffer);
    } else {
        ::GlobalFree(buffer);
        return false;
    }
    // `SetClipboardData` 成功时所有权归系统，失败时必须自己释放。
    if (::SetClipboardData(CF_UNICODETEXT, buffer) == nullptr) {
        ::GlobalFree(buffer);
        return false;
    }
    return true;
}

} // namespace jewel::platform
