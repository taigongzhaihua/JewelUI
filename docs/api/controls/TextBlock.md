# TextBlock：可选择布局策略的文本展示

[公开声明](../../../include/jewel/ui/controls/text_block.hpp) · [TextBox 编辑器](TextBox.md) · [文本排版接口](../../../include/jewel/text/text_layout.hpp)

`jewel::TextBlock` 将 UTF-8 字符串变成可测量、可绘制的文本。它不响应指针、不接受焦点；交互文字请使用链接或按钮控件。空字符串不绘制文本，但外部的边距和容器仍按各自布局规则工作。

```cpp
#include <jewel/core/dispatcher.hpp>
#include <jewel/ui/controls/text_block.hpp>
#include <jewel/ui/layout.hpp>
#include <cassert>

void checkTextBlock() {
    using namespace jewel;
    Dispatcher ui;
    Ref<TextBlock> title(new TextBlock(ui));
    title->text("项目说明")
         .typeScale(style::TypeScale::TitleLarge)
         .wrapping(TextWrapping::Wrap)
         .maxLines(2)
         .trimming(TextTrimming::CharacterEllipsis)
         .alignment(TextAlignment::Start);
    LayoutEngine layout;
    auto result = layout.layout(*title, {240, 80});
    assert(result.isValid() && title->text() == "项目说明");
    const auto oldVersion = title->measureVersion();
    title->letterSpacing(0.5f);
    assert(title->measureVersion() > oldVersion);
}
```

## 字体如何决定

默认字号阶梯是 `style::TypeScale::BodyMedium`。`typeScale` 选择主题里的字体令牌；显式 `font(Font)` 覆盖完整字体，之后 `fontFamily`、`fontSize`、`fontWeight`、`fontStyle` 再逐项合并。单独设置 `foreground(Brush)` 只改变文字画刷；空画刷表示回到主题前景色，不等同于透明文字。颜色和具体字号会随着当前设计包改变。

`lineHeight(float)` 是相对字号的倍数；`letterSpacing(float)` 是字符簇推进量，以 DIP 计。未设置的值由字号令牌提供。所有这些都可能改变排版宽高，因此会请求重新测量。

## 折行、截断和行数

| 配置 | 作用 |
| --- | --- |
| `wrapping(TextWrapping::Wrap)` | 按父级提供的宽度折行；默认行为 |
| `wrapping(TextWrapping::NoWrap)` | 保持单行，不因窄容器自动换行 |
| `maxLines(n)` | 最多布局 n 行；`0` 表示不限，超出行被移除 |
| `trimming(TextTrimming::CharacterEllipsis)` | 按字符截断并追加省略号 |
| `trimming(TextTrimming::WordEllipsis)` | 按单词截断并追加省略号 |
| `alignment(TextAlignment::Center)` | 行内对齐，不会把控件本身移到容器中央 |

测量发生在父约束下。父级无界宽度时，`Wrap` 没有有限宽度可用于折行；应在容器或网格中给它可用宽度。`TextBlock::textLayout()` 是最近一次测量结果，初次布局前为空；不要把它当成每次 setter 后立即更新的同步结果。

`decorations({...})` 接收按绘制顺序应用的装饰线，例如下划线。改字体或内容后布局缓存失效。需要选择文字、显示光标或接受输入法时改用 [TextBox](TextBox.md)，而不是给只读展示块安装点击处理。
