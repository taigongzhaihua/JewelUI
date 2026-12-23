# 应用、窗口与浮层

[使用手册](README.md) · [Application](../../include/jewel/ui/application.hpp) · [Window](../../include/jewel/ui/window.hpp) · [WindowOptions](../../include/jewel/ui/window_options.hpp)

## 应用入口与退出

`Application::run<App>(argc, argv, options)` 创建应用并返回进程退出码。覆盖 `onConfigure(CommandLine&, ApplicationOptions&)` 声明参数和调整启动选项，`onStart()` 创建窗口，`onExit()` 处理退出清理。需要把 [CommandLine](../../include/jewel/ui/command_line.hpp) 的 `value()` 保存到应用以外时，先检查可选值，再复制字符串视图。

应用运行中用 `Application::current()`；不确定应用是否存在时用 `currentOrNull()`。`windows()` 是窗口列表视图，`activeWindow()` 可能为空。不要跨窗口增删保存视图。默认关闭最后一个窗口即退出；设置 `exitWhenLastWindowClosed = false` 的常驻程序应安排 `requestExit(code)`。

## 窗口生命周期

| 阶段 | 调用与结果 | 容易误用的地方 |
| --- | --- | --- |
| 构造 | `Window(options)` 仅记录配置，默认客户区 960 × 640 DIP，最小 320 × 240 DIP | 在 UI 线程且调度器可用后构造；自建循环可传 `Dispatcher&` |
| 设置内容 | `content(Element)` 挂载声明，`content(Ref<Widget>)` 使用现成实例 | 窗口是单内容根；多控件先用面板组合 |
| 预布局 | `prepare()` 创建资源并布局，不上屏；重复准备无操作 | `sizeToContent` 打开时可先量后定位；给长文本设置 `maxWidth`，0 表示放宽至工作区 |
| 显示 | `show()` 可直接调用，无需先准备；返回 `Window&` | 准备或显示时平台或渲染器创建失败会抛 `jewel::Error` |
| 隐藏 | `hide()` 保留原生和 GPU 资源，可再次 `show()` | `isVisible()` 查原生窗口，`visibility()` 控制控件层，隐藏不等于关闭 |
| 关闭 | `close(result)` 进入关闭状态；消息派发期间会延后释放原生资源 | 即使 `Ref` 仍有效也不能重新显示，应创建新窗口 |

`options()` 用来查配置。运行时用 `title()`、`width()`、`height()` 读当前值，`resize(w, h)` 改客户区尺寸。需要观察或绑定时用 `Window::TitleProperty`、`Window::ClientSizeProperty`。`layoutPending()` 为真表示还有布局待完成，不应把上一帧的子节点位置当作新布局结果。

### 坐标与系统外观

- `position(Point)` 定位客户区左上角，使用**屏幕 DIP**，位置会夹进目标显示器工作区。`workArea()` 也使用屏幕 DIP，没有原生窗口时返回空矩形。不要再乘 DPI 比例。
- [Popup](../../include/jewel/ui/popup.hpp) 的 `showAt(Rect)` 接受**所属窗口客户区 DIP**，不是屏幕坐标。已有锚点控件时用 `showAt(widget)`，控件须与浮层同窗。
- 用 [WindowMode](../../include/jewel/ui/window_mode.hpp) 选择装饰方式。无边框标题区在指针按下后调用 `drag()`，不必自己计算位移。
- 先检查 `capabilities()` 再开放 `setCornerPreference`、`setBackdrop`、`setBorderColor` 或 `setDarkTitleBar`。系统不支持的外观请求会被忽略。

## 选择交互层

| 场景 | 入口 | 输入与结束 |
| --- | --- | --- |
| 轻量说明 | `Popup(owner)` + `content` + `showAt` | 默认在锚点下方，间距 4 DIP；被动提示可 `ignoresPointer()`；`hide()` 保留窗口 |
| 控件菜单 | `showFlyout(host)`、`showContextMenu(host)` | 先给控件配置对应内容；`hideFlyout()` 收起，子菜单可用 `isSubmenuOpen()` 查询 |
| 窗内确认 | `presentDialog(Ref<Dialog>)` | 遮罩阻止操作底层内容，焦点在动作间循环；关闭后恢复原焦点 |
| 独立模态窗口 | 在子窗口调用 `showDialogAsync(owner)` | 仅禁止所有者输入，不阻塞 UI 循环；等待 `DialogOutcome` |
| 操作反馈 | `showSnackbar(Ref<Snackbar>)` | 不抢焦点，仅消息容器拦截指针，位于对话框下方 |

### 两种对话框不要混用

窗内 [Dialog](../../include/jewel/ui/controls/dialog.hpp) 用 `closeDialog(result)` 或对话框自己的 `close()` 结束。默认结果是 `None`，取消可用 `Cancel`；重复关闭无操作。再次 `presentDialog` 会使旧对话框以 `None` 结束。`currentDialog()` 返回借用指针，未打开时为空。

独立窗口通过自身 `close(DialogResult::OK)` 等返回结果，而不是调用所有者的 `closeDialog()`：

```cpp
#include <jewel/ui/window.hpp>

jewel::Task<bool> ask(jewel::Ref<jewel::Window> owner,
                      jewel::Ref<jewel::Window> child) {
    const auto outcome = co_await child->showDialogAsync(owner.get());
    co_return outcome.result == jewel::DialogResult::OK;
}
```

调用方需先配置子窗口内容和确认动作，并 `co_await ask(...)` 或保存任务直到结束。按值传入的两个强引用在挂起期间保持窗口对象存活。未指定所有者时使用活动窗口；没有活动窗口则不禁用其他窗口。按 Esc、用户关闭或所有者关闭按 `Cancel` 处理。已关闭或正在模态显示的子窗口不能重复打开。`DialogOutcome::data` 是业务约定的 `std::any`，读取前需确认类型。

### 消息条

应用级通知优先用 [SnackbarService](ui/SnackbarService.md)，可排队、合并和指定驻留时间。以下直接使用 [Snackbar](controls/Snackbar.md)，适合只显示最近一条消息的窗口。

```cpp
#include <jewel/ui/window.hpp>
#include <jewel/ui/controls/snackbar.hpp>
#include <chrono>

void notifySaved(jewel::Window& window) {
    auto bar = jewel::Ref<jewel::Snackbar>(new jewel::Snackbar("已保存"));
    bar->duration(std::chrono::seconds(4)).closeIcon(true);
    window.showSnackbar(bar);
}
```

[Snackbar](../../include/jewel/ui/controls/snackbar.hpp) 的 `duration(0ms)` 表示不自动收起。直接显示新消息会替换旧消息；需要处理动作或超时时用 `onClosed` 区分 [SnackbarResult](../../include/jewel/ui/controls/snackbar_result.hpp)。`dismissSnackbar()` 开始收起后，`isSnackbarOpen()` 已为假，但 `currentSnackbar()` 在过渡结束前仍可能非空。该指针不转移所有权。
