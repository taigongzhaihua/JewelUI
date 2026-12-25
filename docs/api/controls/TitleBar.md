# TitleBar：自绘窗口标题栏

[控件概览](../controls.md) · [公开声明](../../../include/jewel/ui/controls/title_bar.hpp) · [Window](../ui/Window.md)

`jewel::TitleBar` 为 `WindowMode::TitleBarless` 窗口提供标题区和最小化、最大化/还原、关闭按钮。它通过 `rootWindow()` 找到宿主窗口；不在窗口中、窗口未显示或已关闭时，系统动作安全地不生效。

```cpp
#include <jewel/ui/controls/border.hpp>
#include <jewel/ui/controls/stack.hpp>
#include <jewel/ui/controls/title_bar.hpp>
#include <jewel/ui/element.hpp>
#include <jewel/ui/properties.hpp>
#include <jewel/ui/window.hpp>

jewel::Element appFrame() {
    using namespace jewel;
    return Column() | properties::Children << Elements{
        TitleBar() | properties::Icon << appIcon(),
        Border(),
    };
}
```

示例中的窗口需要以 `WindowMode::TitleBarless` 创建。不要在普通系统标题栏窗口中再叠一条 TitleBar，否则两个标题区会同时存在。

## 标题、图标与系统按钮

`title()` 非空时使用自身标题；为空时在每次绘制时读取宿主 `Window::title()`。窗口标题更新后，标题栏无需额外同步。标题参与自然宽度，MD3 默认高度为 48 DIP；可用宽度不足时标题排版会受约束。

`icon()` / `IconProperty` 设置标题左侧的应用图标，接受 `SvgDocument`；图标与标题之间留 8 DIP，空文档不占宽度，也不显示占位。图标随标题栏自然宽度一起测量，写入会触发重新测量与重绘。Everyday 标题栏背景透明、不画底部分隔线，直接透出窗口背景；MD3 保留自身的容器表面与分隔线。

最小化、最大化和关闭按钮默认全部显示，可分别使用 `showMinimize()`、`showMaximize()`、`showClose()` 控制。每个按钮在 MD3 中占 46 DIP；隐藏按钮会减少自然宽度并让后续按钮向右移动。最大化和还原状态改变时，按钮图标自动切换。

TitleBar 本身与内部按钮都不进入 Tab 焦点链，行为与原生标题栏一致。系统按钮只支持指针操作；禁用 TitleBar 会清空悬停和按下态，三个按钮均不响应。

## 指针动作

| 操作 | 效果 |
| --- | --- |
| 标题区左键按下并移动 | 调用宿主 `Window::drag()`，由系统接管拖动 |
| 标题区双击 | 在 500 ms 内且移动不超过 4 DIP 时切换最大化/还原 |
| 标题区右键 | 在指针位置打开宿主系统菜单 |
| 最小化按钮 | 调用 `minimize()` |
| 最大化按钮 | 调用 `toggleMaximize()` |
| 关闭按钮 | 调用 `close()` |

按钮必须在同一目标处释放才会激活；指针取消会清除按下态。关闭按钮悬停时使用 error 容器与 on-error 图标，普通按钮悬停使用状态层。标题栏背景、底部分隔线和所有系统图标都由 `TitleBarVisual` 绘制。

`TitleProperty`、`IconProperty`、`ShowMinimizeProperty`、`ShowMaximizeProperty` 和 `ShowCloseProperty` 都可以声明式设置或绑定，改变显示按钮会触发重新测量。所有窗口状态和指针操作仅限 UI 线程。

## 用户级沉浸式布局

标题栏不提供与 `NavigationView` 的专用联动；应用可以只调整现有属性值做出沉浸式外壳。例如把导航视图的上外边距设为负的标题栏高度，让它从窗口顶端开始铺开；同时给内容帧加上同高的上内边距，使内容区的位置与高度保持不变。标题栏保持透明并以更高的 `ZIndex` 盖在上层，再用 `HitTestShape` 从标题栏命中区中挖掉导航顶部按钮所在的矩形，让点击穿透到下层按钮即可。`samples/control_gallery` 的主窗口按这个方式实现，框架控件之间没有特例代码。
