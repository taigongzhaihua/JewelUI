#pragma once

// MSVC reports 199711L for __cplusplus unless /Zc:__cplusplus is passed.
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

// JewelUI is linked statically by default, in which case JEWEL_API is empty.
// Shared builds define JEWEL_SHARED for consumers and JEWEL_EXPORTS while
// compiling the library itself.
#if defined(JEWEL_SHARED)
#if defined(JEWEL_EXPORTS)
#if defined(_MSC_VER)
#define JEWEL_API __declspec(dllexport)
#else
#define JEWEL_API __attribute__((visibility("default")))
#endif
#else
#if defined(_MSC_VER)
#define JEWEL_API __declspec(dllimport)
#else
#define JEWEL_API
#endif
#endif
#else
#define JEWEL_API
#endif
