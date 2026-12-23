# Snackbar：非模态消息条

[窗口操作](../ui/Window.md) · [声明](../../../include/jewel/ui/controls/snackbar.hpp) · [队列服务](../ui/SnackbarService.md)

`jewel::Snackbar` 是 `Control`。直接调用 `Window::showSnackbar` 时它位于内容之上、对话框之下，不阻止用户继续操作底层页面。适合保存完成、操作提示等反馈。必须得到回答时请改用 [Dialog](Dialog.md)。

## 带撤销动作的单条通知

```cpp
#include <jewel/ui/window.hpp>
#include <jewel/ui/controls/snackbar.hpp>
#include <chrono>
#include <functional>

void offerUndo(jewel::Window& owner, std::function<void()> undo) {
    using namespace std::chrono_literals;
    auto bar = jewel::Ref<jewel::Snackbar>(new jewel::Snackbar("已归档"));
    bar->action("撤销").duration(0ms).closeIcon(true)
        .onClosed([undo = std::move(undo)](jewel::SnackbarResult result) {
            if (result == jewel::SnackbarResult::Action && undo) undo();
        });
    owner.showSnackbar(bar);
}
```

`action("撤销")` 只配置可见动作，真正的业务操作写在 `onClosed` 中。这里显式设置永久驻留，以免用户没来得及点击。若有多个独立撤销请求需要排队，使用服务并把动作放入 `SnackbarRequest::onAction`。

## 创建、绑定与结束

`Snackbar()` 创建空消息，`Snackbar(std::string)` 提供正文，`Snackbar(Dispatcher&)` 指定调度器。以下属性支持同名无参读取；链式设置返回 `Snackbar&`。

| 属性 | 键和默认值 | 使用建议 |
| --- | --- | --- |
| `text(std::string)` | `TextProperty`，空 | 保持消息简短，避免把完整错误日志放入提示条 |
| `action(std::string)` | `ActionProperty`，空 | 空串不显示动作。直接展示时添加动作不会自动改为永久保留 |
| `closeIcon(bool)` | `CloseIconProperty`，`false` | 与动作是不同目标；永久驻留时建议提供明确的关闭方式 |
| `duration(milliseconds)` | `DurationProperty`，4000 ms | 0 表示不自动收起；用 `std::chrono` 避免误传时间单位 |
| `dismissOnEscape(bool)` | `true` | 决定收到 Esc 时是否关闭；显示消息条不会自动抢焦点 |

`activeTarget()` 和 `hoveredTarget()` 区分键盘目标和悬停目标，无目标时为 `Snackbar::kNoAction`。仅容器本身拦截指针；聚焦后可用方向键切换目标，Enter 或空格激活。

`close(result)` 或 `window.dismissSnackbar(result)` 默认以 `Dismissed` 收起。`isClosing()` 表示正播放退出过渡，`isClosed()` 表示已经结束。`result()` 返回结束原因，`onClosed` 只回调一次。用户动作对应 `Action`，自动到期对应 `TimedOut`。**直接展示新消息**使旧条以 `Dismissed` 结束；**服务合并或替换**才用 `Replaced`。宿主结束等取消情形按 `Cancelled` 处理。
