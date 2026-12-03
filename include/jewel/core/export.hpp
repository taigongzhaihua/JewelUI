#pragma once

/// @file
/// @brief 导出宏 `JEWEL_API` 与 C++ 语言标准校验。

// MSVC 在未开启 `/Zc:__cplusplus` 时把 `__cplusplus` 报告为 199711L，
// 因此优先用 `_MSVC_LANG` 判断语言标准。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

// 默认按静态库链接，此时 `JEWEL_API` 展开为空；共享库构建由使用方定义
// `JEWEL_SHARED`，编译库本身时再定义 `JEWEL_EXPORTS` 以切换导出方向。
#if defined(JEWEL_SHARED)
#if defined(JEWEL_EXPORTS)
#if defined(_MSC_VER)
/// @brief 共享库构建中导出符号，MSVC 专用。
#define JEWEL_API __declspec(dllexport)
#else
/// @brief 共享库构建中导出符号，使用编译器可见性属性。
#define JEWEL_API __attribute__((visibility("default")))
#endif
#else
#if defined(_MSC_VER)
/// @brief 共享库构建中导入符号，MSVC 专用。
#define JEWEL_API __declspec(dllimport)
#else
/// @brief 共享库构建中导入符号，其他平台无需标注。
#define JEWEL_API
#endif
#endif
#else
/// @brief 静态链接构建中展开为空。
#define JEWEL_API
#endif
