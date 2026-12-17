# SnackbarService：有队列的窗口通知

[手册](../README.md) · [声明](../../../include/jewel/ui/snackbar_service.hpp) · [结果枚举](../../../include/jewel/ui/controls/snackbar_result.hpp) · [行为测试](../../../tests/unit/ui/snackbar_service_tests.cpp)

应用中从 `Application::current().snackbarService()` 获取服务。它在 UI 线程按窗口组织消息，不持有窗口的所有权。一个窗口最多显示一条，不同窗口互不阻塞。仅需立即覆盖上一条时，也可以直接用 [Snackbar](../controls/Snackbar.md)；同一窗口不要让两套逻辑同时调度。

## `SnackbarTicket show(SnackbarRequest request, Window* target = nullptr)`

`request` 按值传入。省略目标时取当前活动窗口；没有可用窗口或窗口已关闭会抛出 `jewel::Error`，错误码 `InvalidHandle`。后台任务完成后先投递回 UI 线程，并确认原窗口仍打开，避免把通知送到另一个刚取得焦点的窗口。

```cpp
#include <jewel/ui/application.hpp>
#include <jewel/ui/snackbar_service.hpp>
#include <jewel/ui/window.hpp>

jewel::SnackbarTicket reportSync(jewel::Window& owner, int count) {
    jewel::SnackbarRequest r;
    r.message = "已同步 " + std::to_string(count) + " 项";
    r.policy = jewel::SnackbarPolicy::Coalesce;
    r.key = "document-sync";
    return jewel::Application::current().snackbarService().show(std::move(r), &owner);
}
```

连续调用 `reportSync(owner, 1)`、`reportSync(owner, 2)`：若第一条仍在显示且没有收起，则文字原地更新，第一条以 `Replaced` 结束，第二次调用返回**新凭据**。继续用旧凭据 `dismiss` 不会关闭新消息。

## SnackbarRequest 字段

| 字段 | 类型与默认值 | 生效规则 |
| --- | --- | --- |
| `message` | `std::string`，空 | UTF-8 消息；换行和长度影响自动驻留时间 |
| `actionLabel` | `std::string`，空 | 非空才有动作按钮。是否自动保留看文字，不只看有没有回调 |
| `onAction` | `Command`，空 | 动作激活时先执行命令，再通知 `onClosed(Action)`；不要在两个地方重复执行同一业务动作 |
| `closeIcon` | `bool`，`false` | 强制显示关闭图标。没有动作且不自动收起时服务也会补上关闭入口 |
| `timeout` | `SnackbarTimeout::Auto` | 可改为 `Short`、`Long` 或 `Indefinite` |
| `duration` | `optional<milliseconds>`，空 | 一旦提供就优先于 `timeout`。正值按指定时间，零或负值表示不自动收起 |
| `policy` | `SnackbarPolicy::Queue` | 对当前和等待项的处理策略，见下表 |
| `priority` | `SnackbarPriority::Normal` | `High` 优先于 `Normal`，再到 `Low`。普通入队不会抢占已显示的消息 |
| `key` | `std::string`，空 | `Coalesce` 的匹配键。按任务或文档划分，避免无关通知合并 |
| `onClosed` | `std::function<void(SnackbarResult)>`，空 | 请求结束时报告结果；队列淘汰也可能在 `show` 返回前发生 |

## 驻留计时

未指定 `duration` 时，`Short` 是 `kShortTimeout`（4 秒），`Long` 是 `kLongTimeout`（10 秒），`Indefinite` 一直保留。`Auto` 按下列顺序匹配：

1. 动作文字非空：一直保留，等待操作。
2. 包含换行或超过 60 个 Unicode 码点：10 秒。恰好 60 个码点且不换行不属于长消息。
3. 其他：4 秒。

排队不消耗驻留时间。正常显示时从出现过渡完成后开始计时；指针悬停或焦点位于消息条时暂停，离开后继续剩余时间。合并当前项会刷新计时。普通窗口自动推进，无需额外计时器；独立宿主可 `tick(FrameTimePoint now = FrameClock::now())`，测试应使用单调递增时间。

## 插入与淘汰

| 策略 | 当前项 | 等待项 |
| --- | --- | --- |
| `Queue` | 继续显示 | 按优先级插入，同级先到先显示 |
| `Replace` | 请求以 `Replaced` 收起 | 清空等待项并分别报告 `Replaced`，新请求排到最前；旧项退出完成后再显示 |
| `Coalesce` | 非空键匹配仍在显示的当前项时，替换内容和回调 | 否则原位替换首个同键等待项；空键或没有匹配就普通入队 |

`maxQueued()` 默认 **16**，按窗口计，不含当前项。`maxQueued(n)` 更改上限，普通入队后从队尾淘汰超额项并通知 `Cancelled`。同优先级已满时，最新到达的一项可能立刻被淘汰。设为 0 时，普通请求会在取出显示之前就被裁掉；这不是“仅覆盖当前项”，后一需求应使用 `Replace`。

## 凭据和关闭

`SnackbarTicket::id == 0` 表示空凭据；非零只表示分配过编号，不证明仍在显示。不要用编号自行构造请求，也不要在不同服务之间混用。

| 调用 | 行为 |
| --- | --- |
| `isShowing(window)` | 正在收起时已经为假 |
| `currentTicket(window)` | 过渡期间仍可能返回旧凭据，无当前项时为空 |
| `queuedCount(window)` | 尚未显示的条数，不含当前项 |
| `dismiss(ticket, result)` | 当前项播放退出过渡；等待项立即移除并回调；失效凭据无操作 |
| `dismissCurrent(window, result)` | 只收起当前项，保留队列 |
| `dismissAll(window, result)` | 清除此窗当前项和等待项 |
| `dismissAll(result)` | 影响所有窗口，适合结束整个业务会话 |

以上关闭方法的 `result` 均默认 `Dismissed`。自动到期为 `TimedOut`，窗口关闭清理为 `Cancelled`。回调可能触发新的 `show`；不要在回调之后继续假定当前凭据未变。
