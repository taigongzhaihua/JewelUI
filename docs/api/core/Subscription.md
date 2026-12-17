# Subscription：谁负责停止通知

[公开声明](../../../include/jewel/core/subscription.hpp) · [核心概览](../core.md)

`jewel::Subscription` 是一份登记的可移动句柄，不是订阅源的拥有者。**谁需要持续收到通知，谁就保存它**。页面通常把句柄放进成员，在卸载时解除；局部变量只适合观察当前作用域。

## 不同数据源的首次行为

| 来源 | 调用 `subscribe` 时 | 后续通知 |
| --- | --- | --- |
| [Property](Property.md) | 不推送初值 | 传入新值，`subscribeChanged` 则传旧值和新值 |
| [Computed](Computed.md) | 读取一次以建立依赖，但不调用新处理器 | 依赖变化后重新计算，按发布结果去重 |
| [ObservableCollection](ObservableCollection.md) | 不枚举已有元素 | 传 `CollectionChange`，不是新集合 |
| [ObservableObject](ObservableObject.md) | `subscribePropertyChanged` 不重放字段 | 传显式发布的属性名 |
| [AsyncValue](AsyncValue.md) | **先同步回调一次，再完成登记** | 每次状态更新都会通知，包括重复写入 |

因此 `watch = source.subscribe(handler)` 的 `handler` 可能在赋值完成前运行。不要在异步状态的首次回调里依靠 `watch.active()` 判断当前登记是否成功。

```cpp
#include <jewel/core/property.hpp>
#include <cassert>
#include <utility>

void switchSource() {
    jewel::Property<int> left(0), right(0);
    int latest = 0;
    auto record = [&](const int& value) { latest = value; };
    auto first = left.subscribe(record);
    jewel::Subscription watch = std::move(first);
    assert(!first.active() && watch.active());
    watch = right.subscribe(record);
    right.set(7);
    left.set(9);
    assert(latest == 7);
    watch.unsubscribe();
    watch.unsubscribe();
    assert(!watch.active());
}
```

## 句柄状态与边界

- `Subscription()` 是空句柄。不可复制；移动后源不再活动，移动赋值先解除目标原有登记。
- `unsubscribe() noexcept` 可重复调用，析构自动调用。源先销毁时 `active()` 变为假，之后仍可安全销毁句柄。
- 退订不等于等待回调结束。某次派发可能已取得处理器副本；已经投递到 UI 队列的工作也不会撤回。页面关闭时要在回调里重新检查弱引用。
- 同一份句柄的访问由调用方同步。源对象本身允许并发操作，不代表多个线程可以同时移动和解除同一份订阅。
