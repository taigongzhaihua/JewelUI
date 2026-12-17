# 完整示例：后台计算、取消与 UI 线程交付

[手册](../README.md) · [Scheduler](../core/Scheduler.md) · [Dispatcher](../core/Dispatcher.md) · [AsyncValue](../core/AsyncValue.md)

这个控制台示例不创建窗口，用主线程上的调度器模拟 UI 队列。它分别验证成功和提前取消：工作线程只计算数字，状态在主线程更新。按首页的 CMake 配置用本例替换 `main.cpp`，建议启用断言。

```cpp
#include <jewel/core/async_value.hpp>
#include <jewel/core/dispatcher.hpp>
#include <jewel/core/scheduler.hpp>
#include <cassert>
#include <chrono>
#include <future>
#include <iostream>
#include <memory>
#include <optional>
#include <vector>

void startSummary(jewel::Dispatcher& ui, jewel::AsyncValue<int> state,
                  std::stop_token token, std::shared_ptr<std::promise<void>> posted) {
    state.setLoading();
    jewel::Scheduler::instance().post(jewel::Lane::Compute,
        [&ui, state, posted] {
            const auto stop = jewel::currentStopToken();
            std::optional<int> result;
            if (!stop.stop_requested()) result = 12 + 18 + 25;
            ui.post([state, result, stop] {
                if (stop.stop_requested() || !result) state.reset();
                else state.setValue(*result);
            });
            posted->set_value();
        }, token);
}

int main() {
    using namespace jewel;
    Dispatcher ui;
    AsyncValue<int> state;
    std::vector<AsyncState> history;
    auto watch = state.subscribe([&](const AsyncValue<int>& status) {
        assert(ui.checkAccess());
        history.push_back(status.state());
        std::cout << toString(status.state()) << '\n';
    });
    for (bool cancel : {false, true}) {
        std::stop_source source;
        if (cancel) source.request_stop();
        auto posted = std::make_shared<std::promise<void>>();
        auto ready = posted->get_future();
        startSummary(ui, state, source.get_token(), posted);
        if (ready.wait_for(std::chrono::seconds(5)) != std::future_status::ready) {
            std::cerr << "工作未按时入队\n";
            Scheduler::instance().shutdown();
            return 1;
        }
        ready.get();
        const auto executed = ui.runPending();
        assert(executed == 1);
        if (!cancel) assert(state.value() == 55);
        else assert(!state.value());
    }
    Scheduler::instance().shutdown();
    assert((history == std::vector<AsyncState>{AsyncState::Idle, AsyncState::Loading,
        AsyncState::Success, AsyncState::Loading, AsyncState::Idle}));
}
```

## 运行时观察

| 次序 | 输出 | 原因 |
| --- | --- | --- |
| 1 | `Idle` | `subscribe` 立即传入当前状态 |
| 2、3 | `Loading` → `Success` | 主线程开始请求，工作线程提交结果，主线程执行队列后得到 55 |
| 4、5 | `Loading` → `Idle` | `post` 不跳过已取消的工作；回调主动检查令牌并清空状态 |

第二次检查令牌放在 UI 回调内，因为用户也可能在计算完成后、交付之前取消。此例把取消解释为恢复空闲；实际界面若要保留上次成功结果，应在业务模型中明确保存并恢复它。

**不要把这里的等待循环复制到 GUI。** `ready` 只表示回调已经排队，不等待 UI 执行它，所以控制台可以先等待再调用 `runPending()`。真实应用已有消息循环，应让事件处理器立即返回，不在 UI 线程等待工作，也不要在关闭单个窗口时停止全局线程池。示例在独立进程退出前才关闭工作池，避免后台继续使用已销毁的 `ui`。
