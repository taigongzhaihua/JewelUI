#pragma once

#if !defined(WIN32_LEAN_AND_MEAN)
#define WIN32_LEAN_AND_MEAN
#endif
#if !defined(NOMINMAX)
#define NOMINMAX
#endif
#if !defined(_WIN32_WINNT)
#define _WIN32_WINNT 0x0A00
#endif

#include <memory>
#include <optional>
#include <platform/api/platform.hpp>
#include <platform/api/window.hpp>
#include <platform/win32/win32_surface.hpp>
#include <string>
#include <string_view>
#include <windows.h>
#include <windowsx.h>

namespace jewel::platform::win32 {

extern const wchar_t* const kWindowClassName;

std::wstring toUtf16(std::string_view utf8);
std::string toUtf8(std::wstring_view utf16);

float dpiScaleFromDpi(UINT dpi) noexcept;
float windowDpiScale(HWND window) noexcept;
DisplayInfo displayInfoFor(HWND window);

/// Keeps the quit-on-last-window bookkeeping in one place.
void registerWindowInstance();
void unregisterWindowInstance();

/// Translates raw Win32 messages into platform-neutral input events. Pure
/// apart from the modifier keyboard state, so it is unit-testable.
class InputTranslator {
public:
    void setDpiScale(float scale) noexcept { dpiScale_ = scale > 0.0f ? scale : 1.0f; }

    float dpiScale() const noexcept { return dpiScale_; }

    /// `window` may be null in tests; wheel coordinates are only converted when
    /// a window is supplied.
    std::optional<PointerEvent>
    pointerEvent(HWND window, UINT message, WPARAM wParam, LPARAM lParam) const;
    std::optional<KeyEvent> keyEvent(UINT message, WPARAM wParam, LPARAM lParam) const;
    std::optional<TextEvent> textEvent(UINT message, WPARAM wParam);

    static Modifier modifierState() noexcept;

private:
    float dpiScale_ = 1.0f;
    std::optional<wchar_t> pendingHighSurrogate_;
};

KeyCode keyCodeFromVirtualKey(UINT virtualKey) noexcept;

class Win32Window final : public IWindow {
public:
    Win32Window(HWND handle, float dpiScale, Size minSize) noexcept;
    ~Win32Window() override;

    static LRESULT CALLBACK windowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam);

    NativeHandle nativeHandle() const override;
    void show() override;
    void hide() override;
    void close() override;
    bool isClosed() const override;
    void setTitle(std::string_view title) override;
    void setSize(Size size) override;
    void setAlwaysOnTop(bool topmost) override;
    Size size() const override;
    Size clientSize() const override;
    float dpiScale() const override;
    DisplayInfo display() const override;
    void setInputSink(IInputSink* sink) override;
    NativeHandle createSurface(NativeHandle instance) override;
    void destroySurface(NativeHandle surface) override;

private:
    std::optional<LRESULT> handleMessage(UINT message, WPARAM wParam, LPARAM lParam);
    void applyDpiChange(UINT dpi, const RECT& suggested);
    void notifyResize();

    HWND handle_ = nullptr;
    float dpiScale_ = 1.0f;
    Size minSize_{};
    bool closed_ = false;
    IInputSink* sink_ = nullptr;
    InputTranslator input_;
    /// True between the first move and WM_MOUSELEAVE; drives hover tracking.
    bool trackingMouse_ = false;
    /// Last pointer position in DIP, reported by the synthetic Leave event.
    Point lastPointer_{};
    /// Instance the current surface was created with; opaque to the platform.
    void* surfaceInstance_ = nullptr;
};

class Win32Platform final : public IPlatform {
public:
    Win32Platform() = default;
    ~Win32Platform() override;

    jewel::Result<void> initialize(const PlatformInit& init) override;
    void shutdown() override;
    std::unique_ptr<IWindow> createWindow(const WindowDesc& desc) override;
    void runMessageLoop() override;
    void quit(int exitCode) override;

private:
    bool initialized_ = false;
    bool comInitialized_ = false;
    DWORD uiThreadId_ = 0;
};

} // namespace jewel::platform::win32
