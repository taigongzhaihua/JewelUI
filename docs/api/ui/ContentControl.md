# ContentControl：声明内容与现成实例

[Control](Control.md) → `ContentControl` → [Window](Window.md)、[Button](../controls/Button.md) · [公开声明](../../../include/jewel/ui/content_control.hpp)

内容控件只有一份逻辑内容。要显示多个节点，把它们包装成一个 [Panel](Panel.md)。需要决定的是：由框架根据描述构造内容，还是把已经创建、带有状态的对象交给宿主。

| 最后一次写入 | `content()` | `contentView()` |
| --- | --- | --- |
| `content(element)` | 该声明 | 空引用 |
| `content(view)` | 无效元素 | 持有传入实例的强引用 |
| `content(Element{})` 或 `content(Ref<Widget>{})` | 无效元素 | 空引用 |

两个 getter 都返回常量引用。若要让旧内容在替换后仍存活，先按值复制对应句柄。用带类型的空值清除内容，避免裸 `{}` 在两个重载之间产生歧义。

```cpp
#include <jewel/core/dispatcher.hpp>
#include <jewel/ui/content_control.hpp>
#include <jewel/ui/controls/stack.hpp>
#include <cassert>

class Slot final : public jewel::ContentControl {
public:
    explicit Slot(jewel::Dispatcher& ui) : ContentControl(ui) {}
    int changes = 0;
protected:
    void onContentChanged() override { ++changes; }
};

void checkContent() {
    using namespace jewel;
    Dispatcher ui;
    Ref<Slot> slot(new Slot(ui));
    Ref<Widget> page(new Column(ui));
    slot->content(page);
    assert(slot->contentView() == page && !slot->content().isValid());
    assert(slot->children().empty());
    slot->content(Element(Row{}));
    assert(!slot->contentView() && slot->content().isValid());
    slot->content(Element{});
    assert(slot->changes == 3 && !slot->content().isValid());
}
```

## 为什么设置后测量仍为空

基类负责保存内容，默认的 `onContentChanged()` 不负责挂载现成实例。每次设置都会在更新存储之后调用该钩子，即使重复设置同一个值。以上 `Slot` 只计数，没有建立运行时子树。需要立即承载页面时选用已有宿主，例如 `Window::content(page)`。

声明通道保存元素声明，并可用属性管道写成 `properties::Content << element`；协调器在模板展开后把这份内容投到 `PART_Content` 内容宿主，没有内容部件时投到控件自己的子列表，因此不会覆盖整个模板根。现成实例通道 `content(view)` 由宿主在 `onContentChanged()` 挂载；默认实现不挂载，`children()` 也不会因此出现节点，不要把 `children()[0]` 固定解释为业务内容。`contentTemplate(value)` 更新内容呈现模板并请求重新测量，不等于替换控件的 `templateOverride`。

默认测量对已挂载子节点的宽、高分别取最大值，排列时使用本地内容盒。内边距由宿主统一提供。若要让多项依次排开，在内容内部再使用 [Row 或 Column](../controls/Stack.md)。
