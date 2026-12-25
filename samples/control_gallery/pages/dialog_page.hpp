#pragma once

#include <jewel/ui/controls/dialog.hpp>
#include <jewel/ui/properties.hpp>

#include "../control_page.hpp"

namespace gallery {

class DialogPage final : public jewel::Page {
public:
    static constexpr PageInfo info{
        .name = "Dialog",
        .group = "浮层",
        .description = "演示确认对话框、三选一对话框与返回结果。",
        .sourcePath = "samples/control_gallery/pages/dialog_page.hpp",
    };

    explicit DialogPage(Dispatcher& dispatcher) : jewel::Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, examples()));
    }

private:
    Property<std::string> result{std::string("尚未打开对话框")};

    static std::string resultText(DialogResult value) {
        switch (value) {
        case DialogResult::OK:
            return "结果：OK";
        case DialogResult::Cancel:
            return "结果：Cancel";
        case DialogResult::Yes:
            return "结果：Yes";
        case DialogResult::No:
            return "结果：No";
        default:
            return "结果：其他";
        }
    }

    Element openButton(std::string label,
                       std::string title,
                       std::string message,
                       std::vector<DialogAction> actions) {
        return Button(std::move(label))
            | OnCommand << [this, title = std::move(title), message = std::move(message),
                                   actions = std::move(actions)]() mutable {
                Ref<Dialog> dialog(new Dialog(dispatcher()));
                dialog->setProperty(Dialog::TitleProperty, title);
                dialog->setProperty(Dialog::MessageProperty, message);
                dialog->setProperty(Dialog::ActionsProperty, actions);
                dialog->onClosed([this](DialogResult value) {
                    result.set(resultText(value));
                });
                if (rootWindow() != nullptr) {
                    rootWindow()->presentDialog(dialog);
                }
            };
    }

    std::vector<DemoCase> examples() {
        return {
            demoCase(
                "确认对话框",
                "Ref<Dialog> dialog(new Dialog(dispatcher()));\n"
                "dialog->setProperty(Dialog::TitleProperty, \"保存更改\");\n"
                "dialog->setProperty(Dialog::MessageProperty, \"是否保存当前文档？\");\n"
                "dialog->setProperty(Dialog::ActionsProperty, std::vector<DialogAction>{\n"
                "    DialogAction{\"取消\", DialogResult::Cancel},\n"
                "    DialogAction{\"保存\", DialogResult::OK}});\n"
                "rootWindow()->presentDialog(dialog);",
                Row() | Spacing << (16.0f) | Children << Elements{
                    openButton("打开确认对话框", "保存更改", "是否保存当前文档？",
                               {DialogAction{"取消", DialogResult::Cancel},
                                DialogAction{"保存", DialogResult::OK}}),
                    text(bind(result)),
                },
                "模态对话框在当前窗口内显示，并返回用户选择的结果。"),
            demoCase(
                "三选一对话框",
                "dialog->actions({\n"
                "    DialogAction{\"取消\", DialogResult::Cancel},\n"
                "    DialogAction{\"不保存\", DialogResult::No},\n"
                "    DialogAction{\"保存\", DialogResult::Yes},\n"
                "});",
                Row() | Spacing << (16.0f) | Children << Elements{
                    openButton("打开三选一", "导出文档", "是否包含批注？",
                               {DialogAction{"取消", DialogResult::Cancel},
                                DialogAction{"不保存", DialogResult::No},
                                DialogAction{"保存", DialogResult::Yes}}),
                    text(bind(result)),
                },
                "通过多个 DialogAction 表达多个处理分支。"),
        };
    }
};

} // namespace gallery
