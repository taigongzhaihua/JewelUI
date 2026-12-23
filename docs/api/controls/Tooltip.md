# Tooltip：悬停或聚焦提示

[控件概览](../controls.md) · [提示控件声明](../../../include/jewel/ui/controls/tooltip.hpp) · [TooltipService](../../../include/jewel/ui/tooltip_service.hpp)

`jewel::Tooltip` 是实际绘制的提示条内容：一段单行或受外观宽度限制的文字、容器、阴影和留白。它不计时，也不自行决定何时显示。应用通常不直接把 Tooltip 放进页面，而是通过 `TooltipService::attach()` 给普通控件附加提示配置。

```cpp
#include <jewel/ui/controls/button.hpp>
#include <jewel/ui/element.hpp>
#include <jewel/ui/popup.hpp>
#include <jewel/ui/tooltip_service.hpp>

jewel::Element removeButton() {
    using namespace jewel;
    return TooltipService::attach(
        Element(Button("删除")),
        TooltipOptions{
            .text = "删除所选项目",
            .placement = PopupPlacement::Above,
            .trigger = TooltipTrigger::HoverOrFocus,
        });
}
```

`attach(Element, options)` 返回带附加属性的新元素，原元素描述不会被原地修改。已挂载控件可使用 `TooltipService::attach(Widget&, options)`。也可以只调用 `Widget::tooltip(text)`；服务会使用默认位置、触发方式、延迟和间距。

等待中的同一锚点保留原显示截止时间。到点时服务重新检查控件是否仍在该窗口内、触发方式是否匹配，并读取最新文字和显示时长。更改 `showDelay` 不会重新启动本次等待。

仅在紧凑导航栏的一级普通条目上，提示首行为导航名称，下一行是用户配置的正文。没有正文时只显示名称。展开后只显示用户正文。自动提示不会改写正文绑定；显式设置的位置、间距和窗口约束优先于窄栏默认值。

## 显示与收起

默认配置为：

| 项目 | 默认值 |
| --- | --- |
| `placement` | `Below` |
| `trigger` | `Hover` |
| `showDelay` | 600 ms |
| `duration` | 0，持续显示直到被收起 |
| `gap` | 6 DIP |
| `constrainToOwner` | `false`，按屏幕工作区摆放；`true` 时限制在归属窗口客户区内 |

`TooltipTrigger` 是位掩码，可选 `Hover`、`Focus` 或 `HoverOrFocus`。悬停与焦点变化会先等待 `showDelay`；0 表示立即显示。悬停优先于焦点。服务寻找悬停或聚焦节点祖先上最近的有效提示配置，因此可以把提示文字附在复合控件或容器的外层。

应用整个 `TooltipService` 同时只显示一条提示。显示另一条会先收起其他窗口中的提示。鼠标按下、滚轮、按键、打开菜单或对话框会显式收起；被抑制的锚点在离开当前悬停或焦点前不会再次自动弹出。显示时长大于 0 时，到时自动收起；窗口隐藏或关闭也会收起。

`Application::tooltipService()` 提供应用级服务，普通 Window 会自动连接输入和帧计时。独立显示流程可直接调用 `show(window, anchor, options)`、`hide(window)` 或 `hideAll()`；`anchor` 必须属于该未关闭的窗口，空文字不会显示。负延迟、负持续时间和负间距按 0 处理。

## 内容控件与布局

直接构造 `Tooltip("说明")` 时，文本写入 `Tooltip::TextKey` 并使测量失效。Tooltip 不可聚焦，也不接收指针；它只负责呈现文字。

提示可受可用宽度约束，但不会作为普通页面中的可换行控件使用。其期望尺寸包含 MD3 的文字内边距和阴影预留空间；`visualInset()` 返回浮层要扣除的四边阴影留白，确保卡片主体落在锚点与 `gap` 所设定的位置。不要手工将 Tooltip 放入重叠层来代替服务。

提示文字应简短，不能替代可访问名称、按钮标签或表单验证错误。附加属性与控件挂载后更新都仅限 UI 线程。
