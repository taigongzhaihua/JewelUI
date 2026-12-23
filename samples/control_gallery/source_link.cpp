#include "source_link.hpp"

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shellapi.h>
#endif

namespace gallery {

bool copyExampleCode(const std::string& code) {
#if defined(_WIN32)
    const int length = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, code.c_str(), -1, nullptr, 0);
    if (length <= 1) {
        return false;
    }
    const auto memory = GlobalAlloc(GMEM_MOVEABLE, sizeof(wchar_t) * static_cast<std::size_t>(length));
    if (!memory) {
        return false;
    }
    auto* text = static_cast<wchar_t*>(GlobalLock(memory));
    if (!text) {
        GlobalFree(memory);
        return false;
    }
    const int written = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, code.c_str(), -1, text, length);
    GlobalUnlock(memory);
    const HWND owner = GetActiveWindow();
    if (written != length || !owner || !OpenClipboard(owner)) {
        GlobalFree(memory);
        return false;
    }
    const bool copied = EmptyClipboard() && SetClipboardData(CF_UNICODETEXT, memory);
    CloseClipboard();
    if (!copied) {
        GlobalFree(memory);
    }
    return copied;
#else
    (void)code;
    return false;
#endif
}

void openExternalUrl(const std::string& url) {
#if defined(_WIN32)
    if (url.empty()) {
        return;
    }
    const int length = MultiByteToWideChar(CP_UTF8, 0, url.c_str(), -1, nullptr, 0);
    if (length <= 1) {
        return;
    }
    std::wstring wide(static_cast<std::size_t>(length), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, url.c_str(), -1, wide.data(), length);
    wide.resize(static_cast<std::size_t>(length - 1));
    ShellExecuteW(nullptr, L"open", wide.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
#else
    (void)url;
#endif
}

} // namespace gallery
