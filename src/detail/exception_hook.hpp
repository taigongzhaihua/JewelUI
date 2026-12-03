#pragma once

/// @file
/// @brief 未处理异常处理器钩子的内部接口。
///
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。

#include <exception>

#include <jewel/core/export.hpp>

namespace jewel::detail {

/// @brief 未处理异常的回调签名。
/// @param[in] error 捕获到的异常。
using UnhandledExceptionHandler = void (*)(std::exception_ptr error);

/// @brief 替换当前进程的未处理异常处理器。
///
/// 默认处理器以 Error 级别记录日志；测试用它把未处理异常转为断言失败。
/// @param[in] handler 新的处理器；传 `nullptr` 恢复默认行为。
/// @par 线程安全
/// 应在测试开始前设置；设置后所有线程看到同一个处理器。
JEWEL_API void setUnhandledExceptionHandler(UnhandledExceptionHandler handler) noexcept;

} // namespace jewel::detail
