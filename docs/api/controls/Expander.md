# Expander：可展开容器

[控件概览](../controls.md) · [公开声明](../../../include/jewel/ui/controls/expander.hpp) · [布局引擎](../ui/LayoutEngine.md)

`jewel::Expander` 将一行可点击标题与可折叠内容区组合成一个控件。标题文字由控件排版，内容可以是任意 `Element`，挂载在内部 `PageHost` 槽里；收起只折叠内容宿主，不会卸载内容，滚动位置、输入状态与子控件身份在再次展开时保留。

```cpp
#include <jewel/ui/controls/expander.hpp>
#include <jewel/ui/controls/text_block.hpp>
#include <jewel/ui/element.hpp>

jewel::Element advancedSection() {
    using namespace jewel;
    Expander expander("高级设置", Element(TextBlock("这里是可折叠的详细内容。")));
    expander.isExpanded(false)
        .expandDirection(ExpanderExpandDirection::Down)
        .onExpandedChanged([](bool expanded) {
            (void)expanded;
        });
    return Element(expander);
}
```

## 展开状态与方向

| 成员 | 说明 |
| --- | --- |
| `header(string)` / `HeaderProperty` | 标题文字；空字符串表示不画标题 |
| `content(Element)` / `ContentProperty` | 内容根元素；空元素表示没有内容 |
| `isExpanded(bool)` / `IsExpandedProperty` | 展开状态，默认收起；程序化写入不回调 |
| `expandDirection()` / `ExpandDirectionProperty` | `ExpanderExpandDirection::Down`（默认，标题在上）或 `Up`（标题贴底、内容向上展开） |
| `toggle()` / `onExpandedChanged(bool)` | 与用户操作等价地切换，并调用状态变化回调 |

`onExpandedChanged(bool)` 只在用户点击标题栏、聚焦后按空格/回车或调用 `toggle()` 改变状态时调用，参数是新状态。`isExpanded(bool)` 和 `IsExpandedProperty` 是程序化同步，不触发回调。回调随 `ExpanderPayload` 穿过 `Element` 快照；`OnCommand << action` 会把声明式命令接到用户切换上。

## 布局与动画

标题行默认高 56 DIP，内容区四边留 16 DIP；展开后的高度是标题高加上内容高与上下留白。`Down` 时内容锚定在标题下方，`Up` 时锚定在标题上方并贴住控件底边；控件启用边界裁剪，动画期间内容不会溢出控件。

展开进度由 0..1 的动画驱动：打开使用 `StandardDecelerate`，收起使用 `StandardAccelerate`；没有动画时钟或 `motionScale() == 0` 时直接落到终值。内容宿主在进度大于 0 时激活，完全收起时折叠并清除落在其中的焦点。

## 输入与禁用

控件可聚焦但不因点击标题自动获焦。指针只有在标题栏区域按下并在同一区域松开才切换展开状态，内容区子控件保持自己的命中与键盘语义。悬停、按下与焦点状态分别维护；禁用时清除悬停/按下、吞掉指针与键盘事件，并清除本树中的焦点。

## 样式与生命周期

默认 MD3 外观使用 `SurfaceContainerLow` 容器、1 DIP `OutlineVariant` 边框与 `ShapeScale::Medium` 圆角；标题使用 `TitleMedium`（`OnSurface`，单行省略），右侧 24 DIP 描边 chevron 随进度旋转；展开时在标题与内容之间画 1 DIP `OutlineVariant` 分隔线。标题状态层、水波纹与 3.5 DIP 焦点环复用 `InteractionFeedback`，禁用时容器 4%、边框 12%、内容 38% 的 `OnSurface`。

`header`、`content`、`isExpanded` 与 `expandDirection` 更新会触发对应的布局或绘制失效；替换内容会释放旧槽并挂载新内容。控件由 `Ref<T>` 持有，标题、内容与回调在控件存活期间有效。所有调用及回调均限 UI 线程。
