#pragma once

/// @file
/// @brief 图形模块下的几何类型转发入口。

// 几何值类型定义在基础模块 `jewel/core/geometry.hpp`，平台层与 UI 层因此无需依赖
// 图形模块即可共享；本头文件保留同名类型在图形模块下的引用入口。

#include <jewel/core/geometry.hpp>
