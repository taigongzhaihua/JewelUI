# 实战：不用打开窗口，测试一排操作按钮

[Panel](../ui/Panel.md) · [布局](../ui/LayoutEngine.md) · [指针事件](../ui/InputRouter.md) · [焦点](../ui/FocusManager.md)

目标是验证一个容易出错的交互：在“应用”上按下，拖到“撤销”上松开，两个动作都不应该执行。随后验证正常点击、键盘导航、失去捕获和禁用操作。示例只用公开 API，无需等待窗口显示，也不依赖屏幕分辨率。

## 可独立运行的程序

将下列代码作为使用 [JewelUI 聚合目标](../README.md) 的控制台入口。启用 C++20 和断言，MSVC 使用 `/utf-8`，不要定义 `NDEBUG`。测试通过时返回 0。

```cpp
#include <jewel/core/dispatcher.hpp>
#include <jewel/ui/controls/button.hpp>
#include <jewel/ui/controls/stack.hpp>
#include <jewel/ui/input.hpp>
#include <jewel/ui/layout.hpp>
#include <cassert>

int main() {
    using namespace jewel;
    Dispatcher ui;
    int applied = 0, undone = 0;
    Ref<Row> bar(new Row(ui));
    Ref<Button> apply(new Button(ui)), undo(new Button(ui));
    apply->text("应用").onClick([&](const RoutedEventArgs&) { ++applied; });
    undo->text("撤销").onClick([&](const RoutedEventArgs&) { ++undone; });
    apply->tabIndex(1).minWidth(100);
    undo->tabIndex(2).minWidth(100);
    bar->spacing(12).addAll({apply, undo});

    LayoutEngine layout;
    layout.layout(*bar, {320, 56});
    auto center = [](const Widget& w) {
        const auto r = w.boundsInRoot();
        assert(r.width > 0 && r.height > 0);
        return Point{r.x + r.width / 2, r.y + r.height / 2};
    };
    const auto a = center(*apply), b = center(*undo);
    assert(bar->hitTest(a).target.get() == apply.get());
    assert(bar->hitTest(b).target.get() == undo.get());

    InputRouter input(*bar);
    input.pointerDown(a);
    input.pointerMove(b);
    assert(input.captured() == apply.get());
    input.pointerUp(b);
    assert(!input.captured() && applied == 0 && undone == 0);

    input.pointerDown(a);
    input.pointerUp(a);
    assert(applied == 1 && undone == 0);
    input.pointerDown(b);
    input.pointerCancel(b);
    input.pointerUp(b);
    assert(undone == 0);

    input.focus().clear();
    input.keyDown(KeyCode::Tab);
    assert(input.focus().focused() == apply.get());
    input.keyDown(KeyCode::Tab);
    assert(input.focus().focused() == undo.get());
    input.keyDown(KeyCode::Tab, Modifier::Shift);
    assert(input.focus().focused() == apply.get());

    undo->enabled(false);
    input.pointerDown(b);
    input.pointerUp(b);
    assert(undone == 0 && input.focus().tabChain().size() == 1);
    input.reset();
    input.focus().clear();
    return 0;
}
```

## 断言失败时怎样定位

| 观察结果 | 先排查的位置 |
| --- | --- |
| 按钮宽高为 0 | 是否只设置了声明而没有实际子节点，是否已在建树后执行布局 |
| 坐标正确但未命中 | 检查祖先可见性、裁剪、命中形状和覆盖层。例中没有渲染变换，故能直接用布局中心 |
| 拖到另一项后触发动作 | 分别检查按下目标、捕获目标与松开时局部命中，不能只根据松开位置决定点击 |
| 取消后还会点击 | 检查取消分支是否清除按下态，有无在 `Up` 时忽略先前的取消 |
| Tab 顺序不对 | 读取当前 `tabChain()`，核对 `tabIndex`、禁用项和不可见祖先 |

计数器在控件之前声明，回调执行时仍然有效；路由器最后构造，最先销毁，根始终存活。这个程序验证的是控件级行为，不覆盖系统消息转换、原生窗口焦点、输入法实现或 GPU 绘制。需要验证真实窗口流程时继续看[编辑器示例](editor.md)。
