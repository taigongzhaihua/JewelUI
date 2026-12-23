# TextBox：UTF-8 编辑、选择和输入法

[公开声明](../../../include/jewel/ui/controls/text_box.hpp) · [PropertyDescriptor](../ui/PropertyDescriptor.md) · [单元测试](../../../tests/unit/ui/text_box_tests.cpp)

`jewel::TextBox` 是单行或多行输入控件。它按 UTF-8 保存实际文本；空内容时可显示 `placeholder`。占位文字不是文本值，不参与 `TextProperty` 的模型回写。

## 把真实用户输入与程序赋值区分开

```cpp
#include <jewel/core/dispatcher.hpp>
#include <jewel/ui/controls/stack.hpp>
#include <jewel/ui/controls/text_box.hpp>
#include <jewel/ui/input.hpp>
#include <jewel/ui/layout.hpp>
#include <cassert>

void checkTextBox() {
    using namespace jewel;
    Dispatcher ui;
    Ref<Column> root(new Column(ui));
    Ref<TextBox> edit(new TextBox(ui));
    edit->placeholder("请输入名称");
    root->add(edit);
    LayoutEngine layout;
    layout.layout(*root, {240, 80});
    InputRouter input(*root);
    assert(input.focus().focus(*edit));
    edit->text("A汉");
    input.keyDown(KeyCode::Backspace);
    assert(edit->text() == "A");
    input.textComposition("ni");
    assert(edit->text() == "A" && edit->composition() == "ni");
    input.textInput("你");
    assert(edit->text() == "A你" && edit->composition().empty());
    edit->selectAll();
    assert(edit->selectionLength() == edit->text().size());
}
```

`text(value)` 是程序化替换：清除选择、把光标放到末尾，并开始新的编辑历史。上例的退格则走用户输入路径，会按一个 UTF-8 字符簇删除。文本框必须属于真实控件树，输入路由器才能找到它；只在声明上设置 `withProperty(TextBox::TextProperty, …)` 不会让临时构建器成为可编辑的实例。

## 输入与光标边界

| 功能 | 行为 |
| --- | --- |
| 聚焦与插入 | 默认 `focusOnPress(true)`；先经焦点管理器获得焦点，字符由 `textInput` 提交 |
| 左右与上下 | 水平移动一个字簇；多行文本的上下移动尽可能保持视觉列 |
| `Ctrl+←/→`、`Shift` | 按词移动；与 `Shift` 同用会扩展选择 |
| `Home`、`End` | 移动到当前行首尾；Ctrl 组合定位到文本首尾 |
| `Ctrl+A` | 选择全部；复制、剪切和粘贴读写系统剪贴板 |
| `wrapping(Wrap)` | 按可用宽度换视觉行并增长期望高度 |
| `acceptsReturn(true)` | 允许插入 `\n`；与折行一起启用纵向滚动 |
| `wrapping(NoWrap)` + `acceptsReturn(false)` | 默认单行；内容超出时横向滚动并保持光标可见（滚轮也可横向滚动，`horizontalScrollOffset()` 可查询偏移） |

`caretIndex()` 是 `text()` 中的**字节偏移**，实现保证它位于字符簇边界，不是 Unicode 码点数。`selectionStart()` 和 `selectionLength()` 也以字节计。双击按 ASCII 字母、数字和下划线，或连续非 ASCII 字节选择词；三击按换行选段落。不要把 `std::string::size()` 当成屏幕字符数量。

输入过滤会丢弃控制字符；单行会去掉换行，多行保留 LF，粘贴的 Tab 会转为空格。IME 预编辑串经 `composition()` 查询且不写入 `text()`，正式提交才改变值。所有返回的字符串引用及输入回调中的 `string_view` 都不适合跨编辑操作持有。

`inputFilter(TextBox::InputFilter)` 可安装额外的用户输入校验回调：参数是按当前选区把待插入文本合入后的完整候选字符串，返回 `false` 时拒绝这次键入、粘贴或回车换行；它不拦截程序化 `text(...)` 写入。`NumberBox` 用该入口把输入限制为数字前缀，普通文本框不设置回调。

## 绑定和历史记录

声明时用 `Element(TextBox()).withBinding(TextBox::TextProperty, bindTwoWay(model))`。有效的双向绑定会把用户编辑和撤销后的文本写回模型。单向或程序化写入只是替换内容，不触发用户编辑回调。重建时需用稳定 key 保留同一实例，否则光标、选择和编辑历史自然丢失。

键盘编辑的撤销最多保存 100 步快照。连续键入在光标移动前合并为一次；删除、剪切和粘贴独立成步。设置新的 `text(...)` 会清空旧历史。标准右键菜单按打开时的选区、剪贴板和撤销状态更新：用户提供的 `contextMenu` 优先替换内置菜单，而不是叠加显示。文本框解绑或禁用时不要继续向它派发输入事件。
