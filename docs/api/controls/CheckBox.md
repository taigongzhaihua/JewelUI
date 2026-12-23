# CheckBox：两态、三态与切换通知

[公开声明](../../../include/jewel/ui/controls/check_box.hpp) · [Control 状态](../ui/Control.md) · [单元测试](../../../tests/unit/ui/controls_tests.cpp)

复选框表示独立选项，可以取消之前的选择。整行都可点击；它默认不因指针按下获取键盘焦点。按空格或回车前先用 Tab 或程序化焦点进入。

```cpp
#include <jewel/ui/controls/check_box.hpp>
#include <cassert>
#include <vector>

void checkCheckBox() {
    using CheckBox = jewel::CheckBox;
    CheckBox box("接收更新");
    std::vector<CheckBox::CheckState> changes;
    box.onToggled([&](CheckBox::CheckState value) { changes.push_back(value); });
    box.toggle();
    assert(box.isChecked() && changes.size() == 1);
    box.isThreeState(true).toggle();
    assert(box.checkState() == CheckBox::CheckState::Indeterminate);
    assert(changes.back() == CheckBox::CheckState::Indeterminate);
    const auto count = changes.size();
    box.checkState(CheckBox::CheckState::Checked);
    assert(box.isChecked() && changes.size() == count);
    box.toggle();
    assert(box.checkState() == CheckBox::CheckState::Indeterminate);
    box.toggle();
    assert(box.checkState() == CheckBox::CheckState::Unchecked);
}
```

## 写入路径

| 调用 | 勾选状态 | `onToggled` |
| --- | --- | --- |
| `checkState(value)`、属性绑定写入 | 设为给定状态 | 不调用 |
| `toggle()` | 按当前态和 `isThreeState()` 走下一态 | 状态切换后调用一次 |
| 用户点击、空格或回车 | 与 `toggle()` 相同 | 状态切换后调用一次 |
| 禁用时的输入 | 保持不变 | 不调用 |

两态循环 `Unchecked ↔ Checked`。开启三态后为 `Unchecked → Checked → Indeterminate → Unchecked`。不确定态表示下级选项并不一致；用户从它切换时落到未勾选，而不是模拟第三次人工开关。程序可以在 `isThreeState(false)` 时设置 `Indeterminate`；下一次用户切换仍回到 `Unchecked`。`isChecked()` 仅对 `Checked` 返回真，不确定态不算选中；外观上不确定态使用填满方框加横线标记，即使 `checked` 为假也显示标记。Everyday 的对勾略小于 16 DIP 方框，以保持边距。

### 声明式使用

可通过 `CheckBox::TextProperty`、`CheckStateProperty` 和 `IsThreeStateProperty` 携带声明值，`onToggled` 是行为回调。把该回调捕获的状态对象保持得足够久，尤其避免捕获短生命周期局部变量。绑定状态后由模型同步选中，不要在模型写入时再把绑定回调误当成用户操作事件。

`CommonState`、`FocusState` 和 `CheckState` 是并行的模板状态组；悬停、焦点和勾选可同时成立。方框、标签、状态层和动效由当前设计包负责，不要用修改 `foreground` 的方式模拟状态。点击后不自动聚焦是有意设计：需要键盘操作时使用 Tab 或 `FocusManager::focus`。
