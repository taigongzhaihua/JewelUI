# Menu 与 MenuItem：菜单项、键盘漫游和子菜单

[控件概览](../controls.md) · [Menu 声明](../../../include/jewel/ui/controls/menu.hpp) · [MenuItem 声明](../../../include/jewel/ui/controls/menu_item.hpp) · [窗口浮层](../window.md)

`Menu` 负责菜单容器、滚动、焦点漫游和子菜单；每个 `MenuItem` 是一行真实控件，拥有自己的内容和命令。菜单既可作为窗口里的常驻内容，也可作为按钮浮层。菜单行的快捷键字段只绘制提示文字，并不会注册快捷键。

```cpp
#include <jewel/ui/command.hpp>
#include <jewel/ui/controls/button.hpp>
#include <jewel/ui/controls/menu.hpp>
#include <jewel/ui/controls/menu_item.hpp>

void attachFileMenu(jewel::Button& host) {
    using namespace jewel;
    Ref<Menu> menu(new Menu());
    Ref<MenuItem> open(new MenuItem("打开…"));
    Ref<MenuItem> save(new MenuItem("保存"));
    Ref<MenuItem> divider(new MenuItem());
    Ref<MenuItem> quit(new MenuItem("退出"));

    open->shortcut("Ctrl+O").command(Command([] { /* 执行打开 */ }));
    save->shortcut("Ctrl+S").command(Command([] { /* 执行保存 */ }));
    divider->kind(MenuItemKind::Separator);
    quit->command(Command([] { /* 请求退出 */ }));
    menu->items({open, save, divider, quit});
    host.flyout(Ref<Widget>(menu));
}
```

## 构造菜单和菜单行

`Menu::items(vector<Ref<MenuItem>>)` 按传入顺序设置子控件。菜单持有各行的强引用；替换整个列表会清除当前高亮、初始高亮、子菜单展开状态、滚动位置和打字跳转缓存，因此此前记录的下标不应复用。

`MenuItemKind` 决定行的交互语义：

| 类型 | 行为 |
| --- | --- |
| `Item` | 普通菜单项；仅可用的普通项可高亮和激活 |
| `Heading` | 分组标题，不参与键盘漫游、打字跳转或激活 |
| `Separator` | 同一菜单容器内的分隔线，不可选中 |
| `Gap` | 分组间隙，可在视觉上形成独立圆角组，不可选中 |

普通行可配置 `label`、`supportingText`、`shortcut`、`badge`、行首 `icon`、行尾 `trailingIcon` 和 `mark`（`None`、`Check`、`Radio`）。行是否保留这些槽由整列内容共同决定，避免各行文字错位。图标参数是 SVG 文档。`selected(bool)` / `SelectedProperty` 单独表达“当前选中项”，用整行着色标出且不占行首标记槽；`ComboBox` 弹出列表用它表示选中项。`command` 是该行实际执行的动作；禁用行不可选择或执行命令。带 `submenu` 的行用于展开子菜单，不执行叶子命令。

## 焦点、导航和激活

菜单只有一个进入 Tab 顺序的焦点停靠点，内部由 roving focus 把真实焦点放到当前行。默认获得焦点时高亮第一个可用普通项；`initialHighlight(index)` 可请求从指定项开始，越界、禁用或不可选择的行按默认规则处理。

| 输入 | 行为 |
| --- | --- |
| 上 / 下方向键 | 在可选行之间移动，并在两端回绕 |
| Home / End | 移到首个 / 最后一个可选行 |
| Enter / 空格 | 激活当前高亮项；子菜单项则展开 |
| 右方向键 | 展开当前项的子菜单 |
| 左方向键 | 在子菜单中收起当前层并返回上级 |
| Escape | 取消菜单，调用 `onDismiss()` |
| 输入文字 | 按标签前缀跳转；连续输入可搜索前缀 |

菜单超出可用高度时会滚动，并在导航时确保当前项可见。指针移动只更新视觉高亮，不会移动键盘焦点或显示焦点环；指针按下普通项会激活它。

叶子项激活时，先执行 `MenuItem::command()`，然后调用 `Menu::onActivate(index)`。索引对应完整 `items()` 顺序，包含标题、分隔线、间隙和禁用项；需要稳定业务动作时优先将命令放在对应行，不要依赖会随列表编辑变化的下标。选择浮层中的叶子项会收起整条菜单链；常驻菜单不会关闭宿主窗口。`onDismiss` 是菜单取消通知，不应与叶子项激活回调混为一谈。

菜单与行的设置、命令及回调均在 UI 线程执行。菜单持有行引用，行的命令由行持有；避免回调强捕获其所有者形成引用环。
