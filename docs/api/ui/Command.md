# Command：把无参动作放进声明

[公开声明](../../../include/jewel/ui/command.hpp) · [Element](Element.md) · [Button](../controls/Button.md)

`jewel::Command` 包装一个无参数动作。它不包含可用性谓词、路由目标或调度器。调用 `command()` 会在**当前线程**直接执行处理器；需要后台工作时由处理器显式提交给 [Scheduler](../core/Scheduler.md)。

```cpp
#include <jewel/ui/controls/button.hpp>
#include <jewel/ui/command.hpp>
#include <cassert>

void checkCommand() {
    int saves = 0;
    jewel::Command empty;
    empty();
    jewel::Command save([&saves] { ++saves; });
    jewel::Element button = jewel::Element(jewel::Button("保存")).withCommand(save);
    const auto* action = button.command();
    assert(action && *action);
    (*action)();
    assert(saves == 1);
}
```

`Command{}` 的布尔值为假，调用它无操作。`Element::command()` 返回的是借用指针：未配置时为空；即使指针非空，里面也可能是一份空命令。示例直接调用只验证动作包装，不模拟真实按钮点击，也不会检查按钮禁用状态。

## 应选命令还是事件

- 不依赖事件细节的保存、刷新、打开文件等操作，使用 `withCommand`。控件挂载后如何触发由对应控件的 `applyCommand` 决定；`Widget` 基类默认不执行任何映射。
- 需要按键、事件来源、选择下标或当前输入值时，优先使用控件的强类型回调。例如 `Button::onClick` 接收 `RoutedEventArgs`，`List::onActivated` 接收行下标。
- 对按钮而言，非空命令最终安装到点击处理器。不要同时设置命令和 `onClick` 并期待两者顺序执行。若需要先校验再保存，放进同一个动作。下次协调时省略命令或传入 `Command{}`，会恢复快照中的原始回调；快照没有回调时，旧命令不再执行。

命令的闭包会随描述或实例保存。上例的局部引用只在函数内使用；作为页面返回值时，不能捕获即将销毁的局部变量。窗口持有按钮时，反向捕获窗口优先用 [WeakRef](../core/Ref.md)，还应在执行时检查窗口是否已关闭。
