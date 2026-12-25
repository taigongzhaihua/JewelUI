# 布局、输入与控件

[使用手册](README.md) · [控件头文件](../../include/jewel/ui/controls) · [图库页面](../../samples/control_gallery/pages)

运行 `control_gallery`，从首页的 Button、TextBox、Slider 入门练习开始，或按分类查找控件与框架特性。在侧栏输入名称、分类或用途后按回车：完整控件名直接打开页面，多个关键词用空格分隔，例如 `输入 textbox`。英文名称不区分大小写。每个页面包含交互预览和对应的 C++ 代码，页眉提供该页源码的 GitHub 链接。
[GalleryWindow](../../samples/control_gallery/gallery_window.hpp) 继承 `Window`，用 `TitleBar` 和 `NavigationView` 组织窗口。`NavigationView::content(frame)` 接受已有的 `Ref<Frame>`，保留窗口用于导航的同一个实例；传入 `Element` 则由导航视图挂载元素。实例须与宿主使用同一调度器且尚无父节点。

每个控件或框架特性由一个 `Page` 子类演示，例如 [ButtonPage](../../samples/control_gallery/pages/button_page.hpp)。在[目录](../../samples/control_gallery/catalog.hpp)注册页面后，首页、侧栏与搜索共用该入口。「框架」分组演示声明式管线与键控协调（[PipelinePage](../../samples/control_gallery/pages/pipeline_page.hpp)）、Property/Computed/ObservableCollection（[BindingPage](../../samples/control_gallery/pages/binding_page.hpp)）、Scheduler 与 AsyncValue（[AsyncPage](../../samples/control_gallery/pages/async_page.hpp)）、缓动与弹簧（[AnimationPage](../../samples/control_gallery/pages/animation_page.hpp)）、主题令牌与无障碍设置（[ThemePage](../../samples/control_gallery/pages/theme_page.hpp)）、渐变/模糊/亚克力/阴影（[EffectsPage](../../samples/control_gallery/pages/effects_page.hpp)）以及转移表状态机（[StateMachinePage](../../samples/control_gallery/pages/state_machine_page.hpp)）。

在预览下展开「查看 C++ 代码」，点击「复制代码」复制当前片段。三个入门页和按钮组的参数开关会同时更新预览和代码，复制的是当前参数对应的写法，而不是整页程序。示例统一使用 `using namespace jewel; using namespace jewel::properties;`，属性管道可直接写成 `Row() | Spacing << 16.0f`；只有与 `jewel` 中类型同名的选择器（如 `properties::Step`、`properties::CornerRadii`）或类型构造（如 `jewel::Thickness{...}`）保留限定名。使用时包含对应控件或基础设施的头文件和 `<jewel/ui/properties.hpp>`，把绑定的 `Property` 保存在页面或模型中。带 `[this]` 的片段放在页面成员函数中，标准图标来自 `<jewel/style/standard_icons.hpp>`。

按钮组可以按任务对照学习：一次性操作用 Button，主命令带备选操作时看 SplitButton；需要保留状态时比较 ToggleButton 和 IconButton 的 `Toggleable`。用 SegmentedButton 选择一个视图，用多个 Chip 叠加筛选条件。最后在 Fab 页切换文字标签，观察同一个新建命令如何适应不同空间。

新增示例时，先说明用户要完成的操作和预期结果，再用 [demoCase 或 liveDemo](../../samples/control_gallery/control_page.hpp) 组合预览和代码。固定示例用 `demoCase`；有参数的示例用 `liveDemo`，让预览绑定与代码字符串从同一个属性派生。`demoCase`/`liveDemo` 会通过 `withSnippetNamespaces` 为未写 using 指令的片段自动补全两条命名空间指令。比如 [SliderPage](../../samples/control_gallery/pages/slider_page.hpp) 用同一份步长绑定驱动 `properties::Step` 的取值和代码，不需要重新创建滑块。

建议阅读顺序：[声明与复用](ui/Element.md) → [运行时节点](ui/Widget.md) → [布局](ui/LayoutEngine.md) → [输入路由](ui/InputRouter.md)。已有控件需要组合成新页面时，先看 [Component](ui/Component.md)；需要自定义外观或交互时看 [Control](ui/Control.md)。[完整测试示例](guides/ui-tree.md) 不需要打开原生窗口。

使用无系统标题栏窗口时，可用 [TitleBar](controls/TitleBar.md) 接管拖动、双击、系统菜单和窗口按钮；为现有控件增加说明时，可通过 [Tooltip](controls/Tooltip.md) 配置悬停或焦点提示。

## 先决定保存声明还是实例

| 对象 | 适用场景 | 修改方式 |
| --- | --- | --- |
| [Element](../../include/jewel/ui/element.hpp) | 在函数中声明一棵可重建的子树 | `Key << id`、属性值、绑定和 `OnCommand << action` 通过管道组合成新声明，必须使用返回值 |
| [Widget](../../include/jewel/ui/widget.hpp) | 需要长期访问实例、读取布局或观察属性 | `getProperty`、`setProperty`、`bindProperty`、`observeProperty` 作用于当前节点；保存观察返回的订阅 |
| [Component](../../include/jewel/ui/component.hpp) | 拥有局部状态并由状态生成子树 | 实现 `build()` 返回 `Element`；`setState(mutate)` 先改状态再请求重建 |
| [Control](../../include/jewel/ui/control.hpp) | 自己实现交互、绘制、模板或行为 | 在控件实例处理输入，按需要请求重绘、重新排列或重新测量 |

`Element(Button("保存"))` 中的临时按钮不是随后挂载的按钮实例。不要在回调中捕获这个临时对象。把状态放进寿命足够长的模型，通过[绑定](core.md)同步；需要保留同级节点身份时，给每项设置稳定且唯一的 `Key << id`。可排序集合应使用业务 ID，而非排序后的下标。

在 `Component::onMounted()` 建立依赖挂载状态的订阅，在 `onUnmounted()` 解除。`build()` 可能多次执行，不要在里面重复发请求或累加监听器。

## 组织空间

尺寸和间距按 DIP 传入。布局先测量期望尺寸，再由父节点分配位置。需要限制列表或文本的可用空间时，在父容器设置约束。

| 容器 | 选择依据 | 关键调用 |
| --- | --- | --- |
| [Row / Column](../../include/jewel/ui/controls/stack.hpp) | 单行工具栏或纵向表单 | `spacing(gap).children({...})` 设置相邻项间距，不是外边距 |
| [Grid](../../include/jewel/ui/controls/grid.hpp) | 表单对齐、固定标题与弹性内容 | `rows`、`columns` 定义轨道，`Grid::cell` 指定行列和跨度 |
| [Wrap](controls/Wrap.md) | 标签随宽度折行 | 需要知道每项大小，不用于长列表虚拟化 |
| [Dock](controls/Dock.md) / [Canvas](controls/Canvas.md) | 沿边分配区域 / 显式定位 | 前者适合工具区，后者适合有自身坐标的图面 |
| [Border](controls/Border.md) / [Card](controls/Card.md) / [Divider](controls/Divider.md) | 包裹、分组或分隔 | 卡片用 `content` 放正文，分隔线作为同级元素插入 |
| [Expander](controls/Expander.md) | 标题 + 可折叠内容分组 | `header`、`content`、`isExpanded`、`expandDirection`；程序化写入不回调 |
| [ScrollViewer](controls/ScrollViewer.md) | 内容超过视口 | 通常仅设置 `content`；自定义滚动结构时再看 [ScrollContentPresenter](controls/ScrollContentPresenter.md) 和 [ScrollBar](controls/ScrollBar.md) |
| [SplitView](controls/SplitView.md) | 侧边导航或工具面板 | 先选 Overlay/Inline 和 Compact 是否保留窄栏，再设置 `pane`、`content` |

```cpp
#include <jewel/ui/controls/grid.hpp>
#include <jewel/ui/controls/text_block.hpp>
#include <jewel/ui/controls/text_box.hpp>

jewel::Element formRow() {
    using namespace jewel;
    return Grid().columns({GridLength::automatic(), GridLength::star()})
        .rows({GridLength::pixels(56.0f)})
        .children({
            Grid::cell(Element(TextBlock("姓名")), 0, 0),
            Grid::cell(Element(TextBox().placeholder("请输入姓名")), 0, 1)
        });
}
```

`automatic()` 依内容定宽，`pixels(56)` 在这里是 **56 DIP**，`star(weight)` 按权重分享剩余空间。需要保留空位时用 `Visibility::Hidden`，需要让后续内容补位时用 `Collapsed`，恢复用 `Visible`。

## 输入和命令

通用操作用 `OnCommand << action`，需要新值或下标时用对应控件的变化回调。自定义控件在 `onPointerEvent`、`onKeyEvent` 等入口处理[路由事件](../../include/jewel/ui/input.hpp)。只有消费了事件才设 `args.handled = true`，否则父控件仍有机会处理，例如外层滚动容器。

键盘导航需要可聚焦目标；用 `focusable(true)` 和 `tabIndex(...)` 设置。点击与取得键盘焦点是不同动作，不能用焦点状态代替按下状态。只变颜色用 `invalidatePaint()`，只变摆放用 `invalidateArrange()`，文本或内容使期望尺寸变化用 `invalidateMeasure()`。

## 按业务数据选择控件

| 需求 | 控件和关键参数 | 回写与边界 |
| --- | --- | --- |
| 一次动作 | [Button](controls/Button.md)、[IconButton](controls/IconButton.md)、[Fab](controls/Fab.md)、[SplitButton](controls/SplitButton.md) | 图标按钮用于紧凑操作，Fab 突出单个主操作；主动作与更多选项并存时用分裂按钮 |
| 持久开关与选择 | [ToggleButton / ToggleSwitch](controls/ToggleControls.md)、[Chip](controls/Chip.md)、[CheckBox](controls/CheckBox.md)、[RadioButton](controls/RadioButton.md)、[SegmentedButton](controls/SegmentedButton.md) | 区分独立开关、三态选择、互斥项和少量并列选项 |
| 展示或编辑文本 | [TextBlock](controls/TextBlock.md)、[TextBox](controls/TextBox.md) | `placeholder` 不是实际值；`wrapping` 控制换行，`acceptsReturn` 决定是否接受回车；双向绑定 `TextProperty` |
| 输入数字 | [NumberBox](controls/NumberBox.md) | `minimum`、`maximum`、`step`、`largeStep`；非法提交恢复旧值，程序设置 `value(double)` 不触发用户回调 |
| 连续值或区间 | [Slider](controls/Slider.md)、[RangeSlider](controls/RangeSlider.md) | 先设范围，再设 `low`、`high`；`activeThumb` 决定当前操作端点，`onValueChanged` 接收变化 |
| 进度反馈 | [ProgressBar / ProgressRing](controls/Progress.md) | 已知总量时显示确定进度，等待未知时长时用不确定模式，不用可拖动滑块代替 |
| 字符串单选 | [ComboBox](controls/ComboBox.md) | `items` 提供选项，`selectedIndex(-1)` 清空；空列表始终为 `-1`，程序设置不触发 `onSelectionChanged` |
| 图片 | [Image](controls/Image.md)、[VectorImage](controls/VectorImage.md) | 分别使用解码位图和 SVG 文档；[加载失败处理](drawing.md) |
| 分组展开 / 收起 | [Expander](controls/Expander.md) | `header` 为标题、`content` 为任意内容；`expandDirection` 支持向下或向上展开；用户点击标题或按空格/回车触发 `onExpandedChanged` |
| 层级树 | [TreeView](controls/TreeView.md) | `roots` 提供根 `TreeViewItem`，条目的 `items` 提供子条目；`selectionMode` 支持不可选/单选/多选；点击箭头或左右键展开收起，`onSelectionChanged`/`onItemInvoked` 接收条目指针 |

## 长列表

了解选择、激活和索引语义：[List 专题](controls/List.md)。

只生成多行用 [Repeat](../../include/jewel/ui/controls/repeat.hpp)，需要选择、行激活和方向键导航用 [List](controls/List.md)。行的标题、辅助文本、前置内容和自定义正文见 [ListItem](controls/ListItem.md)。固定少量条目用 `rowsSource({...})`；动态集合用 `itemsSource(collection, factory)`。工厂收到条目副本与下标，返回行元素。需要层级与展开收起时用 [TreeView](controls/TreeView.md)：`TreeViewItem` 的 `items()` 嵌套子条目，展开状态与子条目实例在收起后保留。

```cpp
#include <jewel/ui/controls/grid.hpp>
#include <jewel/ui/controls/list_item.hpp>
#include <jewel/ui/controls/repeat.hpp>
#include <jewel/ui/controls/scroll_viewer.hpp>
#include <jewel/ui/properties.hpp>

jewel::Element eventsView(jewel::ObservableCollection<int>& ids) {
    using namespace jewel;
    auto rows = itemsSource(ids, [](int id, std::size_t) {
        auto key = std::to_string(id);
        return ListItem("事件 " + key) | properties::Key << key;
    });
    auto content = Element(Repeat().source(rows).itemExtent(56.0f).overscan(2));
    return Grid().rows({GridLength::pixels(240.0f)}).children({
        Element(ScrollViewer().content(content))
    });
}
```

这里假定 ID 唯一、集合由页面持有。240 DIP 的视口最多完整显示 4 行 56 DIP 的条目，还可能显示部分行。`overscan(2)` 预留额外行，不能用它限制数据总量。

- `ItemsLayout::Auto` 在已知正行距且有滚动视口时选择虚拟化，否则堆叠。`Virtual` 也需要这两个条件；`Stack` 和 `Wrap` 实例化全部行。
- `itemExtent` 是相邻行起点之间的距离，不是高度上限。行文字变成两行后若重叠，应调整行距或改用非虚拟布局。自定义数据源只生成所请求的 `[first, last)`。
- `List` 用 `selectionMode` 选择 `None`、`Single`、`Multiple`，分别考虑 `selectedIndex` 或 `selectedIndices`。`onActivated` 收到数据下标。行实例会复用，业务状态不要放在临时行指针里；排序后按业务 ID 重新计算选中下标。

## 菜单与导航

[Menu](controls/Menu.md) 的 `items` 接受 `std::vector<Ref<MenuItem>>`。每个 [MenuItem](../../include/jewel/ui/controls/menu_item.hpp) 自行配置 `label`、`shortcut`、`icon`、`mark`、`command` 或 `submenu`。快捷键提示文本不能替代实际键盘事件处理。`MenuItemKind::Gap` 分隔组，不可选中；按下标处理时仍应对照完整 `items()` 顺序。常用操作绑定到行命令，避免菜单增删后旧下标触发错误动作。菜单显示方式见[窗口浮层](window.md)。

- **有前后历史**：用 [Frame](controls/Frame.md) 承载 [Page](controls/Page.md)。`navigateTo(page)` 成功后旧页进后退栈、前进栈清空。`onNavigating` 可以取消，检查布尔返回值；完成后在 `onNavigated` 更新宿主状态。`canGoBack()`、`canGoForward()` 决定导航按钮可用性，`clearHistory()` 保留当前页。
- **并列页面**：向 [TabControl](../../include/jewel/ui/controls/tab_control.hpp) 直接添加 `TabItem`，用 `header` 和 `page` 区分标题和正文。没有可用项时下标为 `-1`；程序设定下标不触发用户变化回调。键盘可用左右键、Home、End 移动，Enter 或空格选中。

[TabControl 详细页面生命周期与键盘操作](controls/TabControl.md)。

`ScrollBar` 和 `ScrollContentPresenter` 是组合滚动模板时使用的低层部件；前者只报告偏移输入，后者只管理内容视口和裁剪。大多数界面直接使用 [ScrollViewer](controls/ScrollViewer.md)。
