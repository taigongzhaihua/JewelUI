# CommandLine：读取参数并报告使用错误

[Application](Application.md) · [声明](../../../include/jewel/ui/command_line.hpp)

在 `onConfigure` 中使用框架传入的 `jewel::CommandLine&`。选项名包含前导 `--`。`CommandLineOption::valueName` 非空表示取值选项，空表示开关；`help` 是帮助文本。先注册全部选项，再读取参数，避免把取值误当作位置参数。

```cpp
#include <jewel/ui/application.hpp>
#include <jewel/ui/command_line.hpp>

class LaunchOptions final : public jewel::Application {
    std::string title_ = "文档";
    void onConfigure(jewel::CommandLine& cli, jewel::ApplicationOptions& options) override {
        options.appName = "viewer";
        cli.setUsage("[文件]");
        cli.addOption({.name = "--title", .valueName = "text", .help = "窗口标题"});
        cli.addOption({.name = "--quiet", .help = "仅记录错误"});
        if (cli.has("--quiet")) options.logLevel = jewel::LogLevel::Error;
        if (auto title = cli.value("--title")) title_ = std::string(*title);
        if (cli.positionals().size() > 1) cli.fail("只能打开一个文件");
    }
};
```

这是应用子类的配置部分。配合 `viewer --title "项目清单" --quiet list.txt`，标题是“项目清单”，文件是 `list.txt`。该示例没有实现 `onStart()`，实际窗口创建见[完整应用](../guides/editor.md)。

| 调用 | 返回内容 | 常见误用 |
| --- | --- | --- |
| `programName()`、`args()` | 程序名和参数视图 | 需要文件列表时请用 `positionals()`，不要按固定下标跳过选项 |
| `has(option)` | 是否出现该选项 | 不要用 `value()` 判断无值开关 |
| `value(option)` | 首个值的 `optional<string_view>`，没有值时为空 | 先判断再解引用；同名多次出现不是最后一个覆盖 |
| `values(option)` | 全部取值的只读视图 | 若需长期保存，复制字符串，不要只复制 `span` |
| `unknownOptions()` | 未识别的选项 | 自定义选项需 `addOption` 注册，常规启动时框架会最终检查 |
| `fail(message)`、`hasError()`、`errorMessage()` | 记录并查询参数错误 | `fail` 不会让当前 C++ 函数立即返回；后续工作依赖有效输入时应显式 `return` |
| `setUsage(text)`、`helpText()` | 设置用法摘要、生成帮助 | 帮助信息应说明单位、允许值和默认行为 |

配置错误时框架把错误和帮助写到标准错误并返回 2，不需要为输入错误弹出窗口。命令行对象属于应用，不要在其销毁后读取上面取得的任何视图。
