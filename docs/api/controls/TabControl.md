# TabControl：标签切换与页面实例保活

[公开声明](../../../include/jewel/ui/controls/tab_control.hpp) · [TabItem](../../../include/jewel/ui/controls/tab_item.hpp) · [单元测试](../../../tests/unit/ui/tab_control_tests.cpp)

`TabControl` 让 `TabItem` 定义标签标题和对应页面；页面不是标签项的视觉子控件，而是由选项卡内部页面宿主持有。只在一组并列页面中需要保留已编辑状态、滚动位置或子组件资源时使用此控件。

```cpp
#include <jewel/ui/controls/tab_control.hpp>
#include <jewel/ui/controls/tab_item.hpp>
#include <jewel/ui/controls/text_block.hpp>
#include <jewel/ui/properties.hpp>
#include <cassert>

void checkTabDeclaration() {
    using namespace jewel;
    TabItem overview("概览");
    overview.page(Element(TextBlock("只读摘要")));
    TabItem details("详情");
    details.page(Element(TextBlock("配置内容")));
    Element tabs = Element(TabControl().children({
        Element(overview) | properties::Key << "overview",
        Element(details) | properties::Key << "details"
    }));
    assert(tabs.children().size() == 2);
    assert(tabs.children()[0].key() == "overview");
    assert(tabs.children()[1].key() == "details");
}
```

页面切换和焦点只在标签项挂载进 `TabControl` 后生效。要在运行的界面观察选中状态，应由 `Window`、页面根 `Component` 等宿主协调这份 `Element`，不能把声明原型当成当前控件实例。

## 选择状态

`selectedIndex()` 和 `selectedItem()` 是只读快照查询；没有可用标签时前者为 `-1`、后者为空。`itemCount()` 只统计直接作为标签条子项的 `TabItem`，`itemAt(i)` 越界返回空指针。非 `TabItem` 的直接子项不计入标签。

写 `selectedIndex(value)` 是程序更新，不调用 `onSelectionChanged`。实际项挂载前到达的请求会暂存，待协调后应用；之后会夹到最近的可用标签。有可用标签时始终选中一个，没有标签或所有标签禁用时为 `-1`。声明式属性可用 `SelectedIndexProperty` 或绑定接入。

用户点击启用的标签，或使用左右、上下方向键、Home、End 移动后，只有选择实际变化才回调新下标。指针点击不把键盘焦点交给标签。Enter/空格是在焦点位于标签项时激活当前项；Tab 从选中的标签离开标签条，继续进入页面内控件。

## 页面挂载和销毁时机

首次选中某页时，它才在页面宿主里挂载。切到其他标签时，旧页隐藏但保留实例，因此再次切回可保留控件状态。该页关联的 `TabItem` 被移除，或其 `page(Element)` 改成不同描述时，旧页面子树才卸载并重新协调。给标签和页面内动态节点稳定 key，可避免无关重建。

这意味着切换标签不等于页面卸载：不要在每次 `onSelectionChanged` 都假定旧页销毁并释放整个页面状态；若页面应在离开时停止网络或动画，在页面组件中根据可见状态主动暂停。若页面本身可能不再使用，及时移除对应标签，使框架释放其页面槽。
