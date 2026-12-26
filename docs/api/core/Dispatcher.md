# Dispatcher：在正确的线程执行工作

[核心概览](../core.md) · [声明](../../../include/jewel/core/dispatcher.hpp) · [Task](../../../include/jewel/core/task.hpp)

`jewel::Dispatcher` 属于构造它的线程，不可复制或移动，必须比关联的 UI 对象活得更久。应用中通常取得已有调度器；后台线程调用 `current()` 查询的是后台线程自己，不能借此取得 UI 调度器。

## 选择投递方式

| 调用 | 所属线程调用 | 其他线程调用 | 异常处理 |
| --- | --- | --- | --- |
| `post(fn)` | 仍然排队 | 排队后返回 | 执行时的异常送到未处理异常钩子 |
| `invoke(fn)` | 立即调用 | 阻塞到执行完成，默认等待 5 秒 | 工作异常传播给调用者；超时触发断言处理 |
| `invoke(fn, timeout)` | 立即调用，不使用超时 | 等待指定 `milliseconds` | 超时且断言处理返回时抛 `LogicError` |
| `invokeAsync(fn)` | 立即执行，结果包装为任务 | 队列执行，通过 `Task<R>` 交付结果 | 在 `co_await` 取结果时观察异常 |

同步调用的**超时不是取消**。超时后已经排队的闭包仍可能执行，不能捕获一个随等待函数返回而失效的局部引用。不要在 UI 线程等待一个正在 `invoke` 回 UI 的后台线程。

```cpp
#include <jewel/core/dispatcher.hpp>
#include <jewel/ui/window.hpp>

void postTitle(jewel::Dispatcher& ui, jewel::WeakRef<jewel::Window> target,
               std::string title) {
    ui.post([target, title = std::move(title)] {
        if (auto window = target.lock(); window && !window->isClosed()) {
            window->title(title);
        }
    });
}
```

在 UI 线程预先准备弱引用和调度器引用。后台结束时调用 `postTitle`，无需直接接触窗口。`lock()` 保证对象存活，`isClosed()` 检查原生窗口是否已进入终态，两者不能互相替代。应用退出时先停止生产新工作，再释放调度器。

## 自建宿主与诊断

`tryCurrent()` 返回当前调度器或空，`current()` 在没有调度器时抛 `LogicError`。`threadId()` 标识所属线程，`checkAccess()` 返回是否匹配。`verifyAccess()` 用于调试检查，不是将代码切换到 UI 的操作。

自建宿主在所属线程调用 `runPending(maxCount)`，返回本批实际执行数。它先取出最多 `maxCount` 项再执行，回调中新投递的工作等待下一批。`pendingCount()` 是队列快照而非完成屏障。普通应用由框架驱动，不要在事件回调内反复抽取队列来模拟同步返回。

`Application` 的窗口消息循环在每条消息派发之后自动抽取一批队列（预算 1024 项），并让有脏标记的窗口补出一帧；`post()` 通过 `setWakeHandler()` 注册的唤醒回调投递一条线程消息，阻塞在消息等待上的 UI 线程因此会立即醒来，不必等下一次输入或定时器。剩余工作会在下一轮消息循环继续抽取。自建消息循环的宿主可以注册自己的 `setWakeHandler()`（回调可从任意线程调用，且在同一批工作被抽取前只触发一次），或在每轮循环自行调用 `runPending()`。

`Task<R>` 创建后立即运行到第一次挂起，任务只能等待一次，挂起期间必须存活。若只想提交一个通知，用 `post`，不要丢弃尚未完成的 `invokeAsync` 返回值。
