#pragma once

#include <jewel/core/async_value.hpp>
#include <jewel/core/scheduler.hpp>
#include <jewel/ui/controls/progress_bar.hpp>
#include <jewel/ui/controls/toggle_switch.hpp>

#include <chrono>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <utility>

#include "../control_page.hpp"

namespace gallery {

class AsyncPage final : public jewel::Page {
public:
    static constexpr PageInfo info{
        .name = "Async",
        .group = "框架",
        .description = "演示 Scheduler 后台工作、Dispatcher 回投 UI 线程，以及 AsyncValue 的 Loading/Success/Error 状态。",
        .sourcePath = "samples/control_gallery/pages/async_page.hpp",
    };

    explicit AsyncPage(Dispatcher& dispatcher) : jewel::Page(dispatcher) {
        bridge_->dispatcher = &dispatcher;
        key(info.name);
        title("异步与调度");
        watch_ = result_.subscribe([this](const AsyncValue<std::string>& value) {
            using enum AsyncState;
            switch (value.state()) {
            case Idle:
                summary_.set("Idle · 尚未开始");
                running_.set(false);
                progress_.set(0.0f);
                break;
            case Loading:
                summary_.set("Loading · 后台线程正在计算…");
                running_.set(true);
                break;
            case Success:
                summary_.set("Success · " + value.value().value_or(std::string{}));
                running_.set(false);
                progress_.set(100.0f);
                break;
            case Error:
                summary_.set("Error · " + value.error());
                running_.set(false);
                break;
            }
        });
        content(exampleLayout(info, examples()));
    }

    ~AsyncPage() override {
        if (cancel_) {
            cancel_->request_stop();
        }
        std::lock_guard<std::mutex> lock(bridge_->mutex);
        bridge_->dispatcher = nullptr;
    }

private:
    struct UiBridge {
        std::mutex mutex;
        Dispatcher* dispatcher = nullptr;
    };

    template <class F>
    static void postToUi(const std::shared_ptr<UiBridge>& bridge, F&& callback) {
        std::lock_guard<std::mutex> lock(bridge->mutex);
        if (bridge->dispatcher != nullptr) {
            bridge->dispatcher->post(std::forward<F>(callback));
        }
    }

    AsyncValue<std::string> result_;
    Property<std::string> summary_{"Idle · 尚未开始"};
    Property<float> progress_{0.0f};
    Property<bool> running_{false};
    Property<bool> failNext_{false};
    Subscription watch_;
    std::optional<std::stop_source> cancel_;
    std::shared_ptr<UiBridge> bridge_{std::make_shared<UiBridge>()};
    int job_ = 0;

    void startJob() {
        if (running_.get()) {
            return;
        }
        const int job = ++job_;
        cancel_.emplace();
        const std::stop_token token = cancel_->get_token();
        progress_.set(0.0f);
        result_.reset();
        result_.setLoading();
        const bool fail = failNext_.get();
        WeakRef<Widget> weak = weakSelf();
        std::shared_ptr<UiBridge> bridge = bridge_;
        Scheduler::instance().post(
            Lane::Compute,
            [weak, bridge, job, token, fail] {
                const auto reportCancelled = [&] {
                    postToUi(bridge, [weak, job] {
                        if (Ref<Widget> alive = weak.lock()) {
                            if (auto* page = dynamic_cast<AsyncPage*>(alive.get())) {
                                page->reportCancelled(job);
                            }
                        }
                    });
                };
                for (int step = 1; step <= 8; ++step) {
                    if (token.stop_requested()) {
                        reportCancelled();
                        return;
                    }
                    for (int slice = 0; slice < 7; ++slice) {
                        if (token.stop_requested()) {
                            reportCancelled();
                            return;
                        }
                        std::this_thread::sleep_for(std::chrono::milliseconds(10));
                    }
                    postToUi(bridge, [weak, job, step] {
                        if (Ref<Widget> alive = weak.lock()) {
                            if (auto* page = dynamic_cast<AsyncPage*>(alive.get())) {
                                page->reportProgress(job, step);
                            }
                        }
                    });
                }
                if (token.stop_requested()) {
                    reportCancelled();
                    return;
                }
                postToUi(bridge, [weak, job, fail, token] {
                    if (Ref<Widget> alive = weak.lock()) {
                        if (auto* page = dynamic_cast<AsyncPage*>(alive.get())) {
                            if (token.stop_requested()) {
                                page->reportCancelled(job);
                            } else {
                                page->finishJob(job, fail);
                            }
                        }
                    }
                });
            },
            token);
    }

    void cancelJob() {
        if (running_.get() && cancel_) {
            cancel_->request_stop();
        }
    }

    void reportProgress(int job, int step) {
        if (job != job_ || !running_.get()) {
            return;
        }
        progress_.set(static_cast<float>(step) * 12.5f);
    }

    void finishJob(int job, bool fail) {
        if (job != job_) {
            return;
        }
        if (fail) {
            result_.setError("模拟失败：后台响应超时");
        } else {
            result_.setValue("已同步 128 条记录");
        }
    }

    void reportCancelled(int job) {
        if (job == job_ && running_.get()) {
            result_.setError("已取消");
        }
    }

    Element preview() {
        return Column() | Spacing << 12.0f | Children << Elements{
            Row() | Spacing << 12.0f | Children << Elements{
                Button("开始后台计算") | Variant << "primary" | Enabled
                    << bind(running_).map([](bool busy) { return !busy; })
                    | OnCommand << [this] { startJob(); },
                Button("取消") | Variant << subtleButtonVariant() | Enabled << bind(running_)
                    | OnCommand << [this] { cancelJob(); },
                ToggleSwitch() | Checked << bindTwoWay(failNext_) | Name << "模拟失败",
                text("模拟失败", Scale::BodyMedium),
            },
            ProgressBar() | Minimum << 0.0f | Maximum << 100.0f | Value << bind(progress_)
                | MinWidth << 360.0f | MaxWidth << 360.0f
                | properties::HorizontalAlignment << HorizontalAlignment::Left,
            text(bind(summary_), Scale::TitleMedium),
            text("Scheduler::post 在计算通道里模拟耗时步骤；每步通过 Dispatcher::post 回到 UI 线程，"
                 "结果写入 AsyncValue 后由状态面板统一刷新。",
                 Scale::BodySmall),
        };
    }

    std::vector<DemoCase> examples() {
        return {
            demoCase(
                "后台工作与 UI 状态",
                "AsyncValue<std::string> result;\n"
                "std::stop_source cancel;\n"
                "const std::stop_token token = cancel.get_token();\n"
                "WeakRef<Widget> weak = weakSelf();\n"
                "Dispatcher* ui = &dispatcher();\n"
                "result.setLoading();\n"
                "Scheduler::instance().post(Lane::Compute, [ui, weak, token] {\n"
                "    for (int step = 1; step <= 8; ++step) {\n"
                "        if (token.stop_requested()) {  // 取消在下一步生效\n"
                "            ui->post([weak] { /* 回 UI 线程写入「已取消」 */ });\n"
                "            return;\n"
                "        }\n"
                "        std::this_thread::sleep_for(std::chrono::milliseconds(70));\n"
                "        ui->post([weak, step] { /* 回 UI 线程更新进度条 */ });\n"
                "    }\n"
                "    ui->post([weak] { /* 完成后 result.setValue(...) */ });\n"
                "}, token);",
                preview(),
                "后台线程只做计算并投递结果，AsyncValue 与控件的订阅回调留在 UI 线程执行；"
                "每步之间检查 stop_token，点击取消会在下一步以「已取消」结束。"),
        };
    }
};

} // namespace gallery
