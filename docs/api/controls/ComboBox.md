# ComboBox：字符串选项与延迟展开菜单

[公开声明](../../../include/jewel/ui/controls/combo_box.hpp) · [菜单接口](../../../include/jewel/ui/controls/menu.hpp) · [单元测试](../../../tests/unit/ui/combo_box_tests.cpp)

`jewel::ComboBox` 在字段中显示一个字符串选项，展开后用菜单选择。它不是可输入任意文本的编辑器；允许自由文本时使用 `TextBox`。控件自身的 `items` 只保存文字，不含每项独立的图标或业务对象。

```cpp
#include <jewel/core/dispatcher.hpp>
#include <jewel/ui/controls/combo_box.hpp>
#include <jewel/ui/controls/stack.hpp>
#include <jewel/ui/input.hpp>
#include <jewel/ui/layout.hpp>
#include <cassert>
#include <vector>

void checkComboBox() {
    using namespace jewel;
    Dispatcher ui;
    Ref<Column> root(new Column(ui));
    Ref<ComboBox> combo(new ComboBox(ui));
    std::vector<int> userChanges;
    combo->placeholder("请选择")
         .items({"列表", "网格", "紧凑"})
         .onSelectionChanged([&](int index) { userChanges.push_back(index); });
    root->add(combo);
    combo->selectedIndex(1);
    assert(combo->selectedText() == "网格" && userChanges.empty());
    LayoutEngine layout;
    layout.layout(*root, {260, 64});
    InputRouter input(*root);
    assert(input.focus().focus(*combo));
    input.keyDown(KeyCode::Down);
    assert(combo->selectedIndex() == 2 && userChanges == std::vector<int>{2});
    combo->selectedIndex(-1);
    assert(combo->selectedText() == "请选择" && userChanges.size() == 1);
}
```

## 索引和回调边界

`selectedIndex()` 返回当前行下标，未选时 `-1`；`selectedText()` 在未选时返回占位文字，没有占位则为空。`selectedIndex(int)` 会夹到 `[-1, items.size()-1]`；空列表总是 `-1`。更新 `items` 不会自动选中第一项：缩短列表时旧下标只会向新末项收敛，保留 `-1` 的未选状态。若业务按 ID 存储选择，需自行把 ID 转成当前下标。

| 操作 | 是否回调 `onSelectionChanged` |
| --- | --- |
| `selectedIndex`、`SelectedIndexProperty` 或绑定写入 | 否 |
| 替换 `items` 后内部夹取选中值 | 否 |
| 用户在展开菜单选中不同项 | 是，传新下标 |
| 关闭时按上下键选择不同项、Home 或 End | 是，传新下标 |
| 再选当前项或空列表 | 否 |

指针按下会取得焦点；没有选中时，下键从第一项开始，上键从最后一项开始。关闭时按方向键夹在首尾，不回绕。Enter、空格、F4 或 Alt+下键切换展开状态。展开后键盘由菜单处理：方向键移动高亮、回车选中、Escape 收起。没有选项或控件被禁用时不展开。

展开菜单不是 `flyout()` 属性：窗口会在需要时创建当前菜单，避免元素快照把菜单命令错误地复用到其他实例。展开菜单里当前选中项通过 `MenuItem::selected(true)` 标出，以整行着色而不是行首圆点表示，并作为打开时的初始高亮；选择变化后重建菜单会同步移动选中着色。若程序直接 `selectedIndex`，箭头和文字不会模拟用户操作，也不会触发命令。需要对用户选中执行动作可用 `onSelectionChanged` 或声明命令，但不要把程序初始化当成用户提交。
