# SplitButton：主动作与下拉菜单

[控件概览](../controls.md) · [公开声明](../../../include/jewel/ui/controls/split_button.hpp) · [Button](Button.md) · [Menu](Menu.md)

`jewel::SplitButton` 把一个主要动作和一个下拉入口合并在同一控件。它继承 `Button` 的文字、样式和 `onClick`，下拉内容使用继承自 `Widget` 的 `flyout()` 属性。

```cpp
#include <jewel/ui/command.hpp>
#include <jewel/ui/controls/menu.hpp>
#include <jewel/ui/controls/menu_item.hpp>
#include <jewel/ui/controls/split_button.hpp>

void configureExport(jewel::SplitButton& exportButton) {
    using namespace jewel;
    Ref<Menu> formats(new Menu());
    Ref<MenuItem> pdf(new MenuItem("导出为 PDF"));
    Ref<MenuItem> csv(new MenuItem("导出为 CSV"));
    pdf->command(Command([] { /* 执行 PDF 导出 */ }));
    csv->command(Command([] { /* 执行 CSV 导出 */ }));
    formats->items({pdf, csv});

    exportButton.text("快速导出")
        .onClick([](const RoutedEventArgs&) { /* 执行默认格式导出 */ });
    exportButton.flyout(Ref<Widget>(formats));
}
```

## 两段独立行为

主段执行继承的 `onClick`。箭头段打开 `flyout()`；主段点击不会顺带打开菜单，箭头点击也不会运行主动作。指针必须在同一段内按下并松开才算激活；两段之间的缝隙按下拉段处理。`isOpen()` 反映当前控件的下拉浮层是否展开。

| 输入 | 行为 |
| --- | --- |
| 主段指针点击 | 执行主动作 |
| 箭头段指针点击 | 打开或切换下拉浮层 |
| Enter / 空格 | 执行主动作 |
| Alt+下方向键、F4 或下方向键 | 打开下拉浮层 |
| 下拉菜单中 Escape | 收起菜单，由菜单处理取消 |

没有挂载 `flyout` 时，箭头段和展开键不会运行主动作。控件禁用时不响应点击和展开。`onClick` 的时序及程序化 `performClick()` 语义与 [Button](Button.md) 一致；程序化 `performClick()` 只模拟主段，不展开菜单。

浮层需与宿主控件在同一窗口树中显示。将菜单赋给 `flyout()` 后由窗口管理显示和收起，不要另建第二份浮层期待共享当前展开状态。`SplitButton` 使用继承的 `TextProperty`、`VariantProperty`，外观样式具体名称由当前设计包决定。

控件、浮层和回调仅限 UI 线程操作；点击回调由按钮持有。
