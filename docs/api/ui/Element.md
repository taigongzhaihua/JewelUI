# Element：描述一棵可以重建的树

[公开声明](../../../include/jewel/ui/element.hpp) · [协调测试](../../../tests/unit/ui/reconciler_tests.cpp) · [运行时节点](Widget.md)

`jewel::Element` 保存“希望界面是什么样”的快照，不是屏幕上的控件。`Button("保存")` 这样的临时对象完成转换后可以销毁；挂载时，框架根据描述创建或更新有线程归属的实例。需要在重建后仍保留的业务状态应由模型或 [Component](Component.md) 持有。

## 从一份描述派生两项

```cpp
#include <jewel/ui/controls/button.hpp>
#include <jewel/ui/controls/stack.hpp>
#include <cassert>

void checkDeclarations() {
    using namespace jewel;
    Element base = Button("打开");
    auto copy = base;
    auto recent = base.withKey("recent");
    auto other = base.withKey("other")
        .withProperty(Button::TextProperty, std::string("浏览…"));
    Element row = Row().spacing(8.0f).children({recent, other});
    assert(base == copy && base.key().empty());
    assert(base != recent && base.type() == recent.type());
    assert(row.children().size() == 2 && row.children()[1].key() == "other");
    assert(!Element{}.withKey("missing").isValid());
}
```

`operator==` 判断是否共享同一个快照，不做整棵树的内容比较。两个分别构造的按钮即使文字一样也未必相等。`with…` 方法返回新元素，忽略返回值不会修改原描述。

| 写入方式 | 读取或消费方式 | 适合保存什么 |
| --- | --- | --- |
| `withKey(std::string_view)` | `key()` | 在同一父节点下保持身份的业务键 |
| `withPart(name)` | `part()`、`Control::part<T>` | 模板内部约定的部件名，不参与列表项身份匹配 |
| `withProperty(key, value)` | 挂载后 `getProperty(key)` | 已知类型的立即值，同一键重复声明时后者覆盖前者 |
| `withBinding(key, binding)` | 挂载时读取并订阅 | 用模型持续提供值，详见 [PropertyDescriptor](PropertyDescriptor.md) |
| `withProperty(Grid::RowProperty, 2)` | 挂载后 `getProperty(Grid::RowProperty)` | 附加键与普通键共用属性表，也可以用 `withBinding` |
| `withCommand(command)` | `command()`，未指定时为空指针 | [控件激活时执行的动作](Command.md) |
| `withBehavior<B>(args...)` | 挂载后 `hasBehaviorType(behaviorTypeOf<B>())` | [声明控件行为](Control.md)，同类型最后一次配置生效 |

`Element{}` 表示无内容，`isValid()` 为假，不能用 `withKey` 把空元素变成控件。`type()` 是控件类型标识；`version()` 来自原型自身的属性版本，分离构建器通常为 0。两个快照的版本相同不代表回调相同，单独替换或清空回调也会在下次协调时生效。`children()` 返回声明顺序的只读视图，保存视图时必须保留对应快照。

## 更新列表时怎样复用实例

假设有两个可编辑行 A、B，用户已在 B 输入草稿。重建后把 B 排在 A 前面：

- 使用稳定键 `"a"` 和 `"b"` 且控件类型不变，协调器可以移动原来的实例。每个同级键应唯一；不同父节点下允许同名。
- 没有键时按类型和顺序向前匹配。两个同类型行交换后，原位置的编辑状态可能对应了另一条业务记录。
- 同一键从输入框换成标签时，因类型不同会重新挂载。键不能把旧类型的内部状态转换成新类型。

附加属性不再使用 `TypeId` 和 `AttachedValue`。把旧的 `withAttached` 调用改为 `withProperty`，直接传入键要求的类型。例如徽标使用 `Badge::AttachedTextProperty` 和 `Badge::AnchorProperty`，提示延迟使用 `TooltipService::ShowDelayProperty` 和 `std::chrono::milliseconds`。`Grid::cell` 等便捷入口仍可用。移除声明时只清除原声明附加的键，不影响其他实例附加值。
