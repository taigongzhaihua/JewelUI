#pragma once

#include <jewel/ui/controls/dialog.hpp>

#include "../control_page.hpp"

namespace gallery {

class DialogPage final : public Page {
public:
    static constexpr PageInfo info{
        .name = "Dialog",
        .group = "浮层",
        .description = "在当前窗口内显示模态对话框。",
        .code = "Dialog().title(\"保存更改\").message(\"是否保存当前文档？\")",
    };

    explicit DialogPage(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, preview()));
    }

private:
    Element preview() {
        return action("打开对话框", [this] {
            Ref<Dialog> dialog(new Dialog(dispatcher()));
            dialog->title("保存更改").message("是否保存当前文档？");
            dialog->actions({DialogAction{"取消", DialogResult::Cancel},
                             DialogAction{"保存", DialogResult::OK}});
            rootWindow()->presentDialog(dialog);
        });
    }
};

} // namespace gallery
