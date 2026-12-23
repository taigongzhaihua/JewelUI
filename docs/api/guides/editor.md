# 完整示例：编辑名称、确认应用、显示结果

[手册](../README.md) · [绑定](../core.md) · [按钮](../controls/Button.md) · [对话框](../controls/Dialog.md) · [通知服务](../ui/SnackbarService.md)

将下面代码作为手册首页 CMake 示例的 `main.cpp`。应用只在内存中修改窗口标题，不写磁盘。输入框编辑的是草稿，窗口标题代表已确认的值。这样取消对话框不会误提交修改，也不必手动回滚。

```cpp
#include <jewel/core/binding.hpp>
#include <jewel/ui/application.hpp>
#include <jewel/ui/command.hpp>
#include <jewel/ui/controls/button.hpp>
#include <jewel/ui/controls/dialog.hpp>
#include <jewel/ui/controls/stack.hpp>
#include <jewel/ui/controls/text_box.hpp>
#include <jewel/ui/snackbar_service.hpp>
#include <jewel/ui/window.hpp>
#include <jewel/ui/properties.hpp>

class Editor final : public jewel::Application {
    jewel::Property<std::string> draft_{"未命名"};
    jewel::Ref<jewel::Window> window_;

    void notify(std::string message) {
        jewel::SnackbarRequest request;
        request.message = std::move(message);
        request.key = "rename";
        request.policy = jewel::SnackbarPolicy::Coalesce;
        snackbarService().show(std::move(request), window_.get());
    }

    void confirm() {
        const auto name = draft_.get();
        if (name.empty()) {
            notify("名称不能为空");
            return;
        }
        if (name == window_->title()) {
            notify("名称没有变化");
            return;
        }
        auto dialog = jewel::Ref<jewel::Dialog>(new jewel::Dialog());
        dialog->title("应用新名称？")
            .message(name)
            .actions({{"取消", jewel::DialogResult::Cancel},
                      {"应用", jewel::DialogResult::OK}})
            .onClosed([this, name](jewel::DialogResult result) {
                if (result != jewel::DialogResult::OK || window_->isClosed()) return;
                window_->title(name);
                notify("已更新名称");
            });
        window_->presentDialog(dialog);
    }

    void onStart() override {
        using namespace jewel;
        window_ = Ref<Window>(new Window());
        window_->title(draft_.get()).resize(480.0f, 320.0f);
        window_->content(Column().spacing(12.0f).children({
            TextBox() | properties::Text << bindTwoWay(draft_),
            Button("应用名称") | properties::OnCommand << [this] { confirm(); }
        }));
        window_->show();
    }
};

int main(int argc, char** argv) {
    return jewel::Application::run<Editor>(argc, argv);
}
```

## 数据和回调为什么这样保存

1. `draft_` 是应用成员，先构造、后于窗口析构。若它是 `onStart` 局部变量，界面开始接收输入时绑定源已经销毁。
2. `confirm()` 读取一次快照，既用于对话框正文，也按值捕获给关闭回调。即使其他逻辑改变草稿，也不会提交用户没有确认过的内容。
3. 窗口托管对话框，应用持有窗口。这里捕获的 `this` 是活到窗口清理结束的应用对象；迁移到可卸载页面时需要重新考虑所有权，不能原样捕获页面裸指针。
4. 消息都使用同一个业务键，连续校验失败只刷新提示，不会积累一串旧消息。窗口显式传入，不依赖当时的活动窗口。

## 手工验证

| 操作 | 预期 |
| --- | --- |
| 启动后直接点“应用名称” | 提示名称未变化，没有确认框 |
| 清空输入再点按钮 | 提示不能为空，标题仍为“未命名” |
| 输入“预算表”，点击应用，再按 Esc | 对话框消失，草稿仍为“预算表”，标题不变 |
| 再次点击，确认应用 | 标题变为“预算表”，出现成功提示 |
| 对话框仍打开时关闭窗口 | 不提交草稿，不在关闭后的窗口上创建消息 |
