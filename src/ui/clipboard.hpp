#pragma once

/// @file
/// @brief 控件读写系统剪贴板的入口，以及供测试替换的接缝
///
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。

#include <functional>
#include <string>
#include <string_view>

/// @brief UI 层的内部实现细节
namespace jewel::detail {

/// @brief 读取剪贴板文本
///
/// 没有可替换实现时走平台剪贴板；失败与"没有文本"都返回空串。
/// @return UTF-8 文本。
std::string clipboardText();

/// @brief 用文本覆盖剪贴板
/// @param[in] text 要写入的 UTF-8 文本。
/// @return 写入成功时为 `true`。
bool setClipboardText(std::string_view text);

/// @brief 替换剪贴板实现，供单元测试使用
///
/// 测试不能动用户真正的剪贴板内容，也不该让用例之间互相影响；传空函数恢复系统
/// 剪贴板。只在测试初始化时调用。
/// @param[in] read 读取实现；空表示恢复平台实现。
/// @param[in] write 写入实现；空表示恢复平台实现。
void setClipboardForTesting(std::function<std::string()> read,
                            std::function<bool(std::string_view)> write);

} // namespace jewel::detail
