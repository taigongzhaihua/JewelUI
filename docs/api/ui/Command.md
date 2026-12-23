# Command：把无参动作放进声明

[公开声明](../../../include/jewel/ui/command.hpp) · [Element](Element.md) · [Button](../controls/Button.md)

`jewel::Command` 包装一个无参数动作。它不包含可用性谓词、路由目标或调度器。调用 `command()` 会在**当前线程**直接执行处理器；需要后台工作时由处理器显式提交给 [Scheduler](../core/Scheduler.md)。

```cpp
#include <jewel/ui/controls/button.hpp>
#include <jewel/ui/command.hpp>
#include <jewel/ui/properties.hpp>
#include <cassert>

void checkCommand() {
    int saves = 0;
    jewel::Command empty;
    empty();
    jewel::Command save([&saves] { ++saves; });
    jewel::Element button = jewel::Button("保存") | jewel::properties::OnCommand << save;
    const auto* action = button.command();
    assert(action && *action);
    (*action)();
    assert(saves == 1);
}
```

`Command{}` 的布尔值为假，调用它无操作。`Element::command()` 返回的是借用指针：未配置时为空；即使指针非空，里面也可能是一份空命令。示例直接调用只验证动作包装，不模拟真实按钮点击，也不会检查按钮禁用状态。

## 应选命令还是事件

- 不依赖事件细节的保存、刷新、打开文件等操作，使用 `OnCommand << save` 或 `OnCommand << [] { /* ... */ }`。已有不可变元素可直接用 `base | OnCommand << save`。控件按最终属性通过 `applyCommand` 决定触发方式；`Widget` 基类不映射命令。
- 需要事件来源、选择下标或当前输入值时，使用对应的 `OnXxx`，签名与控件原有 `onXxx` 一致。例如 `OnClick` 接收 `const RoutedEventArgs&`，`OnActivated` 接收行下标。没有相应方法的控件不接受该事件。列表的 `OnActivated` 直接复用 `Activated` 属性。
- 对按钮而言，非空命令最终安装到点击处理器。不要同时设置命令和 `onClick` 并期待两者顺序执行。若需要先校验再保存，放进同一个动作。下次协调时省略命令或传入 `Command{}`，会恢复快照中的原始回调；快照没有回调时，旧命令不再执行。

```cpp
#include <jewel/ui/controls/chip.hpp>
#include <jewel/ui/properties.hpp>

jewel::Element filterChip(jewel::Button::ClickHandler click,
                          jewel::Chip::ToggleHandler toggle,
                          jewel::Command action) {
    using namespace jewel::properties;
    const auto base = jewel::Chip()
        | Text << "已收藏"
        | OnClick << click
        | OnToggled << toggle;
    return base | OnCommand << action | Variant << "filter";
}
```

同一事件重复声明时只保留最后一个处理器。非空命令优先级与书写顺序无关：上例中 `filter` 让命令接管切换动作，点击处理器仍会执行；若改成 `assist`，命令接管点击。传入空命令可恢复原事件。

回调必须可复制。闭包会随描述或实例保存。上例的局部引用只在函数内使用；作为页面返回值时，不能捕获即将销毁的局部变量。窗口持有按钮时，反向捕获窗口优先用 [WeakRef](../core/Ref.md)，还应在执行时检查窗口是否已关闭。
