# Button：激活、命令与外观

[控件概览](../controls.md) · [声明](../../../include/jewel/ui/controls/button.hpp) · [模板示例](../../../samples/custom_button_template/main.cpp)

`jewel::Button` 继承 `ContentControl`，用于即时操作，不保存开关状态。需要可保持的按下状态时选 `ToggleButton`；需要主动作和下拉菜单时选 `SplitButton`。构造、修改与点击处理均在 UI 线程。

## 声明式与实例式

```cpp
#include <jewel/ui/controls/button.hpp>
#include <jewel/ui/command.hpp>
#include <jewel/ui/properties.hpp>

jewel::Element saveButton(jewel::Command save) {
    return jewel::Button("保存") | jewel::properties::Variant << "outlined"
        | jewel::properties::OnCommand << save;
}

jewel::Ref<jewel::Button> retryButton(jewel::Button::ClickHandler retry) {
    auto button = jewel::Ref<jewel::Button>(new jewel::Button("重试"));
    button->onClick(std::move(retry));
    return button;
}
```

第一个函数返回描述。需要界面可以重建且只关注“执行保存”时，传入无参 `Command` 即可。第二个返回现成实例，适合在请求过程中直接修改标签或可用性。挂载实例用 `window.content(button)`；不要另建一个相同文字的按钮后期待它共享状态。

| 构造方式 | 用途 |
| --- | --- |
| `Button()` | 空按钮，稍后用属性设置文本或内容 |
| `explicit Button(std::string text)` | 采用设计包的排版绘制文字 |
| `explicit Button(Element content)` | 挂载自定义内容，适合组合图标和标签 |
| `explicit Button(Dispatcher& dispatcher)` | 指定调度器构造空按钮；不会把后续调用自动转到该线程 |

## 属性与状态

`text(std::string)`、`variant(std::string)`、`onClick(ClickHandler)` 都返回 `Button&`，可连续调用。`text()` 和 `variant()` 返回内部字符串的常量引用，需要保存旧值时应复制。

| 属性 | 空值语义 | 典型变化 |
| --- | --- | --- |
| `Button::TextProperty` | 空串不绘制标签 | 与 `Property<std::string>` 单向绑定，让“保存”随请求状态变为“保存中” |
| `Button::VariantProperty` | 使用设计包默认样式 | MD3 包提供 `tonal`、`outlined`、`text`、`elevated` 等。切换样式可能改变内边距，触发重新测量和绘制 |

`commonState()` 的 `Normal`、`PointerOver`、`Pressed` 互斥，`focusState()` 独立。悬停时可以同时有键盘焦点；不要通过 `Pressed` 判断操作是否提交。`Button::typeTag()` 是静态类型标识，实例 `typeId()` 返回相同标识，可用于模板注册。

## 点击契约

`ClickHandler` 是 `std::function<void(const RoutedEventArgs&)>`。`onClick` 替换上一个处理器，不是追加订阅；传空函数清除。按钮挂载时，非空声明命令也通过该槽执行，不要同时配置两者期待双重通知。

`performClick()` 是公开的虚函数。禁用时直接返回；启用时以当前按钮作为 `source` 和 `target`，按 `RoutingPhase::Target` 调用处理器，随后执行激活逻辑（例如打开附加浮层）。键盘聚焦后按 Enter 或空格也走这一路径。不要在点击处理器里再调用自身 `performClick()`。

处理器保存在按钮中。若处理器又持有按钮或其所有者的强引用，可能构成循环。页面可能早于回调释放时用弱引用，操作窗口前还要检查 `isClosed()`。参见[完整应用](../guides/editor.md)。
