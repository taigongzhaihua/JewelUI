#pragma once

#include <jewel/ui/controls/snackbar.hpp>
#include <jewel/ui/snackbar_service.hpp>

#include "../control_page.hpp"

namespace gallery {

class SnackbarPage final : public Page {
public:
    static constexpr PageInfo info{
        .name = "Snackbar",
        .group = "反馈",
        .description = "显示定时消息或带操作的常驻消息。",
        .code = "SnackbarRequest{.message = \"已保存更改\"}",
    };

    explicit SnackbarPage(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, preview()));
    }

private:
    Element preview() {
        return Row().spacing(12.0f).children({
            action("定时消息",
                   [this] {
                       SnackbarRequest message;
                       message.message = "已保存更改";
                       Application::current().snackbarService().show(std::move(message),
                                                                     rootWindow());
                   }),
            action("带操作的消息",
                   [this] {
                       SnackbarRequest message;
                       message.message = "已归档邮件";
                       message.actionLabel = "撤销";
                       message.onAction = Command([] { log(LogLevel::Info, "Undo archive"); });
                       message.timeout = SnackbarTimeout::Indefinite;
                       message.closeIcon = true;
                       Application::current().snackbarService().show(std::move(message),
                                                                     rootWindow());
                   }),
        });
    }
};

} // namespace gallery
