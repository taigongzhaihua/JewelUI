# Object：对象身份与最后一次释放

[核心概览](../core.md) · [公开声明](../../../include/jewel/core/object.hpp) · [强弱引用](Ref.md)

`jewel::Object` 是需要共享身份的引用计数对象的基类。复制 `Ref<T>` 后，两个调用方仍然操作同一个对象。如果要保存某个时刻的数据，应复制对象中的值，而不是复制句柄。

## 创建和诊断

`Object()` 是受保护构造函数。新对象已有一个强引用，交给第一个 `Ref` 接管。对象不可复制，析构函数为虚函数。下面的例子通过基类句柄持有派生对象，展示最后一个所有者离开时才会析构。

```cpp
#include <jewel/core/object.hpp>
#include <jewel/core/ref.hpp>
#include <cassert>

class Document final : public jewel::Object {
public:
    explicit Document(bool& destroyed) : destroyed_(destroyed) {}
    ~Document() override { destroyed_ = true; }
private:
    bool& destroyed_;
};

void checkLifetime() {
    bool destroyed = false;
    jewel::Ref<Document> doc(new Document(destroyed));
    doc->setDebugName("report");
    jewel::Ref<jewel::Object> owner = doc;
    doc.reset();
    assert(!destroyed && owner->debugName() == "report");
    owner.reset();
    assert(destroyed);
}
```

| 方法 | 调用契约 |
| --- | --- |
| `setDebugName(std::string name)` | 按值保存诊断名。应在把对象共享给其他线程前设置，不用于业务唯一标识 |
| `debugName() const noexcept` | 返回 `std::string_view`，未命名时为空。需要跨改名或销毁保存时复制成 `std::string` |
| `refCount() const noexcept` | 返回当前强引用数。只用于诊断，不能按“现在是 1”判断后续是否独占 |
| `addRef() const noexcept` | 增加一次持有。常规代码用 `Ref` 的复制构造完成，不能借此复活已经销毁的对象 |
| `release() const noexcept` | 减少一次持有；计数归零时在当前线程销毁。不要对仍交给 `Ref` 管理的那一份引用手动调用 |

## 选择基类

- 只需对象身份与共享所有权：派生 `Object`。简单记录、配置和几何值不必继承它。
- 需要按属性名向观察者报告变化：派生 [ObservableObject](ObservableObject.md)。它不自动监听每个数据成员。
- 需要固定所属线程：使用 [DispatcherObject](DispatcherObject.md)。强引用计数可并发修改不代表对象方法可并发调用。

不要把栈对象地址交给 `Ref`，也不要混用两个各自负责删除同一对象的所有权系统。控件声明中出现的 `Button("保存")` 是用来构造 `Element` 的临时描述，不是交给 `Ref` 管理的堆实例。
