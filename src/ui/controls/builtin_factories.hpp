#pragma once

/// @file
/// @brief 内置控件工厂的内部接口。
///
/// 每个 `WidgetFactoryRegistry` 都认识内置控件类型，因此声明式树无需应用逐个
/// 注册容器；同一类型上用户注册的工厂仍然优先于内置工厂。
///
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。

#include <jewel/ui/element.hpp>

#include <string_view>

#include "ui/widget_factory.hpp"

/// @brief 内置控件工厂的内部实现细节
namespace jewel::detail {

/// @brief 内置控件的工厂
/// @param[in] type 元素类型标识。
/// @return 工厂；`type` 不是内置类型时为空。
WidgetFactoryRegistry::Factory builtinFactory(TypeId type);

/// @brief 内置控件的诊断名称
/// @param[in] type 元素类型标识。
/// @return 名称；`type` 不是内置类型时为空。
std::string_view builtinName(TypeId type) noexcept;

} // namespace jewel::detail
