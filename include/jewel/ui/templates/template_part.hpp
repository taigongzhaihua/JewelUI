#pragma once

/// @file
/// @brief 控件模板部件 `TemplatePart`。

// MSVC 在未传入 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/ui/type_id.hpp>

#include <string>

namespace jewel {

/// @brief 控件模板向控件承诺的一个具名部件（设计 05 §7.3）。
///
/// 模板用 `properties::Part << name` 标记元素；实例化模板时把挂载的控件记录在该
/// 名称下，控件通过 `Control::part<T>()` 取得。声明期望类型使查找类型安全：
/// 部件解析到错误控件类型时返回空，而不是返回错误对象。
struct JEWEL_API TemplatePart {
    /// @brief 部件名，约定为 `PART_*`，例如 `PART_Background`。
    std::string name;
    /// @brief 部件必须是的控件类型。
    TypeId type;
    /// @brief 是否为必需部件。
    ///
    /// 必需部件缺失属于模板错误；可选部件允许缺席，控件必须自行处理。
    bool required = true;
};

/// @brief 内容控件的正文所在部件名（设计 05 §7.5）。
inline constexpr std::string_view kContentPart = "PART_Content";

/// @brief 项宿主的部件名：模板用它接收控件的元素子项（如 `TabControl` 的标签条）。
inline constexpr std::string_view kItemsPart = "PART_Items";

} // namespace jewel
