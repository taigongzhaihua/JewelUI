# Scheduler：工作通道、取消与停机

[公开声明](../../../include/jewel/core/scheduler.hpp) · [Task](Task.md) · [Dispatcher](Dispatcher.md)

`jewel::Scheduler::instance()` 返回进程级线程池。它与拥有 UI 队列的 `Dispatcher`、逐帧推进动画的 `anim::AnimationScheduler` 职责不同。需要更新控件时先计算普通数据，再把操作投递到 UI。

## 选通道，选提交方式

| 通道 | 用途 | 不宜放入 |
| --- | --- | --- |
| `Lane::Compute` | 排序、统计、转换等 CPU 工作 | 长时间等待文件或网络 |
| `Lane::IO` | 文件、网络等等待较多的操作 | 直接绘制控件 |
| `Lane::Background` | 可稍后完成的低优先级工作 | 必须在下一帧之前完成的界面更新 |

`workerCount(lane)` 查询线程数，不是空闲线程数。多个工作可能并行，不能靠提交顺序保证执行或完成顺序。存在依赖时，在第一项完成后再启动第二项。

| 契约 | `run(lane, fn, token = {})` | `post(lane, fn[, token])` |
| --- | --- | --- |
| 工作函数 | `R(std::stop_token)`，`R` 可以是 `void` | `void()` |
| 返回 | `Task<R>`，需要保存并等待 | `void` |
| 开始前已取消 | 跳过函数，等待处抛 `OperationCancelled` | 仍调用函数，通过 `currentStopToken()` 自行检查 |
| 运行中请求取消 | 工作函数检查令牌，自行决定退出方式 | 同样需要工作函数配合 |
| 其他异常 | 等待者接收原异常 | 交给未处理异常钩子，不返回给提交者 |

## 计算一个可取消的总数

```cpp
#include <jewel/core/scheduler.hpp>
#include <jewel/core/result.hpp>
#include <cstdint>
#include <vector>

jewel::Task<std::int64_t> sumUnits(std::vector<int> units, std::stop_token token) {
    return jewel::Scheduler::instance().run(jewel::Lane::Compute,
        [data = std::move(units)](std::stop_token stop) {
            std::int64_t sum = 0;
            for (int n : data) {
                if (stop.stop_requested()) throw jewel::OperationCancelled{};
                sum += n;
            }
            return sum;
        }, token);
}
```

调用者持有 `std::stop_source`，传 `source.get_token()`，在需要停止时调用 `source.request_stop()`。默认令牌没有可请求停止的来源。`sumUnits` 把输入移动进工作函数，不依赖调用者局部数组。调用方应在 `co_await sumUnits(...)` 处单独捕获取消异常；正常返回的 0 仍然是有效结果。

`currentStopToken()` 只表示当前正在执行的调度器工作，在其他线程或工作之外返回空令牌。它不代表某个页面的所有任务。

## 为什么不能在关闭页面时调用 `shutdown()`

`shutdown()` 停止整个进程的工作池，清空待执行工作并等待工作线程退出；不会为被清空的 `run` 补发取消结果，之后提交的工作也不会执行。不要从工作池内部调用它，也不要用它等待尚未执行的工作。正确顺序是停止生产新工作、请求取消、保持必要的 UI 队列运行、等已提交工作完成，最后才由宿主决定是否关闭全局线程池。
