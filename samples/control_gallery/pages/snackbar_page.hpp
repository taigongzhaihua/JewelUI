#pragma once

#include <jewel/ui/controls/snackbar.hpp>
#include <jewel/ui/snackbar_service.hpp>

#include "../control_page.hpp"

namespace gallery {

class SnackbarPage final : public jewel::Page {
public:
    static constexpr PageInfo info{
        .name = "Snackbar",
        .group = "反馈",
        .description = "演示定时消息与带操作、关闭按钮的常驻消息。",
        .sourcePath = "samples/control_gallery/pages/snackbar_page.hpp",
    };

    explicit SnackbarPage(Dispatcher& dispatcher) : jewel::Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, examples()));
    }

private:
    std::vector<DemoCase> examples() {
        return {
            demoCase(
                "定时消息",
                "SnackbarRequest message;\n"
                "message.message = \"已保存更改\";\n"
                "Application::current().snackbarService()\n"
                "    .show(std::move(message), rootWindow());",
                Row() | Spacing << (12.0f) | Children << Elements{
                    action("显示定时消息",
                           [this] {
                               SnackbarRequest message;
                               message.message = "已保存更改";
                               Application::current().snackbarService().show(std::move(message),
                                                                             rootWindow());
                           }),
                },
                "显示后按默认时长自动消失。"),
            demoCase(
                "带操作的消息",
                "SnackbarRequest message;\n"
                "message.message = \"已归档邮件\";\n"
                "message.actionLabel = \"撤销\";\n"
                "message.onAction = Command([] { /* 撤销归档 */ });\n"
                "message.timeout = SnackbarTimeout::Indefinite;\n"
                "message.closeIcon = true;",
                Row() | Spacing << (12.0f) | Children << Elements{
                    action("显示带操作消息",
                           [this] {
                               SnackbarRequest message;
                               message.message = "已归档邮件";
                               message.actionLabel = "撤销";
                               message.onAction =
                                   Command([] { log(LogLevel::Info, "Undo archive"); });
                               message.timeout = SnackbarTimeout::Indefinite;
                               message.closeIcon = true;
                               Application::current().snackbarService().show(std::move(message),
                                                                             rootWindow());
                           }),
                },
                "支持动作按钮、手动关闭以及常驻显示。"),
        };
    }
};

} // namespace gallery
