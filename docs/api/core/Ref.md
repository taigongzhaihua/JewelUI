# Ref\<T\> 与 WeakRef\<T\>：跨回调保存对象

[Object](Object.md) · [公开声明](../../../include/jewel/core/ref.hpp) · [投递到 UI 线程](Dispatcher.md)

需要对象在工作结束前始终存在，保存 `Ref<T>`。如果对象消失后工作就没有意义，保存 `WeakRef<T>`，等工作真正执行时再尝试取得强引用。弱引用不会阻止对象析构。

## 拥有、借用和转移

| 写法 | 效果 | 调用方责任 |
| --- | --- | --- |
| `Ref<T>{}`、`Ref<T>{nullptr}` | 空句柄 | 用 `if (ref)` 检查后再解引用 |
| `Ref<T> a(new T(...))` | 接管已有的初始引用，不增加计数 | 同一份初始引用只能接管一次 |
| `auto b = a` | 复制句柄，非空时增加一次持有 | 复制的是身份，不复制对象状态 |
| `Ref<Base> b = derived` | 指针可转换时共享派生实例 | 不做运行时向下转换 |
| `auto b = std::move(a)` | 转移持有，`a` 变空 | 后续操作使用 `b` |
| `a.get()` | 借用 `T*`，可为空 | 不延长生命周期，不能直接用它再构造一个拥有者 |
| `a.swap(b)`、`a.reset()` | 交换持有或释放当前持有 | `reset()` 可能立即触发析构；赋值覆盖旧句柄也一样 |

`operator==` 比较指向的对象，不比较对象内容。`operator*` 和 `operator->` 要求非空；不能把解引用空句柄当作可捕获的正常分支。

## 让已关闭的页面不再响应

```cpp
#include <jewel/core/object.hpp>
#include <jewel/core/ref.hpp>
#include <cassert>

struct Counter final : jewel::Object { int value = 0; };

void checkDeferredAction() {
    jewel::Ref<Counter> owner(new Counter());
    jewel::WeakRef<Counter> target(owner);
    auto increment = [target] {
        if (auto current = target.lock()) {
            ++current->value;
            return true;
        }
        return false;
    };
    const bool first = increment();
    assert(first && owner->value == 1);
    owner.reset();
    const bool second = increment();
    assert(!second && target.expired());
}
```

`expired()` 只能回答检查瞬间是否已失效，不能保证下一条语句执行时对象还在。`lock()` 成功时返回一个拥有者，失败时返回空句柄。弱句柄的 `reset()` 只清除这一份观察，不会重置其他副本。

### 两种容易混淆的泄漏

1. **重复接管**：`Ref<T>(a.get())` 并不是复制，两份句柄会尝试释放同一份持有。正确写法是 `Ref<T> b = a`。
2. **强引用环**：页面持有按钮，按钮的回调按值捕获页面的强引用。即使外部释放页面，两者也不会析构。把回调的反向引用改为弱引用。

对于窗口，还需在 UI 线程中检查 `!window->isClosed()`。`lock()` 成功仅表示 C++ 对象存活，不代表原生窗口仍可操作。不要让后台线程临时取得的强引用成为 UI 对象的最后一份持有。
