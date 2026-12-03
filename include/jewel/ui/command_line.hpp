#pragma once

/// @file
/// @brief 命令行解析 `CommandLine` 与可注册的选项描述 `CommandLineOption`。

// MSVC 未启用 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <jewel/core/export.hpp>

namespace jewel {

/// @brief 应用在 `onConfigure()` 中注册的 `--help` 条目。
///
/// 非空的 `valueName` 表示该选项需要一个值，否则视为开关。
struct CommandLineOption {
    std::string name; ///< 选项名，带前导 `--`，例如 `"--output"`。
    std::string valueName; ///< 值名，例如 `"path"`；空表示该选项是开关。
    std::string help; ///< `--help` 中显示的说明文字。
};

/// @brief 解析后的命令行。
///
/// 由 `Application` 在 `onConfigure()` 之前构造，再交给应用：应用可以注册自己的
/// 选项并读取取值。
///
/// @par 生命周期
/// 由 `Application` 持有，在应用整个运行期间有效；引用它的视图不得跨帧保存。
/// @par 线程安全
/// 仅限 UI 线程。
class JEWEL_API CommandLine {
public:
    /// @brief 构造空命令行；解析由 `Application` 触发。
    CommandLine();

    /// @brief 销毁命令行及其解析状态。
    ~CommandLine();

    /// @brief 禁止复制：解析结果由 `Application` 独占。
    CommandLine(const CommandLine&) = delete;

    /// @brief 禁止复制赋值：解析结果由 `Application` 独占。
    CommandLine& operator=(const CommandLine&) = delete;

    /// @brief 程序名，即第一个原始参数。
    /// @return 程序名；未解析时为空视图。
    std::string_view programName() const;

    /// @brief 原始参数，包含程序名。
    /// @return 按传入顺序排列的参数视图。
    std::span<const std::string> args() const;

    /// @brief 既不是选项也不是选项值的参数。
    /// @return 位置参数视图。
    std::span<const std::string> positionals() const;

    /// @brief 是否出现过某个选项。
    /// @param[in] option 选项名，带前导 `--`。
    /// @return 该选项出现过时为 `true`。
    bool has(std::string_view option) const;

    /// @brief 读取某个选项的值。
    /// @param[in] option 选项名，带前导 `--`。
    /// @return 第一次给定的值；未出现或没有取值时为空。
    std::optional<std::string_view> value(std::string_view option) const;

    /// @brief 可重复选项的全部取值。
    /// @param[in] option 选项名，带前导 `--`。
    /// @return 按出现顺序排列的取值；未出现时为空视图。
    std::span<const std::string> values(std::string_view option) const;

    /// @brief 注册选项，使其出现在 `--help` 中并不再算作未知选项。
    ///
    /// 需要取值的选项还会占用紧随其后的参数。
    /// @param[in] option 选项描述，按值复制。
    void addOption(CommandLineOption option);

    /// @brief 设置打印在程序名之后的额外用法行。
    /// @param[in] usage 用法文本。
    void setUsage(std::string_view usage);

    /// @brief 报告用法错误。
    ///
    /// `run()` 会连同用法文本打印该错误并以非零码退出；已有错误时保留第一条。
    /// @param[in] message 错误说明。
    void fail(std::string message);

    // --- 框架内部使用 ---------------------------------------------------------

    /// @brief 解析到但从未注册的选项名。
    /// @return 未知选项名视图。
    std::span<const std::string> unknownOptions() const;

    /// @brief 是否记录到用法错误。
    /// @return 存在错误时为 `true`。
    bool hasError() const;

    /// @brief 第一条用法错误。
    /// @return 错误说明；没有错误时为空字符串。
    const std::string& errorMessage() const;

    /// @brief 格式化后的帮助文本。
    /// @return 包含用法、内置选项与应用选项的文本。
    std::string helpText() const;

    /// @brief 把参数拆分为选项与位置参数。
    /// @param[in] arguments 参数列表，第一个元素是程序名。
    void parse(std::vector<std::string> arguments);

    /// @brief 是否请求打印帮助。
    /// @return 出现 `-h` 或 `--help` 时为 `true`。
    bool helpRequested() const;

    /// @brief 是否请求打印版本。
    /// @return 出现 `-v` 或 `--version` 时为 `true`。
    bool versionRequested() const;

    /// @brief 对照已注册选项解析取值，并记录第一条用法错误。
    ///
    /// 未知选项与缺失取值都会记为用法错误。
    void finalize();

private:
    friend class Application;
    class Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace jewel
