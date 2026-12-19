# LayoutEngine：测量、排列和缓存

[公开声明](../../../include/jewel/ui/layout.hpp) · [几何基础](../core/Geometry.md) · [读取布局快照](LayoutSnapshot.md)

窗口通常负责驱动布局。独立测试、诊断自定义控件时可在 UI 线程创建不可复制的 `jewel::LayoutEngine`，调用 `layout(root, availableSize, dpiScale, themeVersion)`。它不拥有根，也不把 [Element](Element.md) 转换为实例；必须传入已建立父子关系的树。

| 参数 | 含义 |
| --- | --- |
| `Widget& root` | 本趟的根，调用期间保持存活 |
| `Size availableSize` | 根槽位宽高，单位 DIP，原点为 `(0, 0)` |
| `float dpiScale = 1.0f` | 每 DIP 的设备像素数，非正数回退为 1；不要再次乘到尺寸上 |
| `std::uint64_t themeVersion = 0` | 写入快照供核对，不会单凭这个数值触发控件重新测量 |

## 跟踪一次实测尺寸

```cpp
#include <jewel/core/dispatcher.hpp>
#include <jewel/ui/layout.hpp>
#include <jewel/ui/widget.hpp>
#include <cassert>

class Badge final : public jewel::Widget {
public:
    explicit Badge(jewel::Dispatcher& ui) : Widget(ui) {}
    jewel::Size received{};
protected:
    jewel::Size measure(jewel::Size available) override {
        received = available;
        return {40.0f, 12.0f};
    }
};

void checkLayout() {
    using namespace jewel;
    Dispatcher ui;
    Ref<Badge> badge(new Badge(ui));
    badge->margin(Thickness::all(5)).padding(Thickness::all(3))
         .horizontalAlignment(HorizontalAlignment::Center);
    LayoutEngine engine;
    auto result = engine.layout(*badge, {100, 50}, 0, 7);
    assert(result.snapshot().dpiScale() == 1 && result.snapshot().themeVersion() == 7);
    assert(badge->measuredAvailableSize().width == 100 && badge->received.width == 90);
    assert(badge->desiredSize().width == 46);
    assert(badge->layoutBounds().x == 27 && result.size().width == 46);
    engine.layout(*badge, {100, 50}, 1, 8);
    assert(engine.stats().measured == 0 && engine.stats().reused == 1);
    engine.layout(*badge, {100, 50}, 2, 8);
    assert(badge->measureCount() == 2);
}
```

1. 测量前扣除左右外边距，`measure` 收到 90。若内容需要根据宽度折行，再用 `contentConstraint(available)` 扣除内边距，得到 84。
2. `measure` 只返回内容尺寸。框架加回内边距，宽度为 `40 + 3 + 3 = 46`，随后应用最小值和正的最大值。最大值 0 表示没有上限。父级要为它预留的宽度还包含 10 的外边距。
3. 水平居中时，在 90 宽的可用槽中取 46，起点为 `5 + (90 - 46) / 2 = 27`。垂直方向仍默认拉伸，高度为 40，而不是期望高度 18。

`Stretch` 会使用扣除外边距的槽位；`maxWidth` 限制请求宽度，不能单靠它限制最终拉伸宽度。需要限制最终宽度时同时设置非拉伸对齐。重写 `arrange(finalRect)` 时，`finalRect` 是父坐标，本地子项从 `contentSlot()` 开始摆放，不要重复加父节点偏移。

## 排查重复测量

控件在未标脏、测量版本一致、可用宽高和 DPI 均未变化时复用期望尺寸。子项请求测量会让祖先重新检查；仅改变透明度不要求重新测量。复用测量结果并不等于跳过排列和快照采集。

`stats()` 是引擎内部引用，比较多趟数据时按值复制。`passes` 为累计趟数，`nodes` 是最近结果中的节点数。`measured` 直接统计本趟实际执行的测量，不含缓存命中和嵌套布局，不依赖上一棵树的计数。`reused` 为节点数减去测量次数并保底为 0；同一节点可能多次测量，折叠节点也可能跳过测量，因此它不是精确命中率。定位具体控件应比较其 `measureCount()`。

窗口内部只需要控件树的最终几何，因此直接测量和排列，不创建快照和结果数组。窗口调试日志中的 `inputNodes` 是布局开始时的节点数，虚拟列表在测量期间可能增删节点。公开的 `LayoutEngine::layout()` 仍捕获完整结果，旧快照不受后续布局影响。
