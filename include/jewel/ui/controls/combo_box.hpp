#pragma once

/// @file
/// @brief 下拉选择框 `ComboBox`：从一列选项里选一项，展开的菜单挂在窗口的浮层上。

// MSVC 未启用 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/graphics/shape.hpp>
#include <jewel/style/control_visual.hpp>
#include <jewel/ui/command.hpp>
#include <jewel/ui/control.hpp>
#include <jewel/ui/controls/menu.hpp>
#include <jewel/ui/input.hpp>
#include <jewel/ui/property_key.hpp>
#include <jewel/ui/visual_states.hpp>

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace jewel {

/// @brief 下拉选择框（设计 05 §7.1）。
///
/// 一个输入型的单选控件：字段里显示当前选中项（没有选中时显示占位文本），激活后在字段
/// 下方弹出一份菜单，选中一项就写回 `selectedIndex` 并收起。字段长什么样——容器、指示条
/// 或轮廓、文字、尾部箭头——全归设计包（`ComboBoxVisual`），控件只报告状态。
///
/// @par 弹出的是菜单
/// 展开的是一份 `Menu`，摆在窗口的菜单浮层里（不抢激活，键盘由宿主窗口转交给它，见设计
/// 05 §12.2.5）：上下键换高亮、`Enter`/空格选中、`Esc` 收起、首字跳行，鼠标悬停与点击
/// 也都是菜单自己的行为。当前选中项带单选标记，菜单一打开高亮就落在它上面。菜单至少与
/// 字段同宽，左右边缘与字段对齐。菜单不在 `flyout()` 属性里：那个属性随元素快照走，会把
/// 一份命令指向本控件的菜单复制到别的实例上，因此改由 `flyoutForOpening()` 现给。
///
/// @par 选中
/// `items()` 给选项，`selectedIndex()` / `selectedIndex(int)` 读写选中下标，`-1` 表示
/// 没有选中（选项为空时一律是 `-1`）。写入是**程序化写入**：夹到合法范围、改状态、不回调，
/// 与 `SegmentedButton::selectedIndex()` 同一个语义。`onSelectionChanged()` 只在**用户操作**
/// （点菜单、上下键、`Home`/`End`）真的换了一项之后调用，参数是新的下标；换到同一项什么
/// 也不发生。声明式的 `.withCommand()` 是同一件事的命令形式。
///
/// @par 键盘与焦点
/// 指针按下就把焦点交给它（`focusOnPress`：与文本框同属输入型控件），因此点开菜单选完
/// 一项之后键盘仍在它身上。没展开时：`Enter`、空格与 `Alt+↓` 打开菜单，`↓`/`↑` 把选中
/// 挪一格（到头夹住，不回绕），`Home`/`End` 跳到第一项与最后一项。展开之后按键归菜单。
///
/// @par 展开态
/// 展开与收起归窗口管（点外面、`Esc`、选完一项都会收起），窗口通过 `onFlyoutChanged()`
/// 告诉控件，控件据此把展开态交给外观实现：MD3 的尾部箭头翻上去。禁用的控件打不开菜单，
/// 也没有选项时（空列表）不弹任何东西。
///
/// @par 生命周期
/// 由 `Ref<T>` 持有；选中回调在控件存活期间有效。
/// @par 线程安全
/// 仅限 UI 线程。
class JEWEL_API ComboBox : public Control {
public:
    /// @brief 主状态组：同一时刻只有一个是当前状态。
    enum class CommonState : std::uint8_t {
        Normal,      ///< 指针不在字段上，也没有按下。
        PointerOver, ///< 指针悬停在字段上。
        Pressed,     ///< 指针主键在字段上按下且尚未释放。
    };

    /// @brief 焦点状态组：与主状态组并行。
    enum class FocusState : std::uint8_t {
        Unfocused, ///< 没有键盘焦点。
        Focused,   ///< 持有键盘焦点。
    };

    /// @brief 选中变化回调类型。
    ///
    /// 参数是换项之后的下标；只在用户操作改变选中时调用，程序化写入不调用。
    using SelectionHandler = std::function<void(int)>;

    /// @brief 构造没有选项的下拉选择框。
    ComboBox() noexcept;

    /// @brief 用一列选项构造下拉选择框（没有选中项）。
    /// @param items 选项文字，按从上到下排列；空列表得到没有选项、也没有选中的控件。
    explicit ComboBox(std::vector<std::string> items);

    /// @brief 在指定调度器上构造没有选项的下拉选择框。
    /// @param[in] dispatcher 绑定到 UI 线程的调度器。
    explicit ComboBox(Dispatcher& dispatcher);

    /// @brief 该类型的运行时标识。
    /// @return `ComboBox` 的 `TypeId`。
    static TypeId typeTag() noexcept { return typeIdOf<ComboBox>(); }

    /// @brief 实例的运行时类型标识。
    /// @return 恒为 `typeTag()`。
    TypeId typeId() const noexcept override { return typeTag(); }
    JEWEL_INSTANCE_FACTORY(ComboBox)

    /// @brief 设置选项文字。
    ///
    /// 选项变了，选中下标会被夹回合法范围（没有选项时是 `-1`），这一步与属性写入一样不
    /// 回调；选中项（或占位文本）决定显示文字，因此触发重新测量。
    /// @param value 选项文字，按从上到下排列。
    /// @return 自身引用，便于链式调用。
    ComboBox& items(std::vector<std::string> value);

    /// @brief 当前选项文字。
    /// @return 选项列表的引用，按从上到下排列；没有选项时为空。
    const std::vector<std::string>& items() const noexcept { return items_; }

    /// @brief 设置选中下标但不调用选中回调。
    ///
    /// 下标会被夹到 `[-1, 选项数 - 1]`：`-1` 清掉选中（显示占位文本），越界的夹回边界；
    /// 没有选项时一律是 `-1`。与绑定属性的写入语义一致，用于程序化同步。
    /// @param index 目标选项下标；`-1` 表示没有选中。
    /// @return 自身引用，便于链式调用。
    ComboBox& selectedIndex(int index);

    /// @brief 当前选中的下标。
    /// @return 选中项下标；没有选中（或没有选项）时为 `-1`。
    int selectedIndex() const noexcept { return selectedIndex_; }

    /// @brief 当前选中项的文字。
    /// @return 选中项的文字；没有选中时为占位文本，也没有占位文本时为空串。
    std::string selectedText() const;

    /// @brief 设置没有选中项时显示的占位文本。
    ///
    /// 写入该键只触发重新测量：占位文本也参与期望宽度。
    /// @param value 占位文字，UTF-8 编码；空字符串表示不显示占位文本。
    /// @return 自身引用，便于链式调用。
    ComboBox& placeholder(std::string value);

    /// @brief 当前占位文本。
    /// @return 占位文字；未设置时为空。
    const std::string& placeholder() const noexcept { return placeholder_; }

    /// @brief 设置外观样式名。
    ///
    /// 名字由当前设计语言包解释，框架不认识它们（MD3 包认识 `"filled"` 与 `"outlined"`，
    /// 空字符串与不认识的名字落到 `"filled"`）。
    /// @param value 样式名。
    /// @return 自身引用，便于链式调用。
    ComboBox& variant(std::string value);

    /// @brief 当前外观样式名。
    /// @return 样式名；未设置时为空。
    const std::string& variant() const noexcept { return variant_; }

    /// @brief 设置选中回调。
    /// @param handler 用户换项后调用的处理器；传空函数清除回调。
    /// @return 自身引用，便于链式调用。
    ComboBox& onSelectionChanged(SelectionHandler handler);

    /// @brief 当前主状态。
    /// @return 组内当前状态；用于模板分支与诊断。
    CommonState commonState() const { return states_.currentState<CommonState>(); }

    /// @brief 当前焦点状态。
    /// @return 组内当前状态；与主状态并行成立。
    FocusState focusState() const { return states_.currentState<FocusState>(); }

    /// @brief 下拉菜单当前是否展开。
    /// @return 展开时为 `true`。
    bool isOpen() const noexcept { return open_; }

    /// @brief 属性键背后的原始写入函数：夹范围后写状态，不调用选中回调。
    /// @param index 目标选项下标。
    void writeSelectedIndex(int index);

private:
    void writeItems(std::vector<std::string> value);
    void writePlaceholder(std::string value);
    void writeVariant(std::string value);
    // 属性键的读取函数只能按值返回；公开 getter 返回引用。
    std::vector<std::string> itemsValue() const { return items_; }
    int selectedIndexValue() const noexcept { return selectedIndex_; }
    std::string placeholderValue() const { return placeholder_; }
    std::string variantValue() const { return variant_; }

public:
    // 属性标识（设计 05 §3.4）。
    /// @brief 属性标识：选项文字。
    ///
    /// 写入该键会触发重新测量——选项变了，显示文字与期望宽度都可能随之变化。
    /// @param Items 名称实参 `"ComboBox.Items"` 的末段，仅参与标识比较。
    /// @param Measure 失效实参，写入后触发重新测量。
    /// @return 以 `"ComboBox.Items"` 为名的属性标识。
    static inline const PropertyKey<std::vector<std::string>> ItemsKey =
        detail::makeProperty<std::vector<std::string>, ComboBox, &ComboBox::writeItems,
                             &ComboBox::itemsValue>("ComboBox.Items", Invalidation::Measure);

    /// @brief 属性标识：选中下标。
    ///
    /// 写入该键不调用选中回调；`Element` 值与 `Binding` 都经由它写入。
    /// @param SelectedIndex 名称实参 `"ComboBox.SelectedIndex"` 的末段，仅参与标识比较。
    /// @param Measure 失效实参，写入后触发重新测量（显示文字变了，期望宽度跟着变）。
    /// @return 以 `"ComboBox.SelectedIndex"` 为名的属性标识。
    static inline const PropertyKey<int> SelectedIndexKey =
        detail::makeProperty<int, ComboBox, &ComboBox::writeSelectedIndex,
                             &ComboBox::selectedIndexValue>("ComboBox.SelectedIndex",
                                                            Invalidation::Measure);

    /// @brief 属性标识：占位文本。
    ///
    /// 写入该键会触发重新测量——没有选中项时显示的是占位文本，它参与期望宽度。
    /// @param Placeholder 名称实参 `"ComboBox.Placeholder"` 的末段，仅参与标识比较。
    /// @param Measure 失效实参，写入后触发重新测量。
    /// @return 以 `"ComboBox.Placeholder"` 为名的属性标识。
    static inline const PropertyKey<std::string> PlaceholderKey =
        detail::makeProperty<std::string, ComboBox, &ComboBox::writePlaceholder,
                             &ComboBox::placeholderValue>("ComboBox.Placeholder",
                                                          Invalidation::Measure);

    /// @brief 属性标识：外观样式名。
    ///
    /// 样式名归设计包解释，因此键只比较字符串；写入该键只触发重绘（样式名不改尺寸）。
    /// @param Variant 名称实参 `"ComboBox.Variant"` 的末段，仅参与标识比较。
    /// @param Paint 失效实参，写入后触发重绘。
    /// @return 以 `"ComboBox.Variant"` 为名的属性标识。
    static inline const PropertyKey<std::string> VariantKey =
        detail::makeProperty<std::string, ComboBox, &ComboBox::writeVariant,
                             &ComboBox::variantValue>("ComboBox.Variant", Invalidation::Paint);

protected:
    Size measure(Size availableSize) override;
    void paint(PaintContext& context) override;
    void onPointerEvent(PointerEventArgs& args) override;
    void onKeyEvent(KeyEventArgs& args) override;
    void onFocusChanged(FocusEventArgs& args) override;
    Ref<Widget> flyoutForOpening() override;
    void onFlyoutChanged(bool open) override;
    void collectProperties(std::vector<PropertyEntry>& properties) const override;
    void applyCommand(const Command& command) override;
    std::shared_ptr<const detail::ElementPayload> snapshotPayload() const override;
    void applyElement(const detail::ElementPayload& payload) override;
    /// @brief 命中区域：与字段容器一致。
    /// @return 外观实现给的容器形状。
    Shape surfaceGeometry() const override { return visual_->surface(view()); }

private:
    // 交给外观实现的输入快照；每次需要时按当前状态现做。
    style::ComboBoxView view() const;
    // 建立两组状态的组声明；成员初始化调用，所有构造路径都覆盖。
    VisualStateManager buildStates();
    // 用户换了一项：真的变了才回调，参数是新的下标。
    void selectFromUser(int index);
    // 用户按方向键上下挪一格（到头夹住，不回绕）。
    void selectStep(int step);
    // 一次选项菜单行被选中时执行的动作：菜单可能比控件活得久（浮层持有它的引用），
    // 因此拿弱引用。
    Command selectCommand(int index);
    // 按当前选项与选中下标重做菜单的行，并让它至少与字段同宽。
    Ref<Widget> buildMenu();

    SelectionHandler selection_;
    std::vector<std::string> items_;
    int selectedIndex_ = -1;
    std::string placeholder_;
    std::string variant_;
    // 下拉菜单此刻是否展开：窗口在浮层开合时通知，外观据此把箭头翻上去。
    bool open_ = false;
    // 下拉菜单：第一次展开时才建（选择框是廉价对象）。它不在 `flyout()` 属性里——那个
    // 属性随元素快照走，会把一份命令指向本控件的菜单复制到另一个实例上。
    Ref<Menu> menu_;
    // 外观实现（绘制、度量、动画）由当前设计语言包提供，编译期选定；控件只转发状态。
    std::unique_ptr<style::ComboBoxVisual> visual_ =
        style::createComboBoxVisual(visualHost());
    VisualStateManager states_ = buildStates();
};

} // namespace jewel
