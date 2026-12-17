# 日志、契约检查与版本信息

[日志声明](../../../include/jewel/core/log.hpp) · [版本声明](../../../include/jewel/core/version.hpp) · [应用启动](../ui/Application.md)

## 记录可诊断的失败

`log(LogLevel level, std::string_view message)` 按进程级最低等级过滤，并输出到 Windows 调试器与标准错误。`logLevel()` 读取阈值，`setLogLevel(level)` 修改阈值，默认 `Info`。三者都可跨线程调用。库组件不宜临时更改全局阈值，否则其他线程也会受到影响。

| 从低到高 | 建议记录 |
| --- | --- |
| `Trace`、`Debug` | 高频路径跟踪、缓存命中、控件布局诊断 |
| `Info` | 启动和关闭、加载完成、版本信息 |
| `Warning` | 可恢复的异常，例如设计包选项不可用 |
| `Error` | 某次操作失败，需要调用方处理或用户重试 |
| `Critical` | 无法继续的严重问题。仅记录该等级并不自动退出进程 |

`toString(LogLevel)` 返回小写名称，例如 `"warning"`。需要按错误类型恢复时，仍然返回 [Result](Result.md) 或按接口契约抛出异常；日志不是错误返回值。

```cpp
#include <jewel/core/log.hpp>
#include <jewel/core/version.hpp>
#include <cassert>
#include <string>

void checkDiagnostics() {
    static_assert(jewel::Version{1, 10, 0} > jewel::Version{1, 2, 9});
    assert(jewel::toString(jewel::LogLevel::Error) == "error");
    jewel::log(jewel::LogLevel::Info,
               "JewelUI " + std::string(jewel::versionString()));
}
```

## 编译期和运行期版本

- `Version{major, minor, patch}` 逐分量比较；`Version{}` 与 `kVersion` 使用编译时头文件版本。不要按版本字符串的字典序判断新旧。
- 预处理器条件可用 `JEWEL_VERSION_NUMBER`，编码是 `major * 10000 + minor * 100 + patch`。各部分也可分别读 `JEWEL_VERSION_MAJOR`、`JEWEL_VERSION_MINOR`、`JEWEL_VERSION_PATCH`。
- `JEWEL_VERSION_STRING` 来自头文件；`versionString()` 由链接库提供，返回静态存储的 `string_view`。构建产物疑似过期时可同时记录两者，版本号相同仍不能证明来自同一次构建。

## `JEWEL_ASSERT` 和 `JEWEL_VERIFY`

调试构建中两者都检查条件，失败默认记录严重错误并终止。定义 `NDEBUG` 后，`JEWEL_ASSERT(expr)` **不计算表达式**，`JEWEL_VERIFY(expr)` 仍求值但不检查结果。不要把必须执行的初始化放进断言；对于文件不存在、解析失败等可预期错误，即使发布构建也必须显式判断并处理。
