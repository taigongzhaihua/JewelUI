#pragma once

#include <jewel/ui/controls/dialog.hpp>
#include <jewel/ui/controls/dialog_action.hpp>

#include "../control_page.hpp"

namespace gallery {

class DialogActionPage final : public Page {
public:
    static constexpr PageInfo info{
        .name = "DialogAction",
        .group = "浮层",
        .description = "选择对话框动作，查看返回结果。",
        .code = "DialogAction{\"取消\", DialogResult::Cancel}",
    };

    explicit DialogActionPage(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, preview()));
    }

private:
    Property<std::string> result{std::string("尚未选择")};

    Element preview() {
        return Row().spacing(12.0f).children({
            action("选择动作",
                   [this] {
                       Ref<Dialog> dialog(new Dialog(dispatcher()));
                       dialog->title("导出文档").message("是否包含批注？");
                       dialog->actions({DialogAction{"取消", DialogResult::Cancel},
                                        DialogAction{"不包含", DialogResult::No},
                                        DialogAction{"包含", DialogResult::Yes}});
                       dialog->onClosed([this](DialogResult value) {
                           result.set(value == DialogResult::Yes  ? "Yes"
                                      : value == DialogResult::No ? "No"
                                                                  : "Cancel");
                       });
                       rootWindow()->presentDialog(dialog);
                   }),
            text(bind(result)),
        });
    }
};

} // namespace gallery
