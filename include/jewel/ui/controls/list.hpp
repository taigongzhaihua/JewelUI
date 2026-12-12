#pragma once

/// @file
/// @brief 列表容器 `List`：纵向排开的一列项，相邻项之间带分隔线，方向键在项之间漫游。

// MSVC 未启用 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/style/control_visual.hpp>
#include <jewel/ui/control.hpp>
#include <jewel/ui/element.hpp>
#include <jewel/ui/panel.hpp>
#include <jewel/ui/property_key.hpp>

#include <memory>
#include <vector>

namespace jewel {

/// @brief 列表容器（设计 05 §7.1.10）。
///
/// `List` 与 `Column` 的差别只有两点，但这两点正是"列表"的含义：
///
/// - **相邻项之间自带分隔线**：线的粗细、颜色与内缩归设计包（MD3 是两端各内缩 16 DIP
///   的 `outline-variant` 细线），控件只负责把它该占的高度扣进几何——线画在预留出来的
///   带子里，行与行不会因为那 1 DIP 重叠。
/// - **方向键在项之间漫游**：`↑`/`↓` 把键盘焦点交给上一项/下一项，`Home`/`End` 交给
///   第一项/最后一项。焦点在列表之外的控件上时，`List` 不动手。
///
/// 列表**不**决定选中：选中态是 `ListItem::SelectedKey`，由页面写（单选还是多选属于
/// 页面）。列表也**不**实例化行——行从哪来（手写、`Repeat` 摊数据）是调用方的事，
/// 因此 `List` 可以装 `ListItem`，也可以装 `Repeat` 或任意子控件。
///
/// @par 漫游的规则
/// 候选是"视觉顺序上可见且可用的可聚焦后代"，指针禁用、隐藏的项会被跳过；跑到头就不再
/// 处理事件（事件继续往上冒，外层 `ScrollViewer` 因此还能用方向键滚动）。焦点落到视口
/// 之外时由 `ScrollViewer` 负责滚进来（`onFocusChanged` 的 bring-into-view）。
///
/// @par 不做的事
/// 这一版不虚拟化：所有子控件都会实例化并参与布局。窗口化要跟"只实例化可视范围"的
/// 生成器一起设计，见设计 05 §5.4。
///
/// @par 生命周期
/// 由 `Ref<T>` 持有；子控件随容器一起释放。
/// @par 线程安全
/// 仅限 UI 线程。
class JEWEL_API List : public Panel {
public:
    /// @brief 构造空列表：没有项，也没有分隔线。
    List() noexcept = default;

    /// @brief 在指定调度器上构造空列表。
    /// @param[in] dispatcher 绑定到 UI 线程的调度器。
    explicit List(Dispatcher& dispatcher);

    /// @brief 销毁列表并卸载子控件。
    ~List() override;

    /// @brief 该类型的运行时标识。
    /// @return `List` 的 `TypeId`。
    static TypeId typeTag() noexcept { return typeIdOf<List>(); }

    /// @brief 实例的运行时类型标识。
    /// @return 恒为 `typeTag()`。
    TypeId typeId() const noexcept override { return typeTag(); }
    JEWEL_INSTANCE_FACTORY(List)

    /// @brief 设置项与项之间的额外间距。
    ///
    /// 与分隔线是两笔账：间距在分隔带之外，两项之间实际空出的是
    /// `spacing + 分隔线厚度`。
    /// @param value 间距，单位 DIP；负值按 0 处理。
    /// @return 自身引用，便于链式调用。
    List& spacing(float value);

    /// @brief 当前项间距。
    /// @return 间距，单位 DIP。
    float spacing() const noexcept { return spacing_; }

    /// @brief 设置是否画相邻项之间的分隔线。
    /// @param value `true` 时按设计包的厚度预留并绘制。
    /// @return 自身引用，便于链式调用。
    List& separators(bool value);

    /// @brief 当前是否画分隔线。
    /// @return 画分隔线时为 `true`。
    bool separators() const noexcept { return separators_; }

private:
    // 属性键要求读取函数按值返回，因此两个属性各有一个按值返回的姊妹函数。
    float spacingValue() const noexcept { return spacing_; }
    bool separatorsValue() const noexcept { return separators_; }
    void writeSpacing(float value);
    void writeSeparators(bool value);

public:
    /// @brief 属性标识：项间距。
    static inline const PropertyKey<float> SpacingKey =
        detail::makeProperty<float, List, &List::writeSpacing, &List::spacingValue>(
            "List.Spacing", Invalidation::Measure);

    /// @brief 属性标识：是否画分隔线。
    static inline const PropertyKey<bool> SeparatorsKey =
        detail::makeProperty<bool, List, &List::writeSeparators, &List::separatorsValue>(
            "List.Separators", Invalidation::Measure);

protected:
    /// @brief 纵向累加子控件、间距与分隔带的测量。
    /// @param[in] availableSize 可用尺寸，单位 DIP。
    /// @return 期望尺寸，单位 DIP。
    Size measure(Size availableSize) override;

    /// @brief 把子控件依次摆进内容盒，并记下每两条之间的分隔带。
    /// @param[in] finalRect 最终矩形，单位 DIP。
    void arrange(Rect finalRect) override;

    /// @brief 画出所有分隔带里的分隔线。
    /// @param[in,out] context 绘制上下文。
    void paint(PaintContext& context) override;

    /// @brief 方向键漫游：焦点在列表里时才把焦点交给上/下一项。
    /// @param[in,out] args 键盘事件参数。
    void onKeyEvent(KeyEventArgs& args) override;

    /// @brief 收集本类声明的属性（设计 05 §3.4）。
    /// @param[out] properties 追加属性的列表。
    void collectProperties(std::vector<PropertyEntry>& properties) const override;

private:
    // 交给外观实现的输入快照。
    style::ListView view() const;
    // 这一版要预留的分隔带厚度；不画分隔线时为 0。
    float separatorThickness() const;
    // 视觉顺序上可见、可用且可聚焦的后代。
    void collectFocusOrder(Widget& parent, std::vector<Ref<Widget>>& order) const;
    // `candidate` 是不是本列表的后代（含自身）。
    bool contains(const Widget& candidate) const;

    // 外观实现（分隔线的厚度与绘制）由当前设计语言包提供，编译期选定。
    std::unique_ptr<style::ListVisual> visual_ = style::createListVisual();
    float spacing_ = 0.0f;
    bool separators_ = true;
    // 排列算出来的分隔带（控件本地坐标）；绘制用它，几何变了就重录显示列表。
    std::vector<Rect> gaps_;
};

} // namespace jewel
