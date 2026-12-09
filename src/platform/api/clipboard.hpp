#pragma once

/// @file
/// @brief 平台剪贴板契约：纯文本的读写
///
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。

// 剪贴板是进程级共享状态，因此不挂在窗口上：谁都能读写，也都要按"别人随时会改"
// 对待。当前只做纯文本；图片与自定义格式等富内容随各自里程碑加入（设计 06 §4.4）。

#include <string>
#include <string_view>

/// @brief 平台抽象层：系统剪贴板
namespace jewel::platform {

/// @brief 读取剪贴板里的文本
///
/// 剪贴板被别的进程占用时按短间隔重试几次；读不到文本（空剪贴板、只有图片、
/// 对方拒绝渲染）一律返回空串，调用方因此不需要区分错误种类。
/// @return UTF-8 文本；没有文本时为空。
std::string readClipboardText();

/// @brief 判断剪贴板里是否有可读文本
///
/// 比先读再判空便宜，也只做一次占用检查；`readClipboardText()` 仍可能返回空串
/// （内容在两次调用之间变了）。
/// @return 有文本格式时为 `true`。
bool hasClipboardText();

/// @brief 用文本覆盖剪贴板内容
///
/// 会先清空剪贴板；空文本仍然写入一个空串，使"粘贴"得到空结果而不是旧内容。
/// @param[in] utf8 要写入的 UTF-8 文本。
/// @return 写入成功时为 `true`；剪贴板被占用时为 `false`。
bool writeClipboardText(std::string_view utf8);

} // namespace jewel::platform
