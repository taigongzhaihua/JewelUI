# Binding\<T\>：数据流向和断开后的值

[核心概览](../core.md) · [声明](../../../include/jewel/core/binding.hpp) · [Property](Property.md)

`Binding<T>` 是可复制的值来源。复制共享数据源，但 `withMode`、`withFallback` 返回携带新设置的副本，原句柄不变。`Binding()` 是空绑定。绑定不会让模型被迫活到界面销毁。

## 选择模式

| `BindingMode` | 源 → 控件 | 控件 → 源 | 示例 |
| --- | --- | --- | --- |
| `OneWay` | 持续 | 否 | `bind(property)` 显示只读状态 |
| `TwoWay` | 持续 | 是，要求源可写 | `bindTwoWay(property)` 编辑文字 |
| `OneTime` | 当前仍持续订阅 | 否 | 真正只初始化一次时用 `withProperty(key, property.get())` |
| `OneWayToSource` | 当前仍初始化并订阅 | 是，要求源可写 | 只要目标到源时改用 `observeProperty`，并保存订阅句柄 |

上表是[控件绑定入口](../../../include/jewel/ui/widget.hpp)的实际行为。`OneTime` 和 `OneWayToSource` 的枚举描述表达了预期方向，但当前控件装配都会先读 `value()` 并订阅源，只在反向写回时检查 `canWrite()`。不要依靠这两个模式阻止后续源更新。

`mode()` 不是对源能力的判断。`bind(computedValue)` 和 `constant(value)` 都只读。`map(fn)` 返回新类型的只读绑定，即使原模式是双向也没有自动逆变换。需要把文本转换成数字并验证时，可以改用 `NumberBox` 或显式提交。

## 读值和断开顺序

```cpp
#include <jewel/core/binding.hpp>
#include <cassert>

void detachedBinding() {
    jewel::Binding<int> snapshot;
    {
        jewel::Property<int> count(12);
        snapshot = jewel::bind(count);
        assert(snapshot.value() == 12);
        count.set(13);
    }
    assert(!snapshot.isConnected());
    assert(snapshot.value() == 12);
    assert(snapshot.withFallback(-1).value() == -1);
}
```

示例中的 **12 不是 13**：最后一次实际读取是 12，绑定不是源的完整变更日志。`value()` 要求 `T` 能默认构造。普通属性连接时读取实时值，断开后优先使用显式回退值，再用缓存快照，最后才是 `T{}`。空绑定没有快照。

| 判断 | 回答的问题 |
| --- | --- |
| `isConnected()` | 现在能否连接源对象？空句柄或已销毁的源为假 |
| `canWrite()` | 模式和源的类型是否支持写入？源对象销毁后不能单靠它确认写入成功 |
| `write(value)` | 尝试更新源，不返回成功标志。只读源或不允许写回的模式不会更新 |
| `subscribe(handler)` | 订阅源变化，必须保存返回句柄。无源或常量不提供持续变化事件 |

成员绑定使用 `bind(owner, &Model::field)`；要双向写入可观察属性时使用 `bindTwoWay(owner, &Model::field)`。模型由别处保存强引用。控件的属性键和绑定必须具有相同 `T`：声明树用 `Element::withBinding`，已有实例用 `Widget::bindProperty`。具体应用见[标题和尺寸绑定](../ui/Window.md)。
