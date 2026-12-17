# Property\<T\>：保存可观察状态

[核心概览](../core.md) · [声明](../../../include/jewel/core/property.hpp) · [Subscription](../../../include/jewel/core/subscription.hpp)

`jewel::Property<T>` 拥有一个值和一组订阅。属性本身具有稳定身份，既不能复制也不能移动。要把它传给其他对象，用引用或[绑定句柄](Binding.md)；要获得互不影响的当前值，用 `get()`。

## 从一次写入追踪两种通知

```cpp
#include <jewel/core/property.hpp>
#include <cassert>

void watchCount() {
    jewel::Property<int> count(5);
    int transitions = 0;
    int delta = 0;
    auto watch = count.subscribeChanged([&](const int& oldValue, const int& newValue) {
        ++transitions;
        delta = newValue - oldValue;
    });
    count.set(5);
    assert(transitions == 0);
    count = 8;
    assert(transitions == 1 && delta == 3);
    count.setAlways(8);
    assert(transitions == 2 && delta == 0);
    watch.unsubscribe();
    count.set(9);
    assert(transitions == 2 && count.get() == 9);
}
```

`Property()` 需要 `T` 能默认构造；`explicit Property(T initial)` 按值接收初值。`operator=(T)` 修改现有值并返回自身，不是属性之间的赋值。

| 操作 | 已有值和新值相等 | 不相等 |
| --- | --- | --- |
| `set(T)`、`operator=(T)` | 不发送通知 | 通知订阅者 |
| `setAlways(T)` | 仍然通知，旧值与新值相等 | 通知订阅者 |
| `equals(const T&)` | 返回 `true` | 返回 `false` |

没有 `operator==` 时 `equals` 始终返回假，不要依赖自动去重。如果每次赋值都需记录，即使内容没有变化，明确选择 `setAlways`。

## 订阅与并发

`subscribe(handler)` 只传新值；`subscribeChanged(handler)` 按**旧值、新值**顺序传两个常量引用。需要初次渲染时主动读 `get()`，不要假定订阅会立即推送。回调中需要稍后使用的值应复制，不能把参数引用存到后台任务。

`Subscription` 只能移动。作为成员保存，析构时自动解除；忘记保存返回值，语句结束就退订。`active()` 可判断是否仍有效，源销毁后句柄可安全析构。订阅句柄的并发访问由调用方同步。

属性允许跨线程读写，但回调在**写入线程同步执行**。不能在后台写入触发的回调里直接改窗口。用 [Dispatcher](Dispatcher.md) 排队并在执行时检查目标。单次读写的线程安全也不等于 `set(get() + 1)` 是原子递增；多写入方应串行化整个更新过程。

只需要通过其他状态计算总价或标签时，优先用 [computed](../../../include/jewel/core/computed.hpp)，避免手动维护两个可写副本。计算表达式需要读到真正的依赖，不要在闭包外先把所有属性都读成固定快照。
