# NumberBox：可提交的数值编辑

[控件概览](../controls.md) · [公开声明](../../../include/jewel/ui/controls/number_box.hpp) · [单元测试](../../../tests/unit/ui/number_box_tests.cpp) · [TextBox](TextBox.md)

`jewel::NumberBox` 将文本编辑与数值状态组合成一个控件：编辑期间保留临时文本，提交时才解析成 `double`。需要自由文本时用 [TextBox](TextBox.md)，需要直接拖动连续数值时用 [Slider](Slider.md)。

```cpp
#include <jewel/ui/controls/number_box.hpp>
#include <cassert>

void configureNumberBox() {
    jewel::NumberBox quantity(12.5);
    int userChanges = 0;
    quantity.minimum(0.0)
        .maximum(100.0)
        .step(0.5)
        .largeStep(5.0)
        .onValueChanged([&](double value) {
            ++userChanges;
            assert(value >= 0.0 && value <= 100.0);
        });

    quantity.value(20.0);
    assert(quantity.value() == 20.0);
    assert(userChanges == 0);
}
```

## 当前数值与编辑文本

`value()` 是已提交数值；`text()` 是内部文本框当前文本，可能包含尚未提交的编辑。没有公开的任意文本 setter，用户通过内嵌编辑器输入。按 Enter、失焦或调用 `commit()` 提交：

| 文本状态 | 提交结果 |
| --- | --- |
| 有限、完整的数字（可有首尾空格或制表符） | 解析后夹进范围，按最短往返格式写回；值确实变化时调用回调 |
| 合法数字但等于当前值 | 规范化文本，不调用回调 |
| 空文本、尾随字符、`nan`、无穷或溢出值 | 放弃文本，恢复当前数值的格式化表示 |

Escape 放弃未提交文本。步进按钮在文本框失焦后触发，因此先提交编辑再步进。步进以文本中的合法值为起点；非法文本则以当前 `value()` 为起点。步进列由控件绘制，不是两个额外子控件；一次按下并在同一区域松开只步进一次，不会长按连发。

## 范围和步长

默认范围是 `[-DBL_MAX, DBL_MAX]`，默认数值 `0`，`step()` 为 `1`，`largeStep()` 为 `10`。范围始终不倒挂：把 `minimum` 设到当前上界之上会同时抬高 `maximum`；把 `maximum` 设到下界之下会按下界处理。范围变更会夹取当前值并同步文本，但不发用户变化回调。

| 输入 | 操作 |
| --- | --- |
| 上 / 下方向键 | 增加 / 减少 `step()` |
| PageUp / PageDown | 增加 / 减少 `largeStep()` |
| Enter | 提交编辑文本 |
| Escape | 丢弃尚未提交的文本 |
| 右侧步进列 | 上半加、下半减；同一按压区域内抬起才生效 |

步长的负数和非有限值会规范为 `0`，即步进不改变数值。每个范围端点均可取；到达边界后继续步进不会产生回调。

## 回调、绑定与焦点

`value(double)`、范围 setter 和属性/绑定写入是程序化同步，不触发 `onValueChanged`。该回调只报告用户编辑提交或步进操作造成的实际数值变化，参数是新值；非法输入、值未变和被边界夹住后的无变化均不通知。`onValueChanged` 替换旧处理器，传空函数清除。

控件把焦点交给内部文本框，因此只有一个 Tab 停靠点；方向键和 Page 键作为数值步进使用，其余文本编辑仍由文本框处理。禁用 NumberBox 会同步禁用内部编辑器，并忽略指针和键盘输入。`placeholder()` 与 `variant()` 转发到内部文本框；样式名由设计包解释，可能影响期望尺寸。

控件由 `Ref<T>` 或父节点持有，所有访问和回调均在 UI 线程执行。回调对象由控件持有；捕获控件所有者强引用时注意避免引用环。
