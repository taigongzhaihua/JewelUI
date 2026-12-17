# Component：状态何时变成新的子树

[Widget](Widget.md) → `Component` · [公开声明](../../../include/jewel/ui/component.hpp) · [协调测试](../../../tests/unit/ui/reconciler_tests.cpp)

组件保存页面局部状态，通过受保护的 `Element build()` 描述界面。它只返回一个根元素；要呈现多行，可返回 `Column`。若变化只涉及标签文字或输入框当前值，用[绑定](../core/Binding.md)通常更直接；需要增减或替换控件时才重建结构。

## 直接交给窗口的组件实例

```cpp
#include <jewel/core/dispatcher.hpp>
#include <jewel/ui/component.hpp>
#include <jewel/ui/controls/text_block.hpp>
#include <jewel/ui/window.hpp>
#include <cassert>

class StatusPage final : public jewel::Component {
public:
    explicit StatusPage(jewel::Dispatcher& ui) : Component(ui) {}
    void setOnline(bool value) {
        if (online_ == value) return;
        setState([this, value] { online_ = value; });
    }
    bool online() const { return online_; }
protected:
    jewel::Element build() override {
        return jewel::TextBlock(online_ ? "已连接" : "离线");
    }
private:
    bool online_ = false;
};

void checkComponent() {
    jewel::Dispatcher ui;
    jewel::Ref<StatusPage> page(new StatusPage(ui));
    assert(page->rebuildRequested());
    const auto before = page->buildVersion();
    page->setOnline(true);
    page->setOnline(true);
    assert(page->online() && page->buildVersion() == before + 1);
    assert(page->children().empty());
}
```

在应用中把 `page` 保存为成员并调用 `window.content(page)`，由宿主协调首次构建。上例没有挂载，所以 `online()` 已经为真，`children()` 仍然为空。这个类按现成实例使用；若要把自定义类写进声明树，还需提供可重建的类型和工厂，见 [Control](Control.md)。

## 一次重建的顺序

1. 首次构建前 `rebuildRequested()` 为真，即使没有调用 `setState`。
2. `setState(mutate)` 在 UI 线程同步执行 `mutate`，正常返回后调用 `invalidate()`。即使传空函数，也会请求重建；已在外部完成修改时直接调用 `invalidate()`。
3. `invalidate()` 增加 `buildVersion()`，标记本组件需要重新测量。它不会立即调用 `build()`；多次请求在下次协调前可以合并。因此版本是请求次数，不是完成次数。
4. 协调器在调用 `build()` **之前**执行 `clearRebuildRequest()`。该方法供框架管理请求，不要在页面代码中调用，否则可能跳过首次构建。`build()` 内再次请求重建可能导致持续刷新。
5. 新元素与旧子树按类型和键匹配。组件默认测量子树，排列到自己的内边距盒。单独调用 `LayoutEngine::layout` 不会替代元素协调。

## 挂载与卸载

`onMounted()` 用于安装依赖已挂载子树的监听器，`onUnmounted()` 在卸载前释放它们。它们不是每次 `build` 的前后回调。把订阅句柄存成成员，卸载时退订，避免在每次构建中重复登记。卸载不意味着对象立即析构，外部 `Ref` 仍可保留它。后台回调经 [Dispatcher](../core/Dispatcher.md) 返回，在回调里重新确认组件仍有效、仍处于需要更新的页面。
