# WindowOptions：选择尺寸、装饰和输入行为

[Window](Window.md) · [配置声明](../../../include/jewel/ui/window_options.hpp) · [模式与能力](../../../include/jewel/ui/window_mode.hpp)

`jewel::WindowOptions` 是传给 `Window` 构造函数的值。修改传入前的原变量不会重新配置已创建的窗口。尺寸、位置均用 DIP。窗口客户区不含系统标题栏和边框。

## 尺寸与初始内容

| 字段 | 默认 | 说明 |
| --- | --- | --- |
| `title` | `"JewelUI"` | UTF-8 标题；自绘标题栏需要自行显示标题 |
| `width`、`height` | 960、640 | 客户区初始宽、高；运行时用 `resize` |
| `minWidth`、`minHeight` | 320、240 | 最小客户区尺寸。小型工具窗应同时检查这两个值 |
| `resizable` | `true` | 允许用户调整大小；没有缩放边框的模式不能靠它恢复边框 |
| `position` | 空 | 可选屏幕坐标，指定时优先于居中，系统按工作区约束位置 |
| `centered` | `true` | 未给出位置时首次居中 |
| `sizeToContent` | `false` | 按内容测量初始尺寸。可配合 `prepare()` 在显示前读取尺寸 |
| `maxWidth`、`maxHeight` | 0、0 | 按内容测量时的上限；0 表示使用工作区对应维度，不是零尺寸 |
| `content` | 空 `Element` | 可在构造前提供声明。需要挂载现成对象时改用 `window.content(view)` |

## 装饰

`mode` 默认为 `WindowMode::Normal`。需要自绘标题但保留边缘缩放时用 `TitleBarless`，完全无框且不用边缘缩放用 `Borderless`。`ToolWindow` 是短标题栏工具窗，`Popup` 是弹出窗，两者都不进入任务栏。**模式不决定归属**，有无所有者由 `owner` 决定。

| 字段 | 默认 | 可选值及能力检查 |
| --- | --- | --- |
| `corner` | `WindowCornerPreference::Default` | `Square`、`Round`、`Small`；检查 `cornerPreference` |
| `backdrop` | `WindowBackdrop::None` | `Mica`、`Acrylic`、`Tabbed`；检查 `backdrop` |
| `borderColor` | 空 | `optional<Color>`，为空跟随系统；检查 `borderColor` |
| `darkTitleBar` | `false` | 深色系统标题栏；检查 `darkTitleBar`，自绘标题不自动变化 |

上表的检查字段来自 `window.capabilities()`。平台不支持时保留可读的内容背景与边界，不依赖系统材质传达选中或错误状态。

## 所有者与输入

| 字段 | 默认 | 非默认时的影响 |
| --- | --- | --- |
| `owner` | `nullptr` | 借用所有者指针，保持在其上层，随其结束，不计入最后一个主窗口。所有者须活得更久 |
| `activatesOnShow` | `true` | 设为 `false` 保留原窗口键盘焦点；不代表鼠标穿透 |
| `ignoresPointer` | `false` | 设为 `true` 让指针继续命中下方内容；不适合交互菜单 |
| `dismissOnEscape` | `false` | 设为 `true` 允许 Esc 关闭；不激活的浮层不能假定自动收到键盘输入 |
| `transparent` | `false` | 逐像素透明，由内容绘制阴影和圆角。读回成本较高，优先用于小型浮层 |

```cpp
#include <jewel/ui/window.hpp>

jewel::WindowOptions inspectorOptions(const jewel::Window& owner) {
    jewel::WindowOptions o;
    o.title = "属性";
    o.mode = jewel::WindowMode::ToolWindow;
    o.owner = &owner;
    o.width = 360.0f;
    o.height = 420.0f;
    o.activatesOnShow = false;
    return o;
}
```

此工具窗出现时不会打断主窗口输入，但仍能接收点击。只要显示提示且需要相对锚点摆放时，优先使用 [Popup](../window.md)，不要手动维护所有者移动、工作区边界和内容测量。
