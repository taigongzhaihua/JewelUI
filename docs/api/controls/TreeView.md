# TreeView：层级树

[控件概览](../controls.md) · [公开声明](../../../include/jewel/ui/controls/tree_view.hpp) · [布局引擎](../ui/LayoutEngine.md)

`jewel::TreeView` 用一组 `TreeViewItem` 展示可展开的层级条目。每个条目是一行可聚焦、可选择的标题，加上一组子条目（`items()`）；收起时只折叠子树宿主并清除其中焦点，不会卸载子条目，子树展开状态与控件身份在再次展开时保留。

```cpp
#include <jewel/ui/controls/tree_view.hpp>
#include <jewel/ui/element.hpp>

jewel::Element folderTree() {
    using namespace jewel;
    Ref<TreeViewItem> docs = Ref<TreeViewItem>(new TreeViewItem("文档"));
    Ref<TreeViewItem> reports = Ref<TreeViewItem>(new TreeViewItem("报告"));
    reports->items({Ref<TreeViewItem>(new TreeViewItem("预算表"))});
    docs->items({reports});
    Ref<TreeViewItem> settings = Ref<TreeViewItem>(new TreeViewItem("设置"));

    TreeView tree;
    tree.roots({docs, settings})
        .selectedItem(reports.get())
        .onSelectionChanged([](TreeViewItem* item) {
            (void)item;
        })
        .onItemInvoked([](TreeViewItem* item) {
            (void)item;
        });
    return Element(tree);
}
```

## 条目属性

| 成员 | 说明 |
| --- | --- |
| `header(string)` / `HeaderProperty` | 标题文字（`BodyLarge`）；空字符串表示不画标题 |
| `supportingText(string)` / `SupportingTextProperty` | 标题下方第二行（`BodyMedium`）；非空时行高 72 DIP |
| `trailingText(string)` / `TrailingTextProperty` | 行尾文本（`BodySmall`） |
| `icon(SvgDocument)` / `IconProperty` | 行首 24×24 图标 |
| `items(vector<Ref<TreeViewItem>>)` / `ItemsProperty` | 子条目；空列表让条目成为叶子 |
| `isExpanded(bool)` / `IsExpandedProperty` | 展开状态（程序化写入不回调） |
| `selected(bool)` / `SelectedProperty` | 选中态声明；通常由 `TreeView` 写入 |
| `toggle()` / `onExpandedChanged(bool)` | 与用户操作等价的切换并回调 |
| `depth()` / `parentItem()` / `itemAt()` | 层级与子条目查询 |

`isExpanded()` 与 `onExpandedChanged` 的语义与 [Expander](Expander.md) 相同：程序化写入只改状态与动画，用户点击箭头、键盘左右键或调用 `toggle()` 才调用回调。`toggle()` 与展开动画使用 `StandardDecelerate` / `StandardAccelerate`；没有时钟或 `motionScale() == 0` 时直接落到终值。子树宿主在展开进度大于 0 时可见并在边界内裁剪，完全收起时折叠并清掉其中焦点。

## 树的选择与漫游

| 成员 | 说明 |
| --- | --- |
| `roots(vector<Ref<TreeViewItem>>)` / `RootsProperty` | 根条目列表 |
| `selectionMode(SelectionMode)` / `SelectionModeProperty` | `None` / `Single`（默认）/ `Multiple` |
| `selectedItems(vector<Ref<TreeViewItem>>)` / `SelectedItemsProperty` | 选中集合；不在树中的条目被忽略，重复项去掉 |
| `selectedItem(TreeViewItem*)` / `selectedItem()` / `SelectedItemProperty` | 单条目读写；`nullptr` 清空选中；多选时 `selectedItem()` 返回首个选中条目 |
| `isSelected(const TreeViewItem&)` | 查询条目是否选中 |
| `onSelectionChanged(TreeViewItem*)` | 用户操作改变选中后调用 |
| `onItemInvoked(TreeViewItem*)` | 用户激活条目时调用 |

程序化写入选中集合或切换选择模式不触发回调；模式切换会裁剪过多的选中项（`None` 清空，`Single` 只保留第一项）。多选模式下写入 `SelectedItemProperty` 会替换为只含该条目的集合；条目本来就在选中集合里时保持不变，避免双向绑定回写首个选中项时把多选裁成单选。用户点击标题行、聚焦后按空格/回车，或 `OnCommand << action` 命令，都会走同一条激活路径：先按选择模式更新选中并通知 `onSelectionChanged(item)`，再通知 `onItemInvoked(item)`。回调随 `TreeViewPayload` 穿过元素快照；条目自己的展开回调随 `TreeViewItemPayload` 往返。

## 指针与键盘

每个可见条目是一个焦点停靠点，但点击不会自动把焦点交给它。指针落在标题行上的按下与抬起选中并激活条目；落在箭头命中区的按下与抬起只切换展开状态，不改变选中也不激活；按下与抬起不在同一区域时两者都不触发。点击子条目由子条目自己接收，不会误触父条目。

键盘事件由 `TreeView` 在 `Target`/`Bubble` 阶段处理：

- `↑` / `↓`：在可见条目间移动焦点，跳过折叠子树、隐藏项与禁用项。
- `Home` / `End`：跳到首个 / 最后一个可见条目。
- `→`：折叠时展开条目；已展开时进入首个可见且可用的子条目。
- `←`：展开时收起条目；否则回到父条目。
- 空格 / 回车：选中并激活当前条目。

到边界时不处理按键，事件继续冒泡，外层 `ScrollViewer` 仍可滚动。禁用条目不参与漫游；条目或整树禁用时清掉落在其内的焦点。

## 样式与生命周期

默认 MD3 外观使用单行 56 DIP / 两行 72 DIP 的标题行、左右各 16 DIP 留白与每级 24 DIP 缩进；每行保留 24 DIP 箭头槽（叶子也留，保证同级对齐），可选 24 DIP 图标与标题/辅助/尾部三段文本。箭头是 2 DIP 圆头描边折线，随展开进度从朝右转到朝下。选中行在左右各内缩 12 DIP 的 `Full` 圆角药丸里画 `SecondaryContainer` 并改用 `OnSecondaryContainer`；悬停 8% / 焦点 12% 状态层与水波纹沿药丸轮廓复用 `InteractionFeedback`；禁用时内容 38% `OnSurface`。

条目由 `Ref<TreeViewItem>` 持有并交给 `TreeView::roots()` 或父条目的 `items()` 持有引用。替换 `roots()` 或 `items()` 会卸载被移除的条目；如果焦点位于被移除的子树内会被清除。所有调用及回调均限 UI 线程。
