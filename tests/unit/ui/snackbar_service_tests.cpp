// SnackbarService：队列、存留策略、替换/合并、暂停与窗口关闭清理。

#include <catch_amalgamated.hpp>
#include <jewel/core/frame_clock.hpp>
#include <jewel/core/result.hpp>
#include <jewel/ui/command.hpp>
#include <jewel/ui/controls/snackbar.hpp>
#include <jewel/ui/input.hpp>
#include <jewel/ui/snackbar_service.hpp>
#include <jewel/ui/window.hpp>

#include "ui/input_internal.hpp"
#include "ui/internal.hpp"

#include <chrono>
#include <string>
#include <vector>

using jewel::Command;
using jewel::Dispatcher;
using jewel::FrameClock;
using jewel::FrameTimePoint;
using jewel::InputRouter;
using jewel::Point;
using jewel::Rect;
using jewel::Ref;
using jewel::Snackbar;
using jewel::SnackbarPolicy;
using jewel::SnackbarPriority;
using jewel::SnackbarRequest;
using jewel::SnackbarResult;
using jewel::SnackbarService;
using jewel::SnackbarTicket;
using jewel::SnackbarTimeout;
using jewel::Window;
using jewel::WindowOptions;

using namespace std::chrono_literals;

namespace {

void layoutWindow(Window& window, float width, float height) {
    jewel::detail::measureWidget(window, jewel::Size{width, height});
    jewel::detail::arrangeWidget(window, Rect{0.0f, 0.0f, width, height});
}

} // namespace

TEST_CASE("Snackbar retention auto-resolves and expires with TimedOut", "[snackbarservice]") {
    Dispatcher dispatcher;
    Ref<Window> window(new Window(WindowOptions{}, dispatcher));
    SnackbarService service;

    std::vector<SnackbarResult> results;
    const SnackbarTicket shortTicket = service.show(
        SnackbarRequest{
            .message = "短消息",
            .onClosed = [&results](SnackbarResult result) { results.push_back(result); },
        },
        window.get());
    REQUIRE(shortTicket);
    CHECK(service.isShowing(*window));
    CHECK(service.currentTicket(*window) == shortTicket);
    REQUIRE(window->currentSnackbar() != nullptr);
    CHECK_FALSE(window->currentSnackbar()->closeIcon());

    const FrameTimePoint base = FrameClock::now();
    service.tick(base); // 出现过渡已完成（无原生窗口）：开始计时。
    service.tick(base + 3999ms);
    CHECK(service.isShowing(*window));
    CHECK(results.empty());
    service.tick(base + 4000ms);
    CHECK_FALSE(service.isShowing(*window));
    REQUIRE(results.size() == 1);
    CHECK(results[0] == SnackbarResult::TimedOut);
    CHECK(window->currentSnackbar() == nullptr);

    // 带动作的消息条按 MD3 不自动收起；动作激活以 Action 结束并先调用 onAction。
    results.clear();
    int actions = 0;
    const SnackbarTicket actionTicket = service.show(
        SnackbarRequest{
            .message = "已删除",
            .actionLabel = "撤销",
            .onAction = Command([&actions] { ++actions; }),
            .onClosed = [&results](SnackbarResult result) { results.push_back(result); },
        },
        window.get());
    REQUIRE(actionTicket);
    CHECK_FALSE(window->currentSnackbar()->closeIcon());
    const FrameTimePoint actionBase = FrameClock::now();
    service.tick(actionBase);
    service.tick(actionBase + 3h);
    CHECK(service.isShowing(*window));
    CHECK(results.empty());
    window->currentSnackbar()->close(SnackbarResult::Action);
    CHECK(actions == 1);
    REQUIRE(results.size() == 1);
    CHECK(results[0] == SnackbarResult::Action);

    // 显式 Long 与多行文本：10 秒。
    results.clear();
    service.show(
        SnackbarRequest{
            .message = "第一行\n第二行",
            .onClosed = [&results](SnackbarResult result) { results.push_back(result); },
        },
        window.get());
    const FrameTimePoint longBase = FrameClock::now();
    service.tick(longBase);
    service.tick(longBase + 9999ms);
    CHECK(service.isShowing(*window));
    CHECK(results.empty());
    service.tick(longBase + 10000ms);
    REQUIRE(results.size() == 1);
    CHECK(results[0] == SnackbarResult::TimedOut);

    // 显式 Short 覆盖“带动作不自动收起”：仍然 4 秒超时。
    results.clear();
    service.show(
        SnackbarRequest{
            .message = "显式短时",
            .actionLabel = "知道了",
            .timeout = SnackbarTimeout::Short,
            .onClosed = [&results](SnackbarResult result) { results.push_back(result); },
        },
        window.get());
    const FrameTimePoint explicitBase = FrameClock::now();
    service.tick(explicitBase);
    service.tick(explicitBase + 3999ms);
    CHECK(service.isShowing(*window));
    service.tick(explicitBase + 4000ms);
    REQUIRE(results.size() == 1);
    CHECK(results[0] == SnackbarResult::TimedOut);

    // Indefinite 且没有动作：自动补关闭按钮，永不超时，手动收起为 Dismissed。
    results.clear();
    service.show(
        SnackbarRequest{
            .message = "常驻消息",
            .timeout = SnackbarTimeout::Indefinite,
            .onClosed = [&results](SnackbarResult result) { results.push_back(result); },
        },
        window.get());
    REQUIRE(window->currentSnackbar() != nullptr);
    CHECK(window->currentSnackbar()->closeIcon());
    const FrameTimePoint indefiniteBase = FrameClock::now();
    service.tick(indefiniteBase + 1h);
    CHECK(service.isShowing(*window));
    CHECK(results.empty());
    service.dismissCurrent(*window);
    REQUIRE(results.size() == 1);
    CHECK(results[0] == SnackbarResult::Dismissed);
    CHECK_FALSE(service.isShowing(*window));

    // 显式时长覆盖：负值按不自动收起，同样补关闭按钮。
    service.show(SnackbarRequest{.message = "负时长", .duration = -5ms}, window.get());
    REQUIRE(window->currentSnackbar() != nullptr);
    CHECK(window->currentSnackbar()->closeIcon());
    service.dismissAll(*window);
}

TEST_CASE("SnackbarService queues messages and starts the next after the current ends",
          "[snackbarservice]") {
    Dispatcher dispatcher;
    Ref<Window> window(new Window(WindowOptions{}, dispatcher));
    SnackbarService service;

    std::vector<SnackbarResult> first;
    std::vector<SnackbarResult> second;
    std::vector<SnackbarResult> third;
    int actions = 0;
    const SnackbarTicket t1 = service.show(
        SnackbarRequest{
            .message = "第一条",
            .duration = 100ms,
            .onClosed = [&first](SnackbarResult result) { first.push_back(result); },
        },
        window.get());
    const SnackbarTicket t2 = service.show(
        SnackbarRequest{
            .message = "第二条",
            .actionLabel = "查看",
            .onAction = Command([&actions] { ++actions; }),
            .timeout = SnackbarTimeout::Indefinite,
            .onClosed = [&second](SnackbarResult result) { second.push_back(result); },
        },
        window.get());
    const SnackbarTicket t3 = service.show(
        SnackbarRequest{
            .message = "第三条",
            .timeout = SnackbarTimeout::Indefinite,
            .onClosed = [&third](SnackbarResult result) { third.push_back(result); },
        },
        window.get());

    CHECK(service.isShowing(*window));
    CHECK(service.queuedCount(*window) == 2);
    CHECK(service.currentTicket(*window) == t1);
    REQUIRE(window->currentSnackbar() != nullptr);
    CHECK(window->currentSnackbar()->text() == "第一条");

    const FrameTimePoint base = FrameClock::now();
    service.tick(base);
    service.tick(base + 100ms);
    REQUIRE(first.size() == 1);
    CHECK(first[0] == SnackbarResult::TimedOut);
    REQUIRE(window->currentSnackbar() != nullptr);
    CHECK(window->currentSnackbar()->text() == "第二条");
    CHECK(service.currentTicket(*window) == t2);
    CHECK(service.queuedCount(*window) == 1);

    window->currentSnackbar()->close(SnackbarResult::Action);
    CHECK(actions == 1);
    REQUIRE(second.size() == 1);
    CHECK(second[0] == SnackbarResult::Action);
    REQUIRE(window->currentSnackbar() != nullptr);
    CHECK(window->currentSnackbar()->text() == "第三条");
    CHECK(service.currentTicket(*window) == t3);
    CHECK(service.queuedCount(*window) == 0);

    service.dismiss(t3, SnackbarResult::Dismissed);
    REQUIRE(third.size() == 1);
    CHECK(third[0] == SnackbarResult::Dismissed);
    CHECK_FALSE(service.isShowing(*window));
    CHECK(window->currentSnackbar() == nullptr);

    // 已结束或未知的凭据不再产生任何效果。
    service.dismiss(t1);
    service.dismiss(t3);
    service.dismiss(SnackbarTicket{999999});
    CHECK(third.size() == 1);
}

TEST_CASE("Replace policy supersedes the current and queued messages", "[snackbarservice]") {
    Dispatcher dispatcher;
    Ref<Window> window(new Window(WindowOptions{}, dispatcher));
    SnackbarService service;

    std::vector<SnackbarResult> current;
    std::vector<SnackbarResult> queued;
    std::vector<SnackbarResult> replacement;
    service.show(
        SnackbarRequest{
            .message = "旧当前",
            .timeout = SnackbarTimeout::Indefinite,
            .onClosed = [&current](SnackbarResult result) { current.push_back(result); },
        },
        window.get());
    service.show(
        SnackbarRequest{
            .message = "旧排队",
            .timeout = SnackbarTimeout::Indefinite,
            .onClosed = [&queued](SnackbarResult result) { queued.push_back(result); },
        },
        window.get());
    CHECK(service.queuedCount(*window) == 1);

    const SnackbarTicket ticket = service.show(
        SnackbarRequest{
            .message = "新消息",
            .timeout = SnackbarTimeout::Indefinite,
            .policy = SnackbarPolicy::Replace,
            .onClosed = [&replacement](SnackbarResult result) { replacement.push_back(result); },
        },
        window.get());
    REQUIRE(ticket);
    REQUIRE(queued.size() == 1);
    CHECK(queued[0] == SnackbarResult::Replaced);
    REQUIRE(current.size() == 1);
    CHECK(current[0] == SnackbarResult::Replaced);
    CHECK(service.isShowing(*window));
    CHECK(service.currentTicket(*window) == ticket);
    CHECK(service.queuedCount(*window) == 0);
    REQUIRE(window->currentSnackbar() != nullptr);
    CHECK(window->currentSnackbar()->text() == "新消息");
    CHECK(replacement.empty());
}

TEST_CASE("Coalesce merges queued entries and refreshes the visible message", "[snackbarservice]") {
    Dispatcher dispatcher;
    Ref<Window> window(new Window(WindowOptions{}, dispatcher));
    SnackbarService service;

    std::vector<SnackbarResult> current;
    std::vector<SnackbarResult> firstSync;
    std::vector<SnackbarResult> secondSync;
    std::vector<SnackbarResult> thirdSync;
    service.show(
        SnackbarRequest{
            .message = "当前",
            .timeout = SnackbarTimeout::Indefinite,
            .onClosed = [&current](SnackbarResult result) { current.push_back(result); },
        },
        window.get());
    const SnackbarTicket sync1 = service.show(
        SnackbarRequest{
            .message = "同步 1",
            .timeout = SnackbarTimeout::Indefinite,
            .policy = SnackbarPolicy::Coalesce,
            .key = "sync",
            .onClosed = [&firstSync](SnackbarResult result) { firstSync.push_back(result); },
        },
        window.get());
    CHECK(service.queuedCount(*window) == 1);

    const SnackbarTicket sync2 = service.show(
        SnackbarRequest{
            .message = "同步 2",
            .timeout = SnackbarTimeout::Indefinite,
            .policy = SnackbarPolicy::Coalesce,
            .key = "sync",
            .onClosed = [&secondSync](SnackbarResult result) { secondSync.push_back(result); },
        },
        window.get());
    REQUIRE(sync2);
    CHECK(sync2 != sync1);
    REQUIRE(firstSync.size() == 1);
    CHECK(firstSync[0] == SnackbarResult::Replaced);
    CHECK(service.queuedCount(*window) == 1);

    service.dismiss(service.currentTicket(*window));
    REQUIRE(current.size() == 1);
    CHECK(current[0] == SnackbarResult::Dismissed);
    REQUIRE(window->currentSnackbar() != nullptr);
    CHECK(window->currentSnackbar()->text() == "同步 2");
    CHECK(service.currentTicket(*window) == sync2);

    // 正在显示的同 key 消息：原地刷新内容并重置计时，不新增排队项。
    Snackbar* before = window->currentSnackbar();
    const SnackbarTicket sync3 = service.show(
        SnackbarRequest{
            .message = "同步 3",
            .duration = 100ms,
            .policy = SnackbarPolicy::Coalesce,
            .key = "sync",
            .onClosed = [&thirdSync](SnackbarResult result) { thirdSync.push_back(result); },
        },
        window.get());
    REQUIRE(sync3);
    CHECK(window->currentSnackbar() == before);
    CHECK(window->currentSnackbar()->text() == "同步 3");
    CHECK(service.currentTicket(*window) == sync3);
    CHECK(service.queuedCount(*window) == 0);
    REQUIRE(secondSync.size() == 1);
    CHECK(secondSync[0] == SnackbarResult::Replaced);
    CHECK(thirdSync.empty());

    const FrameTimePoint after = FrameClock::now();
    service.tick(after + 40ms);
    CHECK(service.isShowing(*window));
    CHECK(thirdSync.empty());
    service.tick(after + 300ms);
    REQUIRE(thirdSync.size() == 1);
    CHECK(thirdSync[0] == SnackbarResult::TimedOut);
}

TEST_CASE("SnackbarService orders by priority and bounds the queue", "[snackbarservice]") {
    Dispatcher dispatcher;
    Ref<Window> window(new Window(WindowOptions{}, dispatcher));
    SnackbarService service;

    service.show(
        SnackbarRequest{.message = "当前", .timeout = SnackbarTimeout::Indefinite}, window.get());
    service.show(
        SnackbarRequest{.message = "低", .timeout = SnackbarTimeout::Indefinite,
                        .priority = SnackbarPriority::Low},
        window.get());
    service.show(
        SnackbarRequest{.message = "普通一", .timeout = SnackbarTimeout::Indefinite,
                        .priority = SnackbarPriority::Normal},
        window.get());
    service.show(
        SnackbarRequest{.message = "高", .timeout = SnackbarTimeout::Indefinite,
                        .priority = SnackbarPriority::High},
        window.get());
    service.show(
        SnackbarRequest{.message = "普通二", .timeout = SnackbarTimeout::Indefinite,
                        .priority = SnackbarPriority::Normal},
        window.get());
    CHECK(service.queuedCount(*window) == 4);

    REQUIRE(window->currentSnackbar() != nullptr);
    CHECK(window->currentSnackbar()->text() == "当前");
    service.dismiss(service.currentTicket(*window));
    REQUIRE(window->currentSnackbar() != nullptr);
    CHECK(window->currentSnackbar()->text() == "高");
    service.dismiss(service.currentTicket(*window));
    REQUIRE(window->currentSnackbar() != nullptr);
    CHECK(window->currentSnackbar()->text() == "普通一");
    service.dismiss(service.currentTicket(*window));
    REQUIRE(window->currentSnackbar() != nullptr);
    CHECK(window->currentSnackbar()->text() == "普通二");
    service.dismiss(service.currentTicket(*window));
    REQUIRE(window->currentSnackbar() != nullptr);
    CHECK(window->currentSnackbar()->text() == "低");
    service.dismissAll(*window);

    // 队列上限：超出时丢弃最低优先级、最晚到达的排队项并以 Cancelled 回调。
    service.maxQueued(2);
    CHECK(service.maxQueued() == 2);
    std::vector<SnackbarResult> dropped;
    service.show(
        SnackbarRequest{.message = "占用", .timeout = SnackbarTimeout::Indefinite}, window.get());
    service.show(
        SnackbarRequest{.message = "低", .timeout = SnackbarTimeout::Indefinite,
                        .priority = SnackbarPriority::Low,
                        .onClosed = [&dropped](SnackbarResult result) {
                            dropped.push_back(result);
                        }},
        window.get());
    service.show(
        SnackbarRequest{.message = "高", .timeout = SnackbarTimeout::Indefinite,
                        .priority = SnackbarPriority::High},
        window.get());
    service.show(
        SnackbarRequest{.message = "普通", .timeout = SnackbarTimeout::Indefinite,
                        .priority = SnackbarPriority::Normal},
        window.get());
    CHECK(service.queuedCount(*window) == 2);
    REQUIRE(dropped.size() == 1);
    CHECK(dropped[0] == SnackbarResult::Cancelled);
    service.dismiss(service.currentTicket(*window));
    REQUIRE(window->currentSnackbar() != nullptr);
    CHECK(window->currentSnackbar()->text() == "高");
    service.dismiss(service.currentTicket(*window));
    REQUIRE(window->currentSnackbar() != nullptr);
    CHECK(window->currentSnackbar()->text() == "普通");
    service.dismissAll(*window);
}

TEST_CASE("SnackbarService pauses retention while hovered or focused", "[snackbarservice]") {
    Dispatcher dispatcher;
    Ref<Window> window(new Window(WindowOptions{}, dispatcher));
    SnackbarService service;

    std::vector<SnackbarResult> results;
    service.show(
        SnackbarRequest{
            .message = "暂停测试",
            .duration = 1000ms,
            .onClosed = [&results](SnackbarResult result) { results.push_back(result); },
        },
        window.get());
    REQUIRE(window->currentSnackbar() != nullptr);
    layoutWindow(*window, 400.0f, 300.0f);
    InputRouter* router = jewel::detail::InputAccess::router(*window);
    REQUIRE(router != nullptr);

    const FrameTimePoint base = FrameClock::now();
    service.tick(base);
    // 指针移到卡片上：悬停暂停计时，剩余时间停在 400ms。
    router->pointerMove(Point{200.0f, 260.0f});
    Snackbar* snackbar = window->currentSnackbar();
    REQUIRE(snackbar != nullptr);
    CHECK(snackbar->isPointerOver());
    service.tick(base + 600ms);
    service.tick(base + 5000ms);
    CHECK(service.isShowing(*window));
    CHECK(results.empty());
    CHECK(window->currentSnackbar() == snackbar);

    // 指针离开：从剩余时间继续。
    router->pointerMove(Point{5.0f, 5.0f});
    CHECK_FALSE(snackbar->isPointerOver());
    service.tick(base + 5000ms);
    service.tick(base + 5399ms);
    CHECK(service.isShowing(*window));
    CHECK(results.empty());
    service.tick(base + 5400ms);
    REQUIRE(results.size() == 1);
    CHECK(results[0] == SnackbarResult::TimedOut);

    // 键盘焦点在消息条上时同样暂停。
    results.clear();
    service.show(
        SnackbarRequest{
            .message = "焦点暂停",
            .duration = 1000ms,
            .onClosed = [&results](SnackbarResult result) { results.push_back(result); },
        },
        window.get());
    layoutWindow(*window, 400.0f, 300.0f);
    Snackbar* second = window->currentSnackbar();
    REQUIRE(second != nullptr);
    const FrameTimePoint focusBase = FrameClock::now();
    service.tick(focusBase);
    service.tick(focusBase + 300ms);
    REQUIRE(router->focus().focus(*second));
    CHECK(second->isFocused());
    service.tick(focusBase + 600ms);
    service.tick(focusBase + 5000ms);
    CHECK(service.isShowing(*window));
    CHECK(results.empty());
    router->focus().clear();
    service.tick(focusBase + 5000ms);
    service.tick(focusBase + 5399ms);
    CHECK(service.isShowing(*window));
    service.tick(focusBase + 5400ms);
    REQUIRE(results.size() == 1);
    CHECK(results[0] == SnackbarResult::TimedOut);
}

TEST_CASE("dismissAll clears current and pending requests with the given result",
          "[snackbarservice]") {
    Dispatcher dispatcher;
    Ref<Window> window(new Window(WindowOptions{}, dispatcher));
    SnackbarService service;

    std::vector<SnackbarResult> current;
    std::vector<SnackbarResult> pendingOne;
    std::vector<SnackbarResult> pendingTwo;
    const SnackbarTicket t1 = service.show(
        SnackbarRequest{
            .message = "当前",
            .timeout = SnackbarTimeout::Indefinite,
            .onClosed = [&current](SnackbarResult result) { current.push_back(result); },
        },
        window.get());
    const SnackbarTicket t2 = service.show(
        SnackbarRequest{
            .message = "排队一",
            .timeout = SnackbarTimeout::Indefinite,
            .onClosed = [&pendingOne](SnackbarResult result) { pendingOne.push_back(result); },
        },
        window.get());
    const SnackbarTicket t3 = service.show(
        SnackbarRequest{
            .message = "排队二",
            .timeout = SnackbarTimeout::Indefinite,
            .onClosed = [&pendingTwo](SnackbarResult result) { pendingTwo.push_back(result); },
        },
        window.get());
    REQUIRE(t1);
    REQUIRE(t2);
    REQUIRE(t3);

    service.dismiss(t2, SnackbarResult::Cancelled);
    REQUIRE(pendingOne.size() == 1);
    CHECK(pendingOne[0] == SnackbarResult::Cancelled);
    CHECK(service.queuedCount(*window) == 1);

    service.dismissAll(*window, SnackbarResult::Replaced);
    REQUIRE(current.size() == 1);
    CHECK(current[0] == SnackbarResult::Replaced);
    REQUIRE(pendingTwo.size() == 1);
    CHECK(pendingTwo[0] == SnackbarResult::Replaced);
    CHECK_FALSE(service.isShowing(*window));
    CHECK(service.queuedCount(*window) == 0);
}

TEST_CASE("Closing a window cancels its current and queued snackbars", "[snackbarservice]") {
    Dispatcher dispatcher;
    SnackbarService service;
    Ref<Window> window(new Window(WindowOptions{}, dispatcher));

    std::vector<SnackbarResult> current;
    std::vector<SnackbarResult> queued;
    service.show(
        SnackbarRequest{
            .message = "当前",
            .timeout = SnackbarTimeout::Indefinite,
            .onClosed = [&current](SnackbarResult result) { current.push_back(result); },
        },
        window.get());
    service.show(
        SnackbarRequest{
            .message = "排队",
            .timeout = SnackbarTimeout::Indefinite,
            .onClosed = [&queued](SnackbarResult result) { queued.push_back(result); },
        },
        window.get());
    REQUIRE(service.isShowing(*window));

    window->close();
    REQUIRE(current.size() == 1);
    CHECK(current[0] == SnackbarResult::Cancelled);
    REQUIRE(queued.size() == 1);
    CHECK(queued[0] == SnackbarResult::Cancelled);
    CHECK_FALSE(service.isShowing(*window));
    CHECK(service.queuedCount(*window) == 0);
    CHECK(window->currentSnackbar() == nullptr);
    CHECK_THROWS_AS(service.show(SnackbarRequest{.message = "太晚"}, window.get()), jewel::Error);
}
