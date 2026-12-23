# Tooltip：悬停或聚焦提示

[控件概览](../controls.md) · [提示控件声明](../../../include/jewel/ui/controls/tooltip.hpp) · [TooltipService](../../../include/jewel/ui/tooltip_service.hpp)

`jewel::Tooltip` 只负责绘制提示条，计时和显示由 `TooltipService` 管理。推荐在目标控件的[属性管道](../ui/Element.md)中按需声明附加属性。只需要默认悬停提示时，设置 `TooltipService::Text` 即可。

```cpp
#include <jewel/ui/controls/button.hpp>
#include <jewel/ui/properties.hpp>
#include <jewel/ui/tooltip_service.hpp>

jewel::Element removeButton() {
    using namespace jewel;
    using namespace jewel::properties;
    return Button()
        | Text << "删除"
        | TooltipService::Text << "删除所选项目"
        | TooltipService::Placement << PopupPlacement::Above
        | TooltipService::Trigger << TooltipTrigger::HoverOrFocus;
}
```

动态值可用 `TooltipService::Text << binding`。短名和完整的 `TooltipService::TextProperty` 是同一个描述符，已有 `Element` 可直接用 `element | TooltipService::Text << binding`，已挂载控件可用 `setProperty` 单独更新。`TooltipService::attach` 是批量写入接口，会显式设置全部七个附加属性，包括 `TooltipOptions` 中未指定的默认值。若要保留其他配置或让宿主提供默认值，请只设置需要的键。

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

直接构造 `Tooltip("说明")` 时，文本写入 `Tooltip::TextProperty` 并使测量失效。Tooltip 不可聚焦，也不接收指针；它只负责呈现文字。

提示可受可用宽度约束，但不会作为普通页面中的可换行控件使用。其期望尺寸包含 MD3 的文字内边距和阴影预留空间；`visualInset()` 返回浮层要扣除的四边阴影留白，确保卡片主体落在锚点与 `gap` 所设定的位置。不要手工将 Tooltip 放入重叠层来代替服务。

提示文字应简短，不能替代可访问名称、按钮标签或表单验证错误。附加属性与控件挂载后更新都仅限 UI 线程。
