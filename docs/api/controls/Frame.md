# Frame：页面导航与后退 / 前进历史

[控件概览](../controls.md) · [公开声明](../../../include/jewel/ui/controls/frame.hpp) · [Page](Page.md) · [TabControl](TabControl.md) · [导航测试](../../../tests/unit/ui/frame_tests.cpp)

`jewel::Frame` 是单页面导航宿主：屏幕上展示一个页面，同时维护后退栈和前进栈。它不提供导航按钮；应用按 `canGoBack()`、`canGoForward()` 更新自己的按钮，再调用 `goBack()`、`goForward()`。

```cpp
#include <jewel/ui/controls/frame.hpp>
#include <jewel/ui/controls/page.hpp>
#include <jewel/ui/controls/text_block.hpp>
#include <string>
#include <utility>

jewel::Element makePage(std::string title, std::string message) {
    jewel::Page page;
    page.title(std::move(title))
        .children({jewel::Element(jewel::TextBlock(std::move(message)))});
    return jewel::Element(page);
}

void navigate(jewel::Frame& frame) {
    frame.navigateTo(makePage("概览", "当前状态"));
    frame.navigateTo(makePage("设置", "页面内容"));
    if (frame.canGoBack()) {
        frame.goBack();
    }
}
```

## 导航到派生页面

如果页面有自己的成员状态或回调，直接导航到页面类型，不要把临时派生对象转换成 `Element`。`Frame` 使用自己的调度器构造页面，后退和前进时恢复同一个实例。

```cpp
class DetailsPage final : public jewel::Page {
public:
    DetailsPage(jewel::Dispatcher& dispatcher, std::string message) : Page(dispatcher) {
        title("详情");
        content(jewel::TextBlock(std::move(message)));
    }
};

void showDetails(jewel::Frame& frame) {
    frame.navigateTo<DetailsPage>("已保存");
}
```

此重载需要已经关联调度器的 `Frame`。构造发生在 `onNavigating` 之前，取消导航不会保留新页面。`currentPage()` 返回导航时的元素描述，`currentPageView()` 返回当前挂载的 `Page*`，未挂载或根不是 `Page` 时为空。不要在历史项释放后继续使用该指针。

## 导航与历史

| 操作 | 历史变化 |
| --- | --- |
| `navigateTo(page)` | 空页面返回 `false`；否则当前页压入后退栈，新页成为当前页，并清空前进栈 |
| `goBack()` | 有后退项时将当前页压入前进栈并恢复上一页；无历史时返回 `false` |
| `goForward()` | 有前进项时将当前页压入后退栈并恢复下一页；无历史时返回 `false` |
| `clearHistory()` | 释放后退和前进历史中的页面，保留当前页 |

`currentPage()` 返回当前页面的 `Element`；初始没有页面时 `hasPage()` 为 `false`，`currentPage()` 为空。`backDepth()` 和 `forwardDepth()` 返回可回退、前进的步数，可用于更新自定义导航界面。

## 导航事件与取消

`onNavigating(NavigationHandler)` 在导航切换前调用，处理器可将 `NavigationEventArgs::cancel` 设为 `true`。取消后当前页、历史栈均不改变，导航方法返回 `false`。`onNavigated` 仅在成功切换后调用。两个处理器均接收可变事件参数，`direction` 区分 `New`、`Back` 和 `Forward`，`from` / `to` 是导航前后页面描述；首次导航的 `from` 为空。

空页面、没有可后退 / 前进项时直接返回 `false`，不会进行相应的切换，也不会触发导航完成回调。每个 handler setter 替换旧处理器，传空函数清除。

## 页面保活与焦点

历史没有自动容量上限。重复打开同一类型的页面也会新增历史项，不会按页面类型复用实例。若某个入口代表新流程的起点，在成功导航后调用 `clearHistory()` 可以释放旧流程，但也会同时移除前进和后退路径。

访问过的页面在历史中保留实例；后退或前进恢复同一页面，因此页内文本、滚动位置和子控件状态可保留。离开页面时旧页隐藏，焦点会清除；页面被历史操作丢弃或调用 `clearHistory()` 后才卸载。若离开页面后仍要停止请求、计时器或动画，应由页面逻辑显式暂停，隐藏不等于页面销毁。

`Frame` 的默认模板包含内部页面承载件，也可在自定义模板中提供对应部件。创建和操作 Frame、页面及导航回调均在 UI 线程执行。后退和前进按钮的可用状态应根据历史查询更新，而不是在按钮处理器里维护第二份历史。
