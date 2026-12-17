# ObservableCollection\<T\>：结构事件与一致快照

[公开声明](../../../include/jewel/core/observable_collection.hpp) · [行为测试](../../../tests/unit/core/collection_tests.cpp) · [虚拟列表](../controls.md#长列表)

`jewel::ObservableCollection<T>` 默认创建空集合，不能复制或移动。页面持有集合，控件通过 `itemsSource` 读取行；计算值通过 `snapshot()` 追踪变动。修改快照中的元素不会写回集合。

## 下标与事件对照

设操作前元素数为 `n`，下标从 0 开始。`subscribe(handler)` 返回 [Subscription](Subscription.md)，处理器接收 `const CollectionChange&`。事件只有种类、范围和移动目标，不保存被移除的元素。

| 操作 | 合法范围 | `kind` 与事件字段 |
| --- | --- | --- |
| `add(value)` | 任意长度 | `Add`，`index = n`，`count = 1` |
| `insert(i, value)` | `0 ≤ i ≤ n` | `Add`，`index = i`，`count = 1`；允许插到末尾 |
| `removeAt(i, count = 1)` | 非空删除要求 `i < n` 且 `count ≤ n - i` | `Remove`，起点和数量描述删除前的范围；数量为 0 时不查下标、不通知 |
| `replace(i, value)` | `i < n` | `Replace`，`count = 1`；即使与旧值相等也通知 |
| `move(from, to)` | 两者均为已有下标 | `Move`，`index = from`，`newIndex = to`，`count = 1`；相同下标直接返回 |
| `clear()` | 任意长度 | 非空时发一次 `Reset`，`index = 0`，`count = n`；空集合不通知 |

需要校验的范围越界会抛出 `LogicError`，不会自动裁剪。`move` 的 `to` 是**移动完成后**的位置，不是插入前的间隙。把首项挪到最后用 `move(0, n - 1)`，调用前先确认非空。

```cpp
#include <jewel/core/observable_collection.hpp>
#include <jewel/core/computed.hpp>
#include <cassert>
#include <vector>

void checkRows() {
    jewel::ObservableCollection<int> rows;
    auto length = jewel::computed([&] { return rows.snapshot().size(); });
    std::vector<jewel::CollectionChange> events;
    auto watch = rows.subscribe([&](const auto& change) { events.push_back(change); });
    assert(length.get() == 0);
    rows.add(10);
    rows.add(20);
    rows.insert(2, 30);
    const auto before = rows.snapshot();
    rows.move(0, 2);
    assert(before.front() == 10 && length.get() == 3);
    assert((rows.snapshot() == std::vector<int>{20, 30, 10}));
    assert(events.back().index == 0 && events.back().newIndex == 2);
    rows.removeAt(0, 2);
    rows.clear();
    rows.clear();
    assert(events.size() == 6 && events.back().count == 1);
    assert(length.get() == 0);
}
```

## 快照的成本与并发

`size() const noexcept` 只查询数量，不登记计算依赖。`snapshot()` 返回一致的 `std::vector<T>` 副本并登记依赖，代价随元素数增加；不要在每一行的工厂里重复复制全集。若 `T` 是 `Ref<Row>`，复制的是句柄，不是行对象的深副本。

每次结构更新在写入线程同步派发，先通知计算依赖，再调用集合处理器。处理器中读取快照时修改已经生效；其他线程也可能又完成了一次修改。需要稳定的撤销记录时，在同一业务线程完成“记下旧值、删除、保存撤销命令”，不要等收到删除通知后再用旧下标取值。

如果只是某行的标题变化，使用行模型的属性通知即可。若替换整行则用 `replace`。对于可排序列表，选中状态应保存业务 ID，不能把数组下标或复用的控件实例当作长期身份。
