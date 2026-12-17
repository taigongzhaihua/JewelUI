# FocusManager：焦点链、直接聚焦与恢复

[公开声明](../../../include/jewel/ui/input.hpp) · [Control](Control.md) · [InputRouter](InputRouter.md)

焦点决定键盘和文本输入发给谁，不等于指针悬停或捕获。若由 `InputRouter` 分发输入，请用 `router.focus()` 返回的管理器；另建一个 `FocusManager(root)` 不会共享前者的当前焦点。管理器只借用根，在 UI 线程使用。

## Tab 链怎样生成

`tabChain()` 每次从根重新遍历，遇到不可见节点就跳过整个分支。当前节点必须是已启用且 `isFocusable()` 为真的 `Control`。结果按 `tabIndex()` 升序稳定排序，相同索引保留树中先后顺序。负数也是排序值，不表示退出 Tab 链；要排除一项使用 `focusable(false)`。

```cpp
#include <jewel/core/dispatcher.hpp>
#include <jewel/ui/controls/button.hpp>
#include <jewel/ui/controls/stack.hpp>
#include <jewel/ui/input.hpp>
#include <cassert>

void checkFocus() {
    using namespace jewel;
    Dispatcher ui;
    Ref<Row> root(new Row(ui));
    Ref<Button> save(new Button(ui)), cancel(new Button(ui)), outside(new Button(ui));
    save->tabIndex(2);
    cancel->tabIndex(1);
    root->addAll({save, cancel});
    FocusManager focus(*root);
    auto chain = focus.tabChain();
    assert(chain.size() == 2 && chain.front().get() == cancel.get());
    bool moved = focus.focusNext();
    assert(moved && cancel->isFocused());
    moved = focus.focusPrevious();
    assert(moved && save->isFocused());
    bool accepted = focus.focus(*outside);
    assert(!accepted && focus.focused() == save.get());
    focus.clear();
    root->removeAll();
    assert(!focus.focusNext() && !focus.focused());
}
```

| 方法 | 无当前焦点或当前项不在链中 | 已有焦点 |
| --- | --- | --- |
| `focusNext()` | 选第一项 | 移到下一项，末尾回到第一项 |
| `focusPrevious()` | 选最后一项 | 移到上一项，开头回到最后一项 |
| `focus(widget)` | 检查目标自身和所属根 | 目标无效时返回假，保留原焦点 |
| `clear()` | 无需操作 | 取消焦点，不会自动选择下一项 |

前进和后退在空链上返回假。只有一项时可返回真而仍停留在同一项。直接聚焦不等于查找 Tab 链：它检查目标本身的可见、启用、可聚焦状态和到根的路径。若页面正在折叠或切换，应先确认整个目标分支可见。

## 焦点事件与页面切换

焦点变化时管理器先更新当前目标，再清除旧控件的焦点标记、路由失焦事件，随后设置新控件的标记并路由获焦事件。`FocusEventArgs::focused` 区分两者。祖先收到事件不表示祖先自己获得了焦点，应检查 `source`。重复聚焦同一目标不会再次产生这对事件。

`focused()` 返回借用指针；即使旧控件仍有外部强引用，离开当前根树后查询也会返回空。`tabChain()` 则返回一组强引用，旧列表可能延长已移除控件的寿命，但不能代表最新导航顺序。

切换页面前记录需要恢复的业务键或弱引用，移除旧分支前先 `clear()`。新页挂载后重新查找实例并尝试 `focus`，失败再用 `focusNext()`。直接禁用当前项不等于已经把焦点移给别处。按下普通按钮也不会默认点亮自身的焦点环；命中路径上没有可按下聚焦的目标时，原焦点会被清除。
