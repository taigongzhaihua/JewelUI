# SegmentedButton：单选分段

[控件概览](../controls.md) · [公开声明](../../../include/jewel/ui/controls/segmented_button.hpp) · [RadioButton](RadioButton.md)

`jewel::SegmentedButton` 将一组选项呈现在一条连续控件中，适合少量、互斥且可直接切换的视图模式。它不是一组独立按钮：所有标签和选中下标由同一个控件管理。选项数量较多或标签需要独立图标、说明时，考虑 [ComboBox](ComboBox.md)。

```cpp
#include <jewel/ui/controls/segmented_button.hpp>
#include <cassert>
#include <vector>

void configureViewModes() {
    jewel::SegmentedButton modes({"列表", "网格", "紧凑"});
    std::vector<int> userChanges;
    modes.onSelectionChanged([&](int index) {
        userChanges.push_back(index);
    });

    modes.selectedIndex(1);
    assert(modes.selectedIndex() == 1);
    assert(userChanges.empty());
}
```

## 选项与下标

段从左到右按 `items()` 的顺序编号。构造时提供非空标签列表会默认选中第 0 段；无参构造和空列表的选中下标为 `-1`。程序化设置 `selectedIndex(int)` 会夹到合法范围；若列表为空则仍为 `-1`。替换标签列表会把既有选择夹回新范围，有段时至少选中第 0 段；这些同步操作不触发回调。

`onSelectionChanged(int)` 只在用户操作真正换到另一段时调用。点击当前段不会取消选择，也不会通知。回调参数是新下标；setter 替换先前回调，传空函数清除。

| 输入 | 操作 |
| --- | --- |
| 左 / 右方向键 | 选择上一段 / 下一段，到头回绕 |
| Home / End | 选择第一段 / 最后一段 |
| 空格 / Enter | 确认当前段；已经选中时无变化、无回调 |
| 指针点击 | 选择对应段；段共享边界由控件命中规则处理 |

控件只有一个焦点停靠点；点击本身不取得焦点。键盘操作需要先通过 Tab 或程序化焦点管理聚焦控件。禁用时不处理用户输入。

段不是子控件，因此不能逐段设置焦点、命令或 `Key << id`。选中状态通过 `IsSelectedIndexProperty` 参与声明式属性与绑定；选中标记会改变目标段期望宽度，因此该属性触发重新测量，而非仅重绘。外观实现以当前 `selectedIndex` 直接初始化选中着色，首次绘制即显示选中状态，不依赖先发生悬停；后续选中变化再按设计包的过渡时长更新。
