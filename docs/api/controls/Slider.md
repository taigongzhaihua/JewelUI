# Slider：单个连续数值

[控件概览](../controls.md) · [公开声明](../../../include/jewel/ui/controls/slider.hpp) · [RangeSlider](RangeSlider.md)

`jewel::Slider` 用一条轨道选择一个范围内的连续值。默认范围为 `0..100`、当前值 `0`；最小值、最大值、步长和当前值的单位由应用定义。选一个离散字符串时用 [ComboBox](ComboBox.md)，需要两个端点时用 [RangeSlider](RangeSlider.md)。

```cpp
#include <jewel/ui/controls/slider.hpp>
#include <cassert>

void configureSlider() {
    jewel::Slider volume;
    int userChanges = 0;
    volume.minimum(0.0f)
        .maximum(1.0f)
        .value(0.25f)
        .step(0.05f)
        .largeStep(0.2f)
        .onValueChanged([&](float value) {
            ++userChanges;
            assert(value >= 0.0f && value <= 1.0f);
        });

    volume.value(0.5f);
    assert(volume.value() == 0.5f);
    assert(userChanges == 0);
}
```

## 范围与程序化写入

`minimum()`、`maximum()` 始终满足下界不大于上界；把新下界设到上界之上会同时抬高上界，把新上界设到下界之下则按下界处理。改变范围会将当前值夹回新范围。`value(float)`、对应属性键及绑定写入都会夹值并使外观重绘，但不触发 `onValueChanged`。`progress()` 返回归一化的 `0..1` 比例；零长度范围返回 `0`。

`step()` 默认 `1`，供方向键使用；`largeStep()` 默认 `10`，供 PageUp/PageDown 使用。负数与非有限步长会按 `0` 处理。步进碰到范围端点后数值不变，也不产生回调。

## 用户交互

| 输入 | 操作 |
| --- | --- |
| 左 / 下方向键 | 减少 `step()` |
| 右 / 上方向键 | 增加 `step()` |
| PageDown / PageUp | 减少 / 增加 `largeStep()` |
| Home / End | 跳到范围下界 / 上界 |
| 指针按下轨道或拇指 | 立即按指针水平位置设置值，并开始拖动 |
| 拖动 | 指针离开控件边界后仍继续更新；取消捕获后停止，值保留在取消时的位置 |

按下轨道任意位置会把拇指中心直接定位到对应比例。值只在实际改变时调用 `onValueChanged(float)`。指针按下本身不取得键盘焦点；焦点通过 Tab 顺序或程序化焦点管理获得。禁用时不响应输入。

控件及其回调只在 UI 线程使用；回调由 Slider 持有，直到替换、清除或控件销毁。
