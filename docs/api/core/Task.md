# Task\<T\>：一次等待与协程帧的寿命

[公开声明](../../../include/jewel/core/task.hpp) · [单元测试](../../../tests/unit/core/task_tests.cpp) · [调度器](Scheduler.md)

返回 `jewel::Task<T>` 的协程在调用线程**立即开始**运行。它可能在函数返回之前就已算出结果，也可能在某个 `co_await` 处挂起。写成协程不会自动把 CPU 密集工作移出 UI 线程，切换工作线程要显式使用 `Scheduler::run` 等接口。

## 同步完成也是合法路径

```cpp
#include <jewel/core/task.hpp>
#include <cassert>
#include <stdexcept>

jewel::Task<int> readUnits(int units) {
    if (units < 0) throw std::invalid_argument("units");
    co_return units;
}

jewel::Task<void> updateTotal(int& total) {
    total = co_await readUnits(3);
    try {
        total += co_await readUnits(-1);
    } catch (const std::invalid_argument&) {
        total = -1;
    }
}

void checkTask() {
    int total = 0;
    auto task = updateTotal(total);
    assert(task.done() && total == -1);
    task.await_resume();
}
```

这里两个子任务都不挂起，因此外层调用返回时已经结束。`await_resume()` 仅用于这个已知同步完成的测试，检查外层有没有未观察的异常；它**不会等待**任务结束。正常业务代码使用 `co_await`。示例里的 `int&` 如果改成跨帧异步处理，必须保证被引用对象一直存在。

## 接口与所有权

| 接口 | 含义 | 误用后果 |
| --- | --- | --- |
| 移动构造、移动赋值 | 转移协程帧；任务不可复制 | 赋值会先销毁目标原有帧，不可覆盖仍在等待外部恢复的任务 |
| `done()` | 已完成或已移出均为真 | 不代表成功，也不表示移出的任务可读取 |
| `await_ready()` | 查询是否无需挂起 | 不负责运行消息循环 |
| `await_suspend(awaiting)` | 登记等待者，返回是否需要挂起 | 只有一个等待者位置，不要让多个协程等待同一任务 |
| `await_resume()` | 移出 `T` 或重新抛出协程异常 | 结果只能消费一次；`Task<void>` 没有值，但仍可能抛异常 |
| 析构 | 销毁协程帧和帧中的局部对象 | 不会撤回已排队的工作或解除外部等待 |

## 在窗口中使用

1. 需要结果时，在上层协程中直接 `co_await child->showDialogAsync(owner)`，并保证上层任务也有所有者。不要在返回 `void` 的点击处理器中调用异步函数后丢弃结果。
2. 需要跨越挂起点的普通参数优先按值传递。成员函数的 `this`、引用参数以及捕获式协程 lambda 的闭包都不会自动延长被引用对象的寿命。
3. 任务在完成线程唤醒等待者；如果已经完成，则可能在调用线程继续。让 UI 更新代码本身运行在 `ui.invokeAsync(...)` 或 `ui.post(...)` 传入的函数里，不依赖后续语句恰好在 UI 线程执行。
4. 取消时请求停止并等任务完成，不能通过 `reset` 或覆盖任务来取消。只需后台处理、不返回结果时，考虑 [post 的完整示例](../guides/background-summary.md)。
