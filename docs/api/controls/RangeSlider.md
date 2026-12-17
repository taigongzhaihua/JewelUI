# RangeSlider：连续区间的两个端点

[控件概览](../controls.md) · [公开声明](../../../include/jewel/ui/controls/range_slider.hpp) · [Slider](Slider.md)

`jewel::RangeSlider` 同时维护下界 `low()` 和上界 `high()`，适合价格区间、时间范围等双端选择。默认范围为 `0..100`，初始区间覆盖整个范围 `[0, 100]`。

```cpp
#include <jewel/ui/controls/range_slider.hpp>
#include <cassert>

void configureRangeSlider() {
    jewel::RangeSlider range;
    int userChanges = 0;
    range.minimum(0.0f)
        .maximum(1000.0f)
        .low(200.0f)
        .high(800.0f)
        .step(10.0f)
        .largeStep(100.0f)
        .onValueChanged([&](float low, float high) {
            ++userChanges;
            assert(low <= high);
        });

    range.low(300.0f);
    assert(range.low() == 300.0f && range.high() == 800.0f);
    assert(userChanges == 0);
}
```

## 有序区间不变量

任意时刻都保持 `minimum() <= low() <= high() <= maximum()`。设置 `low()` 会夹在 `[minimum, high]`；设置 `high()` 会夹在 `[low, maximum]`。范围变化后两个端点都会归一到新范围，并维持顺序。程序化 setter、属性键、绑定写入以及 `activeThumb()` 均不会调用变化回调。

`lowProgress()` 与 `highProgress()` 返回各端点相对范围的 `0..1` 比例；零长度范围时均为 `0`。`step()` 默认 `1`，`largeStep()` 默认 `10`；负数和非有限值按 `0` 处理。

## 活动端点与输入

指针按下会选中离按点最近的拇指，将其设为活动端点，并立即按指针位置更新。若两个拇指重合，按中心左侧选择下界、右侧选择上界，以便向两侧拉开区间。活动端点碰到另一个端点就停止，不会推动另一个端点越界。

| 输入 | 操作 |
| --- | --- |
| 左 / 下方向键 | 活动端点减 `step()` |
| 右 / 上方向键 | 活动端点加 `step()` |
| PageDown / PageUp | 活动端点减 / 加 `largeStep()` |
| Home / End | 活动端点移到范围下界 / 上界 |
| Tab | 活动端点由 Low 切换到 High；再次 Tab 将焦点交给后续控件 |
| Shift+Tab | 活动端点由 High 切回 Low；再按则交给前一控件 |

Tab 仅在两个端点间切换时标记为已处理，因此焦点仍可沿常规 Tab 顺序进入或离开控件。指针按下不取得焦点；通过 Tab 或焦点管理进入后，键盘只操作活动端点。

一次用户操作若改变任一端点，只调用一次 `onValueChanged(low, high)`，参数是操作后的完整区间。再次设置当前值、步长为零或被另一端点夹住均不通知。控件、焦点和回调仅限 UI 线程使用。
