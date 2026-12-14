#pragma once

/// @file
/// @brief 菜单项的纯数据模型。
///
/// 它被两处共用：`Menu` 控件持有它、菜单的外观实现（`MenuVisual`）绘制它。放在独立
/// 头里是为了让设计包不必反过来依赖控件头——`control_visual.hpp` 与 `menu.hpp` 都只
/// 需要这一个类型。
///
/// 唯一带实现的一点是子菜单：它是控件句柄（`Ref<Widget>`），因为子菜单带着回调、高亮与
/// 滚动状态，不是一份可以画出来的数据。外观实现只关心"有没有下一级"（画个小箭头），
/// 展开与收起的语义全在 `Menu` 与窗口那边。

// MSVC 未启用 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/ref.hpp>
// `Ref<Widget>` 的析构要 `Widget` 是完整类型（引用计数在 `Object` 上），因此这里不能
// 只前向声明：菜单项会被各处的容器按值持有与销毁。
#include <jewel/graphics/svg_document.hpp>
#include <jewel/ui/widget.hpp>

#include <string>

namespace jewel {

/// @brief 行首的标记。
///
/// MD3 的菜单用对勾表示"开关型"的选中、用圆点表示"单选组"里的选中；两者占同一条槽，
/// 因此菜单里只要有一个带标记的行，所有行都会留出这条槽，文字不会一行一个缩进。
enum class MenuMark : std::uint8_t {
    None,  ///< 不画标记。
    Check, ///< 对勾：多选或开/关。
    Radio  ///< 圆点：一组里只能选一个。
};

/// @brief 菜单里的一行。
///
/// 分隔线与分组标题也各占一行（`separator` / `heading` 为真时其余字段被忽略，标题的
/// `label` 除外）：菜单的行序因此就是数据序，键盘上下移动也按同一条序列走。
struct MenuEntry {
    std::string label;    ///< 行文字，UTF-8 编码；分隔线忽略。
    /// @brief 这一行是分组标题。
    ///
    /// 分组标题只有一行字：不能高亮、不能激活、键盘漫游与打字跳转都跳过它，也没有
    /// 快捷键、标记、图标与下一级（写了也被忽略）。它和分隔线一样占一行，用来把一列
    /// 菜单项分成几段。
    bool heading = false;
    std::string shortcut; ///< 右侧的快捷键提示；空表示不画。
    bool enabled = true;  ///< 为假时整行不可点、文字变淡。
    MenuMark mark = MenuMark::None; ///< 行首标记。
    /// @brief 行首图标（通常 24×24 的 SVG）。
    ///
    /// 与标记共用同一条行首槽：`mark` 非空时画标记、否则画图标——菜单的"状态"比"装饰"
    /// 重要，一行同时有两样也只画得下一样。`currentColor` 由设计包按行的文字色解析，
    /// 因此图标会跟着主题与禁用态变色。
    SvgDocument icon;
    bool separator = false;         ///< 这一行是分隔线。
    /// @brief 下一级菜单的内容（通常又是一个 `Menu`）。
    ///
    /// 空表示这一行没有下一级，激活它就真的激活；非空时行尾画一个小箭头，激活它只会
    /// **展开**——菜单的"选择"落在叶子行上。
    Ref<Widget> submenu;

    /// @brief 按全部字段比较两行。
    /// @param[in] other 待比较的行。
    /// @return 全部字段相等时为 `true`。
    friend bool operator==(const MenuEntry&, const MenuEntry&) = default;
};

} // namespace jewel
