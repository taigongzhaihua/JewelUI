# ProgressBar 与 ProgressRing：确定与不确定进度

[控件概览](../controls.md) · [ProgressBar 声明](../../../include/jewel/ui/controls/progress_bar.hpp) · [ProgressRing 声明](../../../include/jewel/ui/controls/progress_ring.hpp)

`ProgressBar` 和 `ProgressRing` 是只读指示器，不接受输入，也不进入 Tab 顺序。两者使用相同的数值模型；Bar 适合显示任务整体进度，Ring 适合紧凑位置或按钮附近的加载反馈。

```cpp
#include <jewel/ui/controls/progress_bar.hpp>
#include <jewel/ui/controls/progress_ring.hpp>
#include <cassert>

void updateProgress() {
    jewel::ProgressBar download;
    download.minimum(0.0f).maximum(250.0f).value(75.0f);
    assert(download.progress() == 0.3f);

    jewel::ProgressRing waiting;
    waiting.isIndeterminate(true);
}
```

## 确定进度

默认范围是 `0..100`，初始值 `0`。`value()` 写入后会夹进范围；`progress()` 返回归一化的 `0..1` 比例。范围长度为零时比例为 `0`。范围不能倒挂：新下界超过上界时上界随之抬高；新上界低于下界时按下界处理。

两种控件都没有值变化回调。程序可直接从任务模型更新 `value()`，属性键和绑定也可用于声明式同步。Bar 对确定进度的改变可由当前设计包平滑过渡；应用读取的数值仍是最新写入的夹取结果。

## 不确定进度

`isIndeterminate(true)` 表示总量或完成比例未知，控件交给设计包循环绘制活动指示。此时 `value()` 仍然可读写，但不参与绘制；当完成比例可计算时切回确定态并更新数值。

Bar 按设计令牌决定横向指示尺寸；Ring 按正方形测量，适合紧凑布局。两者的具体颜色、厚度、直径和动画由设计包决定，不应在业务代码中假设固定像素值。控件与绑定更新只在 UI 线程执行。
