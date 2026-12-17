# Application：从进程入口到退出

[手册](../README.md) · [声明](../../../include/jewel/ui/application.hpp) · [可运行示例](../../../samples/hello_world/main.cpp)

`jewel::Application` 管理平台、渲染服务、窗口列表与全局外观。应用子类必须能默认构造，不可复制。构造函数只适合初始化普通数据。需要窗口的操作放到 `onStart()`，不要在应用成员初始化器里创建窗口。

## `Application::run<TApp>(argc, argv, options) → int`

三项均可省略。没有传入有效的 `argc` 和 `argv` 时从平台读取参数。显式传入的参数序列应包含程序名。`run` 拥有应用对象，正常情况下直到消息循环退出和清理结束才返回。

| 顺序 | 时机 | 应用可以做什么 |
| --- | --- | --- |
| 1 | `onConfigure(CommandLine& cli, ApplicationOptions& options)` | 注册选项、校验输入、覆盖启动配置。平台和设备尚未初始化 |
| 2 | 参数检查 | 错误返回 2；帮助、版本查询成功返回 0。提前返回不经过 `onStart` 或 `onExit` |
| 3 | 平台与渲染初始化 | 失败记录日志并返回 1，不进入窗口阶段 |
| 4 | `onStart()` | 注册模板、应用主题、创建并显示首个窗口，或主动 `requestExit(code)` |
| 5 | 消息循环 | 处理输入、帧更新与关闭。若 `onStart()` 结束时窗口列表为空，框架记录警告并退出，不等待异步工作创建首窗 |
| 6 | 关闭剩余窗口、停止渲染与平台，再调用 `onExit()` | 清理业务状态；此时不再创建或显示窗口 |

`onConfigure`、`onStart`、`onExit` 抛出的 `std::exception`（包括 `jewel::Error`）会送给 `onUnhandledException(const std::exception&)`，默认按严重错误记录。配置异常直接返回 1；启动异常仍进入清理阶段。需要根据错误码重试或切换资源时，在调用处处理 [Error](../core/Result.md)，不要等生命周期回调退出。

## ApplicationOptions

| 字段 | 默认值 | 作用与限制 |
| --- | --- | --- |
| `appName` | `"JewelUI"` | 用于启动信息、帮助、版本输出和渲染设备描述。窗口标题另由 `WindowOptions::title` 指定 |
| `logLevel` | `LogLevel::Info` | 内置 `--log-level` 只覆盖仍等于默认值的配置 |
| `backend` | `RenderBackend::Vulkan` | 当前公开后端为 Vulkan |
| `enableValidation` | `false` | 请求启用校验层；传 `false` 不会强制关闭构建默认开启的校验 |
| `preferredDevice` | 空串 | 为空时自动选择设备，非空时作为首选设备名称 |
| `designName` | 空串 | 内置 `--design` 可填空值；请求未编入的设计包不会动态安装它 |
| `exitWhenLastWindowClosed` | `true` | 最后一个非从属窗口关闭时退出。关闭自动退出不等于允许无窗启动 |

同一字段的最终决定权在 `onConfigure`。例如直接把 `logLevel` 传成 `Info` 与未设置没有区别；需要强制使用它时在回调里赋值。`options()` 和 `commandLine()` 返回应用持有的只读引用。

## 运行中访问

| 接口 | 返回与使用方式 |
| --- | --- |
| `current()` / `currentOrNull()` | 前者在应用不存在时抛 `LogicError`，后者返回空。二者都不会把调用切到 UI 线程 |
| `windows()` | `std::span<Window* const>` 借用列表，不持有窗口。关闭或打开窗口可能改变列表，不要边遍历原视图边关闭 |
| `activeWindow()` | 活动窗口的借用指针；失去激活时可为空。多窗口异步反馈宜显式指定目标 |
| `theme()` / `setTheme(Theme)` | 读取主题快照或更新现有窗口树的起始主题。`setThemeMode(ThemeMode::System)` 当前记录警告并回退到浅色 |
| `templates()` | 返回模板注册表，参见[模板替换](../customization.md) |
| `snackbarService()` | 返回应用持有的[消息服务](SnackbarService.md)，按目标窗口维护队列 |
| `requestExit(int code = 0)` / `isExitRequested()` | 请求结束并查询是否已请求。多次请求保留首个非零码，例如依次请求 0、7、3，正常清理后返回 7 |

窗口和应用服务应在 UI 线程使用。后台完成时先用 [Dispatcher](../core.md) 投递；在实际执行时重新确认目标还存在且未关闭。
