#pragma once

// MSVC reports 199711L for __cplusplus unless /Zc:__cplusplus is passed.
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <string>

#include <jewel/ui/element.hpp>

namespace jewel {

/// Window configuration. Only the fields M0 can honour are present; mode,
/// backdrop, brushes and owner arrive with the platform features in S0.7+.
struct WindowOptions {
    std::string title = "JewelUI";
    float width = 960.0f;   // client area, device-independent pixels
    float height = 640.0f;  // client area, device-independent pixels
    float minWidth = 320.0f;
    float minHeight = 240.0f;
    bool resizable = true;
    bool centered = true;
    Element content;
};

} // namespace jewel
