# RadioButton：按树结构互斥选择

[公开声明](../../../include/jewel/ui/controls/radio_button.hpp) · [焦点链](../ui/FocusManager.md) · [单元测试](../../../tests/unit/ui/controls_tests.cpp)

单选按钮表达同一选项组中只允许一个值。初始时允许组内无选项，但用户不能把一个已选项再次点成空选。点击项不会默认抢键盘焦点；用 Tab 进入后，方向键也会带着选择和焦点一起移动。

```cpp
#include <jewel/core/dispatcher.hpp>
#include <jewel/ui/controls/radio_button.hpp>
#include <jewel/ui/controls/stack.hpp>
#include <cassert>

void checkRadioButtons() {
    using namespace jewel;
    Dispatcher ui;
    Ref<Column> group(new Column(ui));
    Ref<RadioButton> compact(new RadioButton("紧凑"));
    Ref<RadioButton> comfortable(new RadioButton("舒适"));
    group->add(compact).add(comfortable);
    int notifications = 0;
    comfortable->onChecked([&] { ++notifications; });
    compact->select();
    assert(compact->isChecked() && !comfortable->isChecked());
    comfortable->select();
    assert(!compact->isChecked() && comfortable->isChecked() && notifications == 1);
    comfortable->select();
    assert(comfortable->isChecked() && notifications == 1);
    compact->checked(true);
    assert(compact->isChecked() && !comfortable->isChecked() && notifications == 1);
}
```

## 分组规则是控件树的一部分

- 空 `groupName()`：只与**同一父控件的直接子单选按钮**成组。嵌套在不同 `Column` 中的项互不影响。
- 非空 `groupName()`：从当前树根收集同名单选按钮，可跨越不同容器。
- 尚未挂入树的无名单选按钮没有兄弟可选，只与自己成组。
- 移动控件、改变分组名后，下一次选择按最新父链重新计算组。

不要用一个界面上的列表全局位置来推断无名组；分组依据是控件父链，不是像素距离。

## 选中通知和键盘

`checked(bool)` 是程序化写入：写 `true` 同样会取消组内其他项，但不调用 `onChecked`；写 `false` 只取消自身。`select()` 是激活操作：只有状态从未选转为选中才调用回调，重复激活当前项无效果。绑定 `IsCheckedProperty` 时，这个程序写入语义有助于避免回写循环。

获得焦点后，空格和回车选中当前项；上下或左右选择相邻项，顺序按树中的声明遍历，并在末端回绕。改变分组名可能让新组的已选状态需要互斥整理。若一个业务需要清除现有选择，不适合使用单选按钮；使用可取消的复选框或显式“无”选项。
