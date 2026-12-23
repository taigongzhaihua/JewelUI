# Dialog：窗内模态确认

[窗口操作](../ui/Window.md) · [声明](../../../include/jewel/ui/controls/dialog.hpp) · [DialogAction 与结果](../../../include/jewel/ui/controls/dialog_action.hpp)

`jewel::Dialog` 继承 `Control`，使用当前窗口的客户区，不创建第二个原生窗口。选择它的条件是需要阻止用户继续操作当前页面，直到做出选择。仅显示结果用 [Snackbar](Snackbar.md)；需要独立标题栏或等待协程时用子窗口的 `showDialogAsync`。

## 一次确认请求

```cpp
#include <jewel/ui/controls/dialog.hpp>
#include <jewel/ui/window.hpp>

void askDiscard(jewel::Window& window, jewel::Dialog::ClosedHandler handler) {
    auto dialog = jewel::Ref<jewel::Dialog>(new jewel::Dialog());
    dialog->title("放弃更改？")
        .message("尚未保存的修改会丢失。")
        .actions({{"继续编辑", jewel::DialogResult::Cancel},
                  {"放弃", jewel::DialogResult::Yes}})
        .dismissOnScrim(false)
        .dismissOnEscape(true)
        .onClosed(std::move(handler));
    window.presentDialog(dialog);
}
```

`presentDialog` 返回时不一定有结果。处理器中只在 `result == DialogResult::Yes` 时放弃修改。不能写成“不是 `Cancel` 就放弃”，因为对话框被替换也会结束。

## 内容和行为

使用 `Dialog()` 或 `Dialog(Dispatcher&)` 创建。`title`、`message`、`actions` 的写入版本按值接收并返回 `Dialog&`，对应无参版本返回常量引用。绑定键分别为 `TitleProperty`、`MessageProperty`、`ActionsProperty`，后者类型为 `PropertyDescriptor<std::vector<DialogAction>>`。

`DialogAction` 由 UTF-8 标签 `label`、结果 `result`（默认 `None`）、可用性 `enabled`（默认 `true`）组成。按数组顺序自左向右显示，主要动作通常放右边。禁用项不能由用户激活。调用 `actions(...)` 替换整组后，不要保留旧数组元素的引用。

| 接口 | 默认或返回值 | 行为 |
| --- | --- | --- |
| `dismissOnScrim(bool)` | `true` | 点击遮罩以 `Cancel` 结束；设为假防止误触取消 |
| `dismissOnEscape(bool)` | `true` | Esc 以 `Cancel` 结束；两种取消入口都关掉时必须留可用动作 |
| `activeAction()` / `hoveredAction()` | 无目标返回 `Dialog::kNoAction` | 前者是键盘目标，后者是指针目标，不能把哨兵当作数组下标 |
| `onClosed(ClosedHandler)` | `void(DialogResult)` | 一次结束只通知一次。使用回调参数，不依赖 `currentDialog()` 仍指向原对话框 |
| `close(result)` | 默认 `None` | 若由窗口托管，通知窗口摘除并恢复焦点。重复关闭无操作 |
| `isClosed()` / `result()` | 布尔终态和当前结果 | `None` 既可能尚未结束，也可能已无结果结束，应同时看终态 |

打开时焦点移入对话框，Tab 在动作之间循环，Enter 或空格激活当前动作。`OK`、`Yes`、`No`、`Retry`、`Ignore` 均由业务配置动作决定，不从按钮文字推断。窗口关闭或新卡片替换旧卡片时可能得到 `None`。每次新请求创建新的对话框实例。
