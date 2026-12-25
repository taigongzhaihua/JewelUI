#pragma once

/// @file
/// @brief 控件专用元素载荷的内部定义。
///
/// 属性键能表达的内容都放在元素属性表里，这里只剩行为：`std::function`
/// 没有相等性，回调无法作为属性键。公开头文件只以不透明方式持有载荷类型，
/// 因此控件可以填充自己的结构而无需给 API 增加字段。
///
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。

#include <jewel/ui/controls/card.hpp>
#include <jewel/ui/controls/check_box.hpp>
#include <jewel/ui/controls/chip.hpp>
#include <jewel/ui/controls/combo_box.hpp>
#include <jewel/ui/controls/dialog.hpp>
#include <jewel/ui/controls/expander.hpp>
#include <jewel/ui/controls/icon_button.hpp>
#include <jewel/ui/controls/list_item.hpp>
#include <jewel/ui/controls/navigation_view.hpp>
#include <jewel/ui/controls/radio_button.hpp>
#include <jewel/ui/controls/search_box.hpp>
#include <jewel/ui/controls/segmented_button.hpp>
#include <jewel/ui/controls/slider.hpp>
#include <jewel/ui/controls/snackbar.hpp>
#include <jewel/ui/controls/split_view.hpp>
#include <jewel/ui/controls/tree_view.hpp>
#include <jewel/ui/input.hpp>

#include <functional>

#include "ui/element_internal.hpp"

/// @brief 控件载荷的内部实现细节
namespace jewel::detail {

/// @brief 开关控件的声明式载荷，承载切换回调
struct ToggleSwitchPayload : ElementPayload {
    std::function<void(bool)> onToggled; ///< 状态切换后的回调，由元素持有。
};

/// @brief 复选框控件的声明式载荷，承载切换回调
struct CheckBoxPayload : ElementPayload {
    /// @brief 勾选状态改变后的回调，由元素持有。
    std::function<void(CheckBox::CheckState)> onToggled;
};

/// @brief 单选按钮控件的声明式载荷，承载选中回调
struct RadioButtonPayload : ElementPayload {
    /// @brief 变为选中后调用的回调，由元素持有。
    std::function<void()> onChecked;
};

/// @brief 范围滑杆控件的声明式载荷，承载值变化回调
struct RangeSliderPayload : ElementPayload {
    /// @brief 用户改变取值后调用的回调，参数是操作之后的 `(low, high)`。
    std::function<void(float, float)> onValueChanged;
};

/// @brief 数字输入框控件的声明式载荷，承载值变化回调
struct NumberBoxPayload : ElementPayload {
    /// @brief 用户改变取值后调用的回调，参数是新的取值。
    std::function<void(double)> onValueChanged;
};

/// @brief 按钮控件的声明式载荷，承载点击回调
struct ButtonPayload : ElementPayload {
    /// @brief 派生按钮直接写入最终载荷，不经过临时基类快照。
    /// @param[in] button 提供点击回调的按钮。
    void captureClick(const Button& button) { onClick = button.click_; }

    std::function<void(const RoutedEventArgs&)> onClick; ///< 点击后的回调，由元素持有。
};

/// @brief 列表项控件的声明式载荷，承载点击回调
struct ListItemPayload : ElementPayload {
    ListItem::ClickHandler onClick; ///< 点击后的回调，由元素持有。
};

/// @brief 卡片控件的声明式载荷，承载点击回调
struct CardPayload : ElementPayload {
    Card::ClickHandler onClick; ///< 点击后的回调，由元素持有。
};

/// @brief 切换按钮控件的声明式载荷，承载切换回调
///
/// 派生自按钮载荷：切换按钮也是按钮，点击处理器与切换处理器必须一起随元素往返，
/// 否则重建会把其中一个清掉。
struct ToggleButtonPayload : ButtonPayload {
    std::function<void(bool)> onToggled; ///< 切换后的回调，由元素持有。
};

/// @brief 芯片控件的声明式载荷，承载切换回调
///
/// 与切换按钮同理派生自按钮载荷：点击处理器与切换处理器必须一起随元素往返，
/// 否则重建会把其中一个清掉。
struct ChipPayload : ButtonPayload {
    std::function<void(bool)> onToggled; ///< 切换后的回调，由元素持有。
};

/// @brief 图标按钮控件的声明式载荷，承载切换回调
///
/// 与切换按钮同理派生自按钮载荷：点击处理器与切换处理器必须一起随元素往返，
/// 否则重建会把其中一个清掉。
struct IconButtonPayload : ButtonPayload {
    std::function<void(bool)> onToggled; ///< 切换后的回调，由元素持有。
};

/// @brief 分段按钮控件的声明式载荷，承载选中变化回调
struct SegmentedButtonPayload : ElementPayload {
    /// @brief 用户换段后调用的回调，由元素持有。
    std::function<void(int)> onSelectionChanged;
};

/// @brief 菜单行原型的动作，可由元素命令临时覆盖。
struct MenuItemPayload : ElementPayload {
    Command command;
};

/// @brief 标签页控件的选中变化回调。
struct TabControlPayload : ElementPayload {
    std::function<void(int)> onSelectionChanged;
};

/// @brief 下拉选择框控件的声明式载荷，承载选中变化回调
struct ComboBoxPayload : ElementPayload {
    /// @brief 用户换项后调用的回调，由元素持有。
    std::function<void(int)> onSelectionChanged;
};

/// @brief 对话框控件的声明式载荷，承载关闭回调
struct DialogPayload : ElementPayload {
    /// @brief 对话框结束之后调用的回调，由元素持有。
    Dialog::ClosedHandler onClosed;
};

/// @brief 消息条控件的声明式载荷，承载关闭回调
struct SnackbarPayload : ElementPayload {
    /// @brief 消息条结束之后调用的回调，由元素持有。
    Snackbar::ClosedHandler onClosed;
};

/// @brief 拆分视图控件的声明式载荷，承载面板开合变化回调
struct SplitViewPayload : ElementPayload {
    /// @brief 用户收起面板后调用的回调，由元素持有。
    SplitView::PaneOpenHandler onPaneOpenChanged;
};

/// @brief 搜索框控件的声明式载荷，承载文本变化与提交回调
struct SearchBoxPayload : ElementPayload {
    /// @brief 用户改变文本后调用的回调，由元素持有。
    SearchBox::TextHandler onTextChanged;
    /// @brief 提交时调用的回调，由元素持有。
    SearchBox::SubmitHandler onSubmit;
};

/// @brief 导航视图控件的声明式载荷，承载选中、激活、开合、搜索与返回回调
struct NavigationViewPayload : ElementPayload {
    NavigationView::SelectionHandler onSelectionChanged;
    NavigationView::InvokeHandler onItemInvoked;
    NavigationView::PaneOpenHandler onPaneOpenChanged;
    NavigationView::TextHandler onSearchTextChanged;
    NavigationView::TextHandler onSearchSubmitted;
    NavigationView::BackHandler onBackRequested;
};

/// @brief 展开器控件的声明式载荷，承载展开状态变化回调
struct ExpanderPayload : ElementPayload {
    Expander::ExpandedHandler onExpandedChanged;
};

/// @brief 树视图条目的声明式载荷，承载展开状态变化回调
struct TreeViewItemPayload : ElementPayload {
    TreeViewItem::ExpandedHandler onExpandedChanged;
};

/// @brief 树视图控件的声明式载荷，承载选中与条目激活回调
struct TreeViewPayload : ElementPayload {
    TreeView::SelectionHandler onSelectionChanged;
    TreeView::InvokeHandler onItemInvoked;
};

} // namespace jewel::detail
