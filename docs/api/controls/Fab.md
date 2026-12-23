# Fab：悬浮操作按钮

[控件概览](../controls.md) · [公开声明](../../../include/jewel/ui/controls/fab.hpp) · [Button](Button.md) · [IconButton](IconButton.md)

`jewel::Fab` 是页面中一个突出的主操作。它继承 Button 的点击、空格/Enter 激活、命令、焦点、禁用和路由事件语义；图标由内容子元素提供，可选标签由 Button 的文本属性提供。

```cpp
#include <jewel/graphics/svg_document.hpp>
#include <jewel/ui/command.hpp>
#include <jewel/ui/controls/fab.hpp>
#include <jewel/ui/controls/vector_image.hpp>
#include <jewel/ui/properties.hpp>
#include <utility>

jewel::Element composeButton(jewel::SvgDocument icon) {
    using namespace jewel;
    Fab action(Element(VectorImage(std::move(icon))), "撰写");
    action.variant("primary");
    return std::move(action) | properties::OnCommand << [] {
        // 打开新建编辑器
    };
}
```

FAB 固定表现为图标、标签或二者的组合。`Fab(icon, label)` 创建带两者的扩展按钮；`Fab(label)` 创建只有标签的扩展按钮；`Fab(icon)` 默认创建普通方形按钮。普通按钮的图标槽位会居中排列，不会保留图标标签的文字布局。

## MD3 尺寸与形态

| `style::FabSize` | 期望尺寸 | 图标槽 | 圆角 |
| --- | --- | --- | --- |
| `Small` | 40×40 DIP | 24×24 DIP | Medium，约 12 DIP |
| `Regular` | 56×56 DIP，默认 | 24×24 DIP | Large，约 16 DIP |
| `Large` | 96×96 DIP | 36×36 DIP | ExtraLarge，约 28 DIP |
| `Extended` | 高 56、宽度至少 80 DIP | 24×24 DIP | Large，约 16 DIP |

这里的实际圆角来自当前主题的 MD3 形状令牌，主题可以覆盖数值。非空 `label()` 会优先让控件按扩展形态排版，即使 `size()` 保存的是 `Small`；因此 `size()` 返回声明值，不一定等于当前视觉形态。清空标签后恢复该尺寸的普通布局。扩展按钮按标签自然宽度增长，但会受父布局的可用宽度限制；长标签使用单行省略。

扩展布局使用 16 DIP 左内边距、20 DIP 右内边距、图标与标签间距 12 DIP。有图标时它占 24 DIP 槽，标签组与槽在剩余空间中居中；无图标时标签仍可单独构成最小 80 DIP 的扩展 FAB。

## 配色、图标和反馈

MD3 识别的 `variant()` 值是 `"primary"`、`"secondary"`、`"tertiary"` 和 `"surface"`。名称按精确字符串匹配；空值、默认值、大小写不同或未知名称都落回 primary。

| `variant()` | 容器 | 图标与标签 |
| --- | --- | --- |
| `"primary"` 或未知名称 | `primary-container` | `on-primary-container` |
| `"secondary"` | `secondary-container` | `on-secondary-container` |
| `"tertiary"` | `tertiary-container` | `on-tertiary-container` |
| `"surface"` | `surface-container-high` | `primary` |

容器、阴影、状态层、水波纹、焦点环和标签由外观实现绘制。静止时使用 Level 3 阴影，悬停升到 Level 4，按下时回到 Level 3。禁用时容器采用 `on-surface` 12%，内容采用 38%，并移除阴影、状态层和焦点环。

内容节点不参与按钮的命中和 Tab 序列；指针、焦点和命令归 FAB。若内容是直接子控件 `VectorImage`，FAB 会把当前前景色写入 `currentColor`，包含禁用态。图标使用 `fill="currentColor"` 或 `stroke="currentColor"` 才会跟随；其他子控件不会自动换色。

普通方形 FAB 忽略内容元素测得的原始尺寸，始终把直接子元素安排进对应图标槽；Large 的 36 DIP 槽可以让 24 DIP SVG 按可用框放大。若图标内容不能伸缩，应改用 IconButton 或显式布局的 Button。

## 属性与声明式使用

`Fab::SizeProperty` 控制尺寸并触发重新测量；标签复用 `Button::TextProperty`，配色复用 `Button::VariantProperty`。`label(std::string)` 只改标签，不调用点击回调；运行时改变标签、尺寸或内容后会按属性失效类型完成重测量或重绘。

`OnCommand << action` 的执行时机、禁用行为和 `onClick` 与 Button 一致。FAB 不保存业务状态，也没有独立切换语义；需要选中态时应使用 IconButton 或把业务状态保存在模型中。所有属性更新、布局和交互均限 UI 线程。
