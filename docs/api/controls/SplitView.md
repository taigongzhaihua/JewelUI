# SplitView：可开合侧边面板

[控件概览](../controls.md) · [公开声明](../../../include/jewel/ui/controls/split_view.hpp) · [Page](Page.md) · [布局引擎](../ui/LayoutEngine.md)

`jewel::SplitView` 将两个 Element 槽组合成侧边面板和主内容。面板与内容分别保存在内部 `PageHost` 中，收起面板只折叠宿主，不会卸载内容；页面状态、滚动位置和焦点身份可以继续保留。

```cpp
#include <jewel/ui/controls/border.hpp>
#include <jewel/ui/controls/button.hpp>
#include <jewel/ui/controls/split_view.hpp>
#include <jewel/ui/element.hpp>

jewel::Element navigationShell() {
    using namespace jewel;
    SplitView view;
    view.mode(SplitViewMode::CompactInline)
        .compactPaneLength(56.0f)
        .openPaneLength(280.0f)
        .panePlacement(SplitViewPanePlacement::Left)
        .pane(Element(Button("导航")))
        .content(Element(Border()))
        .isPaneOpen(false)
        .onPaneOpenChanged([](bool open) {
            (void)open;
        });
    return Element(view);
}
```

## 四种显示模式

| 模式 | 收起时 | 打开时 | 主内容是否让出空间 |
| --- | --- | --- | --- |
| `Overlay` | 面板宽 0 | `openPaneLength` | 否；面板覆盖内容 |
| `Inline` | 面板宽 0 | `openPaneLength` | 是 |
| `CompactOverlay` | 保留 `compactPaneLength` | `openPaneLength` | 否；即使收起的窄栏也覆盖内容 |
| `CompactInline` | 保留 `compactPaneLength` | `openPaneLength` | 是 |

默认模式是 `Overlay`，面板默认关闭，打开宽度 320 DIP，紧凑宽度 48 DIP，贴靠左侧。`openPaneLength()` 和 `compactPaneLength()` 接受有限正值；负值、0 和非有限值最终按 0 处理。实际显示宽度可由 `effectivePaneWidth()` 查询，并会被安排时的可用宽度夹住。

`panePlacement(Left/Right)` 同时镜像面板与内嵌内容区域；面板的视觉分隔线绘制在靠主内容的一侧。主内容与面板都是任意 Element，不要求特定模板类型。元素变化使用 `PaneProperty`/`ContentProperty` 或 `pane()`/`content()`。

## 遮罩、Esc 与回调

`Overlay` 和 `CompactOverlay` 在打开面板时默认覆盖整块内容区域，先绘制 32% `scrim`，再绘制面板表面。点击遮罩或在面板内部焦点路径中按 Escape 会关闭面板，并调用 `onPaneOpenChanged(false)`。

`isPaneOpen(bool)` 和 `IsPaneOpenProperty` 是程序化同步，不触发回调。回调只来自用户点击遮罩或 Esc；setter 会替换旧处理器，空函数清除。`lightDismissEnabled(false)` 隐藏遮罩并禁用这两种收起方式，但不会阻止页面通过业务按钮或绑定关闭面板。Inline 模式没有轻触收起行为。

点击面板内部不会穿透到主内容。收起时若焦点位于面板宿主内部，SplitView 会清除焦点；它不会自动把焦点移到某个指定业务控件。页面需要明确的焦点恢复时，应在监听状态变化后自行调用焦点管理器。

## 样式和生命周期

MD3 面板背板使用 `surface-container-low`，内缘是 1 DIP `outline-variant` 分隔线。浮层模式额外使用 Level 1 阴影，Inline 模式没有浮层抬升。面板和内容的内部交互由各自控件负责；SplitView 自身不可聚焦，只处理 Escape 冒泡。

所有开合、模式、宽度和内容属性更新会触发对应的布局或绘制失效。两个槽在控件存活期间保持挂载，但替换 `pane` 或 `content` 仍会更新对应槽的元素。所有调用及回调均限 UI 线程。
