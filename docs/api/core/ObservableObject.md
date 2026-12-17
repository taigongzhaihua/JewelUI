# ObservableObject：把多个字段汇总为命名事件

[Object](Object.md) → `ObservableObject` · [公开声明](../../../include/jewel/core/observable_object.hpp) · [Property](Property.md)

`Property<T>` 回答“新值是什么”，`ObservableObject` 回答“这个模型的哪个字段变了”。后者适合统一记录编辑状态、按字段触发校验，或在多个字段一起更新后发出一条业务通知。只绑定一个字段时，不必额外发布命名事件。

## 发布一次有意义的变化

```cpp
#include <jewel/core/observable_object.hpp>
#include <jewel/core/property.hpp>
#include <jewel/core/ref.hpp>
#include <cassert>
#include <string>

class Profile final : public jewel::ObservableObject {
public:
    void rename(std::string name) {
        if (name_.equals(name)) return;
        name_.set(std::move(name));
        notifyPropertyChanged("name");
    }
    std::string name() const { return name_.get(); }
private:
    jewel::Property<std::string> name_;
};

void checkProfile() {
    jewel::Ref<Profile> profile(new Profile());
    int edits = 0;
    auto watch = profile->subscribePropertyChanged([&](std::string_view field) {
        assert(field == "name" && profile->name() == "Lin");
        ++edits;
    });
    profile->rename("Lin");
    profile->rename("Lin");
    assert(edits == 1);
}
```

`name_.set(...)` 只通知这个属性自身的订阅者。`notifyPropertyChanged` 是派生类主动调用的受保护方法，不会检查字段名是否存在，也不比较新旧值。示例先检查相等、再写值、最后发送名称，因此观察者能读到新值且不会重复计数。

| 接口 | 参数与返回值 | 契约 |
| --- | --- | --- |
| `ObservableObject()` | 无参 | 对象身份不可复制；由 `Ref` 管理 |
| `subscribePropertyChanged(handler)` | `void(std::string_view)` → `Subscription` | 仅登记后续变化，不推送初值。保存返回的[订阅](Subscription.md) |
| `notifyPropertyChanged(propertyName)` | `std::string_view` → `void` | 同步调用已登记的处理器，回调异常交由未处理异常钩子报告 |

命名事件不包含旧值。需要对比时用 `Property::subscribeChanged`。异步保存字段名时复制成字符串，不要保留回调借来的 `string_view`。按模型创建线程访问；该基类不提供 `dispatcher()`，需要跨线程更新时由调用方投递。
