# AsyncValue\<T\>：加载、刷新和失败

[公开声明](../../../include/jewel/core/async_value.hpp) · [后台汇总示例](../guides/background-summary.md)

`jewel::AsyncValue<T>` 是可观察的状态，不是执行任务。复制句柄会共享状态；即便把句柄按值捕获到普通 lambda，仍能通过它的 `const` 成员更新原状态。需要两个互不影响的加载区域时，分别默认构造两个实例。

## 四种写入的实际效果

| 调用 | `state()` | `value()` | `error()` |
| --- | --- | --- | --- |
| 初始或 `reset()` | `Idle` | 空 `optional` | 空串 |
| `setLoading()` | `Loading` | **保留**前一个值 | **保留**前一个错误 |
| `setValue(T value)` | `Success` | 本次结果 | 清空 |
| `setError(std::string message)` | `Error` | 清空 | 本次错误文本 |

`Loading` 不等于“没有内容”。刷新列表时可以继续展示上一批数据并显示进度。重试时如果不想显示旧错误，按 `state() == AsyncState::Error` 判断，而不是只看 `error().empty()`。要彻底清空后加载，可以依次调用 `reset()` 和 `setLoading()`，订阅者会收到两次更新。

```cpp
#include <jewel/core/async_value.hpp>
#include <cassert>

void checkRefresh() {
    jewel::AsyncValue<int> count;
    auto worker = count;
    int calls = 0;
    auto watch = count.subscribe([&](const auto&) { ++calls; });
    assert(calls == 1 && count.state() == jewel::AsyncState::Idle);
    worker.setValue(12);
    worker.setLoading();
    assert(count.state() == jewel::AsyncState::Loading && count.value() == 12);
    worker.setError("超时");
    worker.setLoading();
    assert(!count.value() && count.error() == "超时");
    worker.reset();
    assert(calls == 6 && count.error().empty());
}
```

## 订阅时序与竞争

`subscribe(void(const AsyncValue<T>&))` 在返回 [Subscription](Subscription.md) **之前**先同步通知当前状态。不要在这个首次回调里更改同一个源并期待自己收到第二次通知，因为登记尚未完成。后续每次写入都同步通知，即使状态与上次相同。回调拿到的是共享句柄的引用，不是不可变的历史记录。

`state()`、`value()`、`error()` 分别返回副本。单次读取线程安全，但连续三次读取不构成一次原子快照。多线程同时发布时，不能仅凭先前读到的 `Success` 直接解引用另一次读取的 `optional`。页面状态最好统一在 UI 线程发布。

`reset()` 不会取消旧请求。若搜索 A 后又搜索 B，A 晚到仍可能覆盖 B。为每次请求保存序号，在 UI 回调发布前对比当前序号；取消令牌只用于减少不必要的工作。状态名称可用 `jewel::toString(AsyncState)` 记录到日志。
