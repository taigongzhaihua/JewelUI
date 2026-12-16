#pragma once

/// @file
/// @brief 菜单项原子控件 `MenuItem`：菜单里的一行，自己负责文字、标记、图标与动作。

// MSVC 未启用 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/core/ref.hpp>
#include <jewel/graphics/svg_document.hpp>
#include <jewel/style/control_visual.hpp>
#include <jewel/ui/command.hpp>
#include <jewel/ui/control.hpp>
#include <jewel/ui/controls/menu_types.hpp>
#include <jewel/ui/property_key.hpp>

#include <cstddef>
#include <memory>
#include <string>
#include <vector>

namespace jewel {

/// @brief 菜单里的一个原子行控件（设计 05 §12.2.5）。
///
/// `MenuItem` 自己承载一行菜单的全部内容与外观：行文字、标签下的辅助文本、右侧快捷键、
/// 行首标记或图标、行尾徽标/图标、行尾子菜单箭头、可用状态与选中动作。普通行可在 `Menu`
/// 里获得焦点并被激活；分组标题、分隔线与分组间隙是同一控件的另外几种行类型，不可聚焦
/// 也不可激活。
///
/// 文字如何排版、行多高、标记/图标怎么画，都由设计包的 `MenuItemVisual` 决定；焦点漫游、
/// 键盘/指针分发、子菜单浮层与整条菜单链的收尾由组合它们的 `Menu` 负责。
///
/// @par 生命周期
/// 由 `Ref<T>` 持有；交给 `Menu::items()` 后由菜单持有引用。
/// @par 线程安全
/// 仅限 UI 线程。
class JEWEL_API MenuItem : public Control {
public:
    /// @brief 构造一个分离的空菜单项。
    MenuItem() noexcept;

    /// @brief 在指定调度器上构造一个空菜单项。
    /// @param[in] dispatcher 绑定到 UI 线程的调度器。
    explicit MenuItem(Dispatcher& dispatcher);

    /// @brief 以行文字构造一个菜单项。
    /// @param[in] label 行文字，UTF-8 编码。
    explicit MenuItem(std::string label);

    /// @brief 销毁菜单项。
    ~MenuItem() override;

    /// @brief 该类型的运行时标识。
    /// @return `MenuItem` 的 `TypeId`。
    static TypeId typeTag() noexcept { return typeIdOf<MenuItem>(); }

    /// @brief 实例的运行时类型标识。
    /// @return 恒为 `typeTag()`。
    TypeId typeId() const noexcept override { return typeTag(); }
    JEWEL_INSTANCE_FACTORY(MenuItem)

    /// @brief 设置行文字。
    /// @param[in] value 行文字，UTF-8 编码；分隔线与分组间隙忽略。
    /// @return 自身引用，便于链式调用。
    MenuItem& label(std::string value);

    /// @brief 当前行文字。
    /// @return 行文字的引用。
    const std::string& label() const noexcept { return label_; }

    /// @brief 设置右侧快捷键提示（M3 的 trailing text 槽）。
    /// @param[in] value 快捷键文字；空表示不显示。
    /// @return 自身引用，便于链式调用。
    MenuItem& shortcut(std::string value);

    /// @brief 当前快捷键提示。
    /// @return 快捷键文字的引用；未设置时为空。
    const std::string& shortcut() const noexcept { return shortcut_; }

    /// @brief 设置标签下方的辅助说明文字。
    /// @param[in] value 辅助文本（`BodySmall`）；空表示单行菜单项。
    /// @return 自身引用，便于链式调用。
    MenuItem& supportingText(std::string value);

    /// @brief 当前辅助说明文字。
    /// @return 辅助文本的引用；未设置时为空。
    const std::string& supportingText() const noexcept { return supportingText_; }

    /// @brief 设置行尾徽标文字。
    /// @param[in] value 徽标文字（`LabelSmall`）；空表示没有徽标。
    /// @return 自身引用，便于链式调用。
    MenuItem& badge(std::string value);

    /// @brief 当前行尾徽标文字。
    /// @return 徽标文字的引用；未设置时为空。
    const std::string& badge() const noexcept { return badge_; }

    /// @brief 设置行尾图标。
    /// @param[in] value 24×24 的 SVG 文档；空文档表示没有行尾图标。
    /// @return 自身引用，便于链式调用。
    MenuItem& trailingIcon(SvgDocument value);

    /// @brief 当前行尾图标。
    /// @return 图标文档的引用；未设置时为空文档。
    const SvgDocument& trailingIcon() const noexcept { return trailingIcon_; }

    /// @brief 设置行首标记。
    /// @param[in] value 标记种类；`MenuMark::None` 表示不画标记。
    /// @return 自身引用，便于链式调用。
    MenuItem& mark(MenuMark value);

    /// @brief 当前行首标记。
    /// @return 标记种类。
    MenuMark mark() const noexcept { return mark_; }

    /// @brief 设置行首图标。
    /// @param[in] value 24×24 的 SVG 文档；空文档表示没有图标。
    /// @return 自身引用，便于链式调用。
    MenuItem& icon(SvgDocument value);

    /// @brief 当前行首图标。
    /// @return 图标文档的引用；未设置时为空文档。
    const SvgDocument& icon() const noexcept { return icon_; }

    /// @brief 设置行的类型。
    /// @param[in] value `Item`、`Heading`、`Separator` 或 `Gap`。
    /// @return 自身引用，便于链式调用。
    MenuItem& kind(MenuItemKind value);

    /// @brief 当前行的类型。
    /// @return 行的类型。
    MenuItemKind kind() const noexcept { return kind_; }

    /// @brief 设置下一级菜单。
    /// @param[in] value 下一级菜单控件（通常是另一个 `Menu`）；空表示叶子行。
    /// @return 自身引用，便于链式调用。
    MenuItem& submenu(Ref<Widget> value);

    /// @brief 当前下一级菜单。
    /// @return 下一级菜单的引用；没有时为空。
    const Ref<Widget>& submenu() const noexcept { return submenu_; }

    /// @brief 设置选中这一行时执行的动作。
    /// @param[in] value 动作命令；空表示没有动作。
    /// @return 自身引用，便于链式调用。
    MenuItem& command(Command value);

    /// @brief 当前行携带的动作命令。
    /// @return 动作命令的引用。
    const Command& command() const noexcept { return command_; }

    /// @brief 这一行能否获得当前行高亮与焦点。
    ///
    /// 只有普通行（`Item`）且可用时才可选；分组标题、分隔线与分组间隙永远不可选。
    /// @return 可选中时为 `true`。
    bool isSelectable() const noexcept;

    /// @brief 是否是当前行（由 `Menu` 写入）。
    /// @return 当前行为 `true`。
    bool isActive() const noexcept { return active_; }

    /// @brief 是否显示键盘焦点环（由 `Menu` 写入）。
    /// @return 键盘操作后为 `true`，鼠标悬停时为 `false`。
    bool isFocusVisible() const noexcept { return focusVisible_; }

    /// @brief 执行这一行的动作命令（叶子行才有动作）。
    ///
    /// 分组标题、分隔线、分组间隙、禁用的行与带子菜单的行都不会执行命令。
    void performClick();

private:
    friend class Menu;

    void writeLabel(std::string value);
    std::string labelValue() const { return label_; }
    void writeShortcut(std::string value);
    std::string shortcutValue() const { return shortcut_; }
    void writeSupportingText(std::string value);
    std::string supportingTextValue() const { return supportingText_; }
    void writeBadge(std::string value);
    std::string badgeValue() const { return badge_; }
    void writeTrailingIcon(SvgDocument value);
    SvgDocument trailingIconValue() const { return trailingIcon_; }
    void writeMark(MenuMark value);
    MenuMark markValue() const noexcept { return mark_; }
    void writeIcon(SvgDocument value);
    SvgDocument iconValue() const { return icon_; }
    void writeKind(MenuItemKind value);
    MenuItemKind kindValue() const noexcept { return kind_; }
    void writeSubmenu(Ref<Widget> value);
    Ref<Widget> submenuValue() const { return submenu_; }

    // 由 `Menu` 按整列内容设置：决定哪一条行首/行尾槽需要留出来。
    void setMenuPresentation(bool icons, bool marks, bool submenus, bool trailingIcons);
    void setGroupPlacement(bool first, bool last);
    void setActive(bool value);
    void setFocusVisible(bool value);
    style::MenuItemView view() const;

public:
    /// @brief 属性标识：行文字。
    /// @param Label 名称实参，仅参与标识比较。
    /// @param Measure 失效实参，写入后重新测量。
    /// @return 以 `"MenuItem.Label"` 为名的属性标识。
    static inline const PropertyKey<std::string> LabelKey =
        detail::makeProperty<std::string, MenuItem, &MenuItem::writeLabel,
                             &MenuItem::labelValue>("MenuItem.Label", Invalidation::Measure);

    /// @brief 属性标识：快捷键提示。
    /// @param Shortcut 名称实参，仅参与标识比较。
    /// @param Measure 失效实参，写入后重新测量。
    /// @return 以 `"MenuItem.Shortcut"` 为名的属性标识。
    static inline const PropertyKey<std::string> ShortcutKey =
        detail::makeProperty<std::string, MenuItem, &MenuItem::writeShortcut,
                             &MenuItem::shortcutValue>("MenuItem.Shortcut",
                                                       Invalidation::Measure);

    /// @brief 属性标识：标签下方的辅助文本。
    /// @param SupportingText 名称实参，仅参与标识比较。
    /// @param Measure 失效实参，写入后重新测量。
    /// @return 以 `"MenuItem.SupportingText"` 为名的属性标识。
    static inline const PropertyKey<std::string> SupportingTextKey =
        detail::makeProperty<std::string, MenuItem, &MenuItem::writeSupportingText,
                             &MenuItem::supportingTextValue>("MenuItem.SupportingText",
                                                             Invalidation::Measure);

    /// @brief 属性标识：行尾徽标文字。
    /// @param Badge 名称实参，仅参与标识比较。
    /// @param Measure 失效实参，写入后重新测量。
    /// @return 以 `"MenuItem.Badge"` 为名的属性标识。
    static inline const PropertyKey<std::string> BadgeKey =
        detail::makeProperty<std::string, MenuItem, &MenuItem::writeBadge,
                             &MenuItem::badgeValue>("MenuItem.Badge",
                                                    Invalidation::Measure);

    /// @brief 属性标识：行尾图标。
    /// @param TrailingIcon 名称实参，仅参与标识比较。
    /// @param Measure 失效实参，写入后重新测量。
    /// @return 以 `"MenuItem.TrailingIcon"` 为名的属性标识。
    static inline const PropertyKey<SvgDocument> TrailingIconKey =
        detail::makeProperty<SvgDocument, MenuItem, &MenuItem::writeTrailingIcon,
                             &MenuItem::trailingIconValue>("MenuItem.TrailingIcon",
                                                           Invalidation::Measure);

    /// @brief 属性标识：行首标记。
    /// @param Mark 名称实参，仅参与标识比较。
    /// @param Measure 失效实参，写入后重新测量。
    /// @return 以 `"MenuItem.Mark"` 为名的属性标识。
    static inline const PropertyKey<MenuMark> MarkKey =
        detail::makeProperty<MenuMark, MenuItem, &MenuItem::writeMark, &MenuItem::markValue>(
            "MenuItem.Mark", Invalidation::Measure);

    /// @brief 属性标识：行首图标。
    /// @param Icon 名称实参，仅参与标识比较。
    /// @param Measure 失效实参，写入后重新测量。
    /// @return 以 `"MenuItem.Icon"` 为名的属性标识。
    static inline const PropertyKey<SvgDocument> IconKey =
        detail::makeProperty<SvgDocument, MenuItem, &MenuItem::writeIcon,
                             &MenuItem::iconValue>("MenuItem.Icon", Invalidation::Measure);

    /// @brief 属性标识：行的类型。
    /// @param Kind 名称实参，仅参与标识比较。
    /// @param Measure 失效实参，写入后重新测量。
    /// @return 以 `"MenuItem.Kind"` 为名的属性标识。
    static inline const PropertyKey<MenuItemKind> KindKey =
        detail::makeProperty<MenuItemKind, MenuItem, &MenuItem::writeKind,
                             &MenuItem::kindValue>("MenuItem.Kind", Invalidation::Measure);

    /// @brief 属性标识：下一级菜单。
    /// @param Submenu 名称实参，仅参与标识比较。
    /// @param Measure 失效实参，写入后重新测量。
    /// @return 以 `"MenuItem.Submenu"` 为名的属性标识。
    static inline const PropertyKey<Ref<Widget>> SubmenuKey =
        detail::makeProperty<Ref<Widget>, MenuItem, &MenuItem::writeSubmenu,
                             &MenuItem::submenuValue>("MenuItem.Submenu",
                                                      Invalidation::Measure);

protected:
    /// @brief 让外观实现按行类型与内容给出期望尺寸。
    /// @param[in] availableSize 可用尺寸，单位 DIP。
    /// @return 期望尺寸，单位 DIP。
    Size measure(Size availableSize) override;

    /// @brief 绘制这一行：背景状态层、标记/图标、文字、快捷键与箭头。
    /// @param[in,out] context 绘制上下文。
    void paint(PaintContext& context) override;

    /// @brief 把文本输入转发给所属菜单做打字跳转。
    /// @param[in,out] args 文本输入事件。
    void onTextInput(TextInputEventArgs& args) override;

    /// @brief 可用状态变化时让所属菜单重新测量与整理当前行。
    /// @param[in] enabled 是否可用。
    void onEnabledChanged(bool enabled) override;

    /// @brief 收集本类声明的属性。
    /// @param[out] properties 追加属性的列表。
    void collectProperties(std::vector<PropertyEntry>& properties) const override;

    /// @brief 把声明式命令接到本行的动作上。
    /// @param[in] command 命令。
    void applyCommand(const Command& command) override;

private:
    std::string label_;
    std::string shortcut_;
    std::string supportingText_;
    std::string badge_;
    MenuMark mark_ = MenuMark::None;
    SvgDocument icon_;
    SvgDocument trailingIcon_;
    MenuItemKind kind_ = MenuItemKind::Item;
    Ref<Widget> submenu_;
    Command command_;
    bool active_ = false;
    bool focusVisible_ = false;
    bool firstInGroup_ = false;
    bool lastInGroup_ = false;
    bool iconsPresent_ = false;
    bool marksPresent_ = false;
    bool submenusPresent_ = false;
    bool trailingIconsPresent_ = false;
    std::unique_ptr<style::MenuItemVisual> visual_ =
        style::createMenuItemVisual(visualHost());
};

} // namespace jewel
