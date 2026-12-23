# ListItem：一整行可激活内容

[控件概览](../controls.md) · [公开声明](../../../include/jewel/ui/controls/list_item.hpp) · [List](List.md) · [Button](Button.md)

`jewel::ListItem` 是单个“行按钮”。它继承 Button 的点击、空格与 Enter 激活、命令、焦点、禁用状态和视觉反馈，并增加标题、辅助文本、尾部文本、前置内容、选中态和行分隔线。

```cpp
#include <jewel/graphics/svg_document.hpp>
#include <jewel/ui/command.hpp>
#include <jewel/ui/controls/list_item.hpp>
#include <jewel/ui/controls/vector_image.hpp>
#include <jewel/ui/properties.hpp>
#include <utility>

jewel::Element networkRow(jewel::SvgDocument icon) {
    using namespace jewel;
    ListItem item("Wi-Fi");
    item.supportingText("已连接").trailingText("5 GHz").selected(true).showDivider(true);
    item.content(Element(VectorImage(std::move(icon))));
    return std::move(item) | properties::OnCommand << [] {
        // 打开 Wi-Fi 详情
    };
}
```

`ListItem` 自己完成这类行的排版：页面不需要创建三个 `TextBlock` 并手工对齐。标题取自继承的 `Button::text()`；辅助文本显示在标题下方，尾部文本作为行中线右对齐的元数据。三段文字都使用 MD3 规定的字形和基线，不会自动换行，放不下时会在可用区域内裁掉。

## 行结构和尺寸

在普通文本模式下，内容顺序从左至右是前置内容、标题与辅助文本、尾部文本。MD3 左右内边距为 16 DIP，前置内容基准槽为 24 DIP，槽与文字间距为 16 DIP。

| 行配置 | 默认最小高度 | 高度变化 |
| --- | ---: | --- |
| 仅标题 | 56 DIP | 前置内容或标题文字块更高时增大 |
| 有非空 `supportingText()` | 72 DIP | 标题与辅助文字块或前置内容更高时增大 |
| `body()` 自定义整行正文 | 56 DIP | 较高正文可以撑高行 |

普通模式的自然宽度包含前置槽、文字和尾部文本；有限可用宽度下，标题与辅助文本会被压缩并裁切。`trailingText()` 取自然宽度，适合放短值、时间或计数，不提供自带按钮槽。需要开关、复选框等可独立交互的尾部控件，应使用自定义正文布局，或在业务层改用行之外的操作区。

`showDivider(true)` 在行底部内部绘制 1 DIP 分隔线，不额外占用布局高度。MD3 分隔线两端各内缩 16 DIP。设置 `ListItem` 属性会触发对应的测量或重绘；`SelectedProperty`、`ShowDividerProperty` 只影响绘制。

## 前置内容与颜色

`content()` 在普通模式中表示前置槽，只安排唯一的挂载子控件。24 DIP 的图标保持自己的尺寸并在槽内居中；40 DIP 头像会扩大槽位，不会缩成 24 DIP。

前置内容不参与行的指针命中或 Tab 顺序，整行焦点和点击都归 `ListItem`。若前置内容是 `VectorImage`，控件会在绘制前将当前前置色写入 `palette().currentColor`，包含禁用态和选中态。SVG 需使用 `fill="currentColor"` 或 `stroke="currentColor"`；写死颜色和调色板 `tint()` 不受此逻辑替换。其他前置元素不会自动改色。

## 选中是声明，不是 ListItem 的选择策略

`selected(bool)` 只切换选中视觉，不切换状态，也不调用专门的选中回调。点击仍走 Button 的命令和 `onClick`，不会自动改变 `selected()`。页面或 [List](List.md) 决定单选、多选、互斥和是否允许清空。

在 MD3 中，选中行使用 `secondary-container` 整行背景和 `on-secondary-container` 文字；未选中行没有背景填充。禁用文字和前置图标使用 38% 不透明度。程序设置属性、绑定写入和点击处理都仅限 UI 线程。

## 整行自定义正文

调用 `body(Element)` 后进入整行正文模式：

```cpp
#include <jewel/ui/controls/border.hpp>
#include <jewel/ui/controls/list_item.hpp>

jewel::Element tallRow() {
    using namespace jewel;
    return Element(ListItem().body(Element(Border().minHeight(88.0f))));
}
```

正文铺满该行的内容槽，行外观只保留容器、选中背景、悬停/按下反馈、焦点反馈和可选分隔线。标题、辅助文本和尾部文本在此模式下不绘制，即使它们已经设置。正文短于 56 DIP 时仍保留 56 DIP 的最小触控高度。

自定义正文是一个整体行的呈现层，不是嵌套的第二个交互单元。挂载时 ListItem 会递归关闭正文子树的命中和控件焦点；点击、键盘和命令仍属于整行。要创建可分别操作的子控件，应拆成多个 ListItem 或使用其他布局，而不是在正文中放多个希望各自接收输入的按钮。

ListItem 直接使用时，页面负责绑定 `selected`；放进 [List](List.md) 时，列表会注入选中值、激活命令以及除末行外的分隔线。推荐让 List 的 `onActivated(index)` 统一处理选择动作，避免行自身的点击命令被列表注入的命令替换。
