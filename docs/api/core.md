# 核心：所有权、状态与异步工作

[使用手册](README.md) · [头文件目录](../../include/jewel/core)

## 按场景选择接口

- **给页面保存对象**：先看 [Object](core/Object.md) 与 [Ref / WeakRef](core/Ref.md)。窗口和控件还要遵守 [DispatcherObject](core/DispatcherObject.md) 的析构线程约束。
- **数据变了，需要更新界面**：单个字段用 [Property](core/Property.md)，映射给控件用 [Binding](core/Binding.md)，派生字段用 [Computed](core/Computed.md)。跨字段按名称观察用 [ObservableObject](core/ObservableObject.md)，增删排序用 [ObservableCollection](core/ObservableCollection.md)。不同源的首次通知行为见 [Subscription](core/Subscription.md)。
- **从后台取得数据**：[Scheduler](core/Scheduler.md) 安排工作，[Task](core/Task.md) 表示一次等待，[Result](core/Result.md) 携带成功值或失败原因，[AsyncValue](core/AsyncValue.md) 表达界面状态。[完整示例](guides/background-summary.md) 展示如何用 [Dispatcher](core/Dispatcher.md) 回到所属线程。

## 对象应该由谁持有

| 类型 | 如何取得 | 何时释放或失效 |
| --- | --- | --- |
| [Ref\<T\>](../../include/jewel/core/ref.hpp) | `Ref<T>(new T(...))` 接管新对象的初始引用；复制已有句柄共享所有权 | `reset()` 或析构释放本次持有；最后一个强引用释放后对象销毁 |
| `WeakRef<T>` | 从强引用建立，用于反向关系和可能晚到的回调 | `lock()` 返回强引用，失败时为空；不要先检查 `expired()` 再假定对象仍存活 |
| [Subscription](../../include/jewel/core/subscription.hpp) | 保存 `subscribe()` 的返回值；只能移动 | 析构自动退订，也可 `unsubscribe()`；订阅源先销毁时 `active()` 为假 |
| [Task\<T\>](../../include/jewel/core/task.hpp) | 调用返回任务的协程，立即开始执行 | 只等待一次；挂起期间不可销毁，不能把临时任务当作后台工作丢弃 |

`Ref` 的裸指针构造不额外增加引用计数。不要用 `Ref<T>(existing.get())` 创建第二个持有者，直接复制 `existing`。引用计数解决的是生存期，不授予跨线程操作控件的权限。

## 从一个值派生另一个值

```cpp
#include <jewel/core/computed.hpp>
#include <jewel/core/property.hpp>
#include <jewel/core/binding.hpp>
#include <cassert>

void checkQuantity() {
    jewel::Property<int> quantity(2);
    auto total = jewel::computed([&] { return quantity.get() * 15; });
    int changes = 0;
    auto sub = quantity.subscribe([&](const int&) { ++changes; });
    auto editor = jewel::bindTwoWay(quantity);
    assert(total.get() == 30);
    editor.write(3);
    quantity.set(3);
    assert(total.get() == 45 && changes == 1);
    sub.unsubscribe();
}
```

[Property](../../include/jewel/core/property.hpp) 有稳定身份，不可复制或移动。`get()` 返回快照；`set()` 只在变化时通知，`setAlways()` 即使相等也通知。通知在写入线程同步执行，回调抛出的异常交给未处理异常钩子，不会回传给写入者。保存订阅句柄，并使被捕获对象比回调活得更久。

[computed](../../include/jewel/core/computed.hpp) 在求值时跟踪读到的属性和其他计算值，缓存结果直到依赖变化。把格式化、合计等无副作用运算放在这里。不要让计算链反过来读取自身；检测到循环依赖时会抛出 `LogicError`。

## 绑定到控件

```cpp
#include <jewel/core/binding.hpp>
#include <jewel/ui/controls/stack.hpp>
#include <jewel/ui/controls/text_box.hpp>
#include <jewel/ui/controls/text_block.hpp>

jewel::Element editorView(jewel::Property<std::string>& name) {
    return jewel::Column().spacing(8.0f).children({
        jewel::Element(jewel::TextBox())
            .withBinding(jewel::TextBox::TextProperty, jewel::bindTwoWay(name)),
        jewel::Element(jewel::TextBlock())
            .withBinding(jewel::TextBlock::TextProperty, jewel::bind(name))
    });
}
```

把 `name` 作为页面模型成员。编辑框向源写回，标签只读取源；如果在 `editorView` 内创建局部属性，函数返回时两个绑定就会断开。

| [绑定入口](../../include/jewel/core/binding.hpp) | 用途与边界 |
| --- | --- |
| `bind(property)`、`bind(computedValue)` | 单向读取；`map(fn)` 将源值转换为只读显示值 |
| `bindTwoWay(property)` | 允许写回；先用 `canWrite()` 判断。计算值不能作为写入目标 |
| `bind(owner, &Model::member)` | 按宿主成员绑定，宿主销毁后断开；`isConnected()` 检查连接 |
| `constant(value)`、`withFallback(value)` | 前者是固定源，后者给断开的绑定指定回退值，不会恢复连接 |

列表增删改用 [ObservableCollection](../../include/jewel/core/observable_collection.hpp) 的 `add`、`insert`、`removeAt`、`replace`、`move`、`clear`。结构通知与单行属性通知是两件事；按窗口取行见[长列表](controls.md#长列表)。

## 后台工作与错误

1. 在 UI 线程取得 [Dispatcher](../../include/jewel/core/dispatcher.hpp) 并交给工作方。`current()` 查的是**调用线程**，没有调度器会抛 `LogicError`；可选查询用 `tryCurrent()`。
2. 用 [Scheduler](../../include/jewel/core/scheduler.hpp) 的 `run` 提交需要返回值的工作，计算用 `Lane::Compute`，文件等待用 `Lane::IO`。工作函数接收 `std::stop_token`，应主动检查取消。无需返回值用 `post`。
3. `co_await` 不等于切回 UI。通过 UI 调度器 `post` 提交更新，在回调内锁定弱引用再操作控件。要等待结果用 `invokeAsync`；同步 `invoke` 可能超时，避免 UI 等待工作线程、工作线程又同步等待 UI。
4. 用 [AsyncValue](../../include/jewel/core/async_value.hpp) 表示界面状态：请求开始 `setLoading()`，完成 `setValue(value)`，失败 `setError(message)`，清空 `reset()`。它不负责启动或取消工作。

资源加载等可恢复失败使用 [Result\<T\>](../../include/jewel/core/result.hpp)。先测试 `hasValue()`，成功读 `value()`，失败读 `error()`；读错分支会抛出 `LogicError`。`Result<void>` 同样需要检查。不要把“解码失败”和“用户选择空图像”混为一种状态。
