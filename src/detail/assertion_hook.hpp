#pragma once

/// @file
/// @brief 断言失败处理钩子的内部接口。
///
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。

#include <jewel/core/export.hpp>

namespace jewel::detail {

/// @brief 断言失败时的回调签名。
///
/// @param[in] expression 失败的断言表达式文本。
/// @param[in] file 断言所在的源文件路径。
/// @param[in] line 断言所在的源文件行号。
/// @param[in] function 断言所在的函数名。
using AssertionSink = void (*)(const char* expression, const char* file, int line,
                               const char* function);

/// @brief 替换当前进程的断言处理器。
///
/// 默认处理器记录日志后终止进程；测试用它捕获断言而不中止测试运行。
/// @param[in] sink 新的断言处理器；传 `nullptr` 恢复默认行为。
/// @par 线程安全
/// 应在测试开始前设置；设置后所有线程看到同一个处理器。
JEWEL_API void setAssertionSink(AssertionSink sink) noexcept;

} // namespace jewel::detail
