# DispatcherObject：线程归属与分离状态

[Object](Object.md) → `DispatcherObject` · [公开声明](../../../include/jewel/core/dispatcher_object.hpp) · [Dispatcher](Dispatcher.md)

`jewel::DispatcherObject` 为实例关联一个调度器。它不拥有调度器，不创建工作线程，也不会把跨线程调用自动转发到 UI。

## 两种受保护构造方式

| 构造方式 | `isAttached()` | `checkAccess()` | `dispatcher()` |
| --- | --- | --- | --- |
| `DispatcherObject()` | `false` | `false` | 禁止调用 |
| `DispatcherObject(Dispatcher& ui)` | `true` | 仅在 `ui` 所属线程为真 | 返回借用引用 |

这里的“附加”指与调度器关联，**不是**已进入窗口的可视树。分离状态可供声明式构建器记录初始属性。分离对象调用 `verifyAccess()` 不检查线程，这和 `checkAccess()` 返回真是两回事。已附加对象在调试构建中违反线程约束会触发断言；发布构建不应依靠断言阻止错误访问。

```cpp
#include <jewel/core/dispatcher.hpp>
#include <jewel/core/dispatcher_object.hpp>
#include <jewel/core/ref.hpp>
#include <cassert>

class Presenter final : public jewel::DispatcherObject {
public:
    Presenter() = default;
    explicit Presenter(jewel::Dispatcher& ui) : DispatcherObject(ui) {}
};

void checkAttachment() {
    jewel::Dispatcher ui;
    jewel::Ref<Presenter> description(new Presenter());
    jewel::Ref<Presenter> live(new Presenter(ui));
    assert(!description->isAttached() && !description->checkAccess());
    assert(live->checkAccess() && &live->dispatcher() == &ui);
}
```

这是在独立线程入口创建调度器的示例。已有应用循环时使用现有调度器，不要为了通过检查而在工作线程再建一个。

## 生命周期检查

1. 在所属线程保存调度器引用，确保它比对象及所有可能投递工作的生产者活得更久。
2. 交给后台的是普通数据或弱引用，不是“最后由后台释放”的强引用。调用 `ui.post(...)` 后，在 UI 回调内 `lock()`。
3. 关闭时先停止新工作，再结束现有工作并释放附加对象，最后销毁调度器。最后一个强引用在工作线程析构也属于跨线程访问问题，即使该线程从未调用控件方法。
