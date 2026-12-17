# Computed\<T\>：惰性求值与动态依赖

[公开声明](../../../include/jewel/core/computed.hpp) · [行为测试](../../../tests/unit/core/computed_tests.cpp) · [绑定](Binding.md)

`jewel::computed(fn)` 接受无参计算函数，从返回值推导 `T`。计算值适合把几个输入合并成一个可观察的结果，如折后价、筛选数量、表单是否可提交。它没有 `set`，不能作为双向编辑目标。

## 分支切换后，哪些输入仍会触发更新

```cpp
#include <jewel/core/computed.hpp>
#include <jewel/core/property.hpp>
#include <cassert>

void checkPrice() {
    jewel::Property<bool> member(false);
    jewel::Property<int> normal(100), special(80);
    int evaluations = 0;
    auto price = jewel::computed([&] {
        ++evaluations;
        return member.get() ? special.get() : normal.get();
    });
    assert(evaluations == 0);
    assert(price.get() == 100 && evaluations == 1);
    special.set(70);
    assert(price.get() == 100 && evaluations == 1);
    member.set(true);
    assert(price.get() == 70 && evaluations == 2);
    normal.set(120);
    assert(price.get() == 70 && evaluations == 2);
}
```

第一次只读了 `member` 与 `normal`，所以修改 `special` 没有使缓存失效。成为会员后，重新执行函数，依赖集合变成 `member` 与 `special`。计数器只为了观察示例中的执行次数；业务计算不要依赖副作用。

## 读取、订阅和异常

| 操作 | 发生什么 |
| --- | --- |
| `auto value = computed(fn)` | 保存可调用对象，不立即执行。句柄可移动、不可复制 |
| `T get() const` | 首读或失效后执行函数；缓存有效时返回值的副本。读取另一个 `Computed` 也会建立依赖 |
| `subscribe(handler)` | 先尝试读取以建立依赖，再登记 `void(const T&)` 处理器，返回 [Subscription](Subscription.md)。如需初次显示，请自行读取 |
| 输入变化 | 没有直接订阅者时通常只标记失效；有订阅者时在通知线程求值。对可比较值，后续与**上次已发布**值相同的通知会被抑制 |

首次读取的缓存和上次已通知的值不是一回事。第一次依赖变化即使计算结果等于初读值，也可能收到回调。不要把回调次数当作源属性的修改次数。

直接 `get()` 遇到同一求值链中的循环依赖抛 `LogicError`。计算函数本身抛出异常时，直接读取会收到原异常，下一次读取会重试。自动通知与注册期间的求值异常由未处理异常钩子报告。需要向页面展示失败原因时，显式使用 [Result](Result.md) 或 [AsyncValue](AsyncValue.md)。

计算可能发生在读取者或写入者线程，引用捕获的对象必须始终存活并允许该线程读取。普通局部变量的变化不会自动使缓存失效。对集合做汇总应在函数内调用 [snapshot()](ObservableCollection.md)，而不是只读 `size()` 或预先捕获一份快照。
