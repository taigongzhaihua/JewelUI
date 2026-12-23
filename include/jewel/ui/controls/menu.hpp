#pragma once

/// @file
/// @brief 菜单 `Menu`：组合一列 `MenuItem` 原子控件，负责焦点漫游与子菜单链。

// MSVC 未启用 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/style/control_visual.hpp>
#include <jewel/ui/control.hpp>
#include <jewel/ui/controls/menu_item.hpp>
#include <jewel/ui/type_id.hpp>

#include <cstddef>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace jewel {

/// @brief 菜单控件（设计 05 §12.2.5）：一列 `MenuItem` 原子控件。
///
/// 它只是"菜单的内容"，不负责出现与消失：浮层窗口、点外面关闭、Esc 这类**弹出语义**归
/// `Popup`（见设计 05 §12.2），菜单只把它收到的激活与取消上报给宿主。这样同一个 `Menu`
/// 既能挂在浮层里（下拉菜单），也能当窗口里的常驻菜单用。
///
/// 菜单不再把行当数据画：每一行是一个 `MenuItem` 控件，自己携带文字、快捷键、标记、
/// 图标、子菜单与动作，并由设计包的 `MenuItemVisual` 绘制。`Menu` 负责组合它们：
/// 按整列内容决定哪些行首/行尾槽要留、测量与滚动、单个 Tab 停靠点的 roving focus
/// （当前行持有真实键盘焦点，方向键把焦点交给下一行）、打字跳转、子菜单展开与收起。
///
/// @par 生命周期
/// 由 `Ref<T>` 持有；`items()` 持有的 `MenuItem` 也由菜单持有引用。
/// @par 线程安全
/// 仅限 UI 线程。
class JEWEL_API Menu : public Control {
public:
    /// @brief 激活某一行时的回调。
    ///
    /// 叶子行被选中时先执行它自己的 `MenuItem::command()`，再调用这个回调。行的动作写在
    /// 行上；这里只留给“所有行都适用”的收尾（记日志、统计）。
    /// @param[in] index 行下标（与 `items()` 的顺序一致）。
    using ActivateHandler = std::function<void(std::size_t)>;

    /// @brief 用户取消菜单（Esc）时的回调。
    using DismissHandler = std::function<void()>;

    /// @brief 菜单的类型标识。
    /// @return 该类型的稳定标识。
    static TypeId typeTag() noexcept { return typeIdOf<Menu>(); }

    /// @brief 实例的运行时类型标识。
    /// @return 恒为 `typeTag()`。
    TypeId typeId() const noexcept override { return typeTag(); }
    JEWEL_INSTANCE_FACTORY(Menu)

    /// @brief 构造空菜单。
    Menu();

    /// @brief 以显式调度器构造空菜单。
    /// @param[in] dispatcher 所属调度器。
    explicit Menu(Dispatcher& dispatcher);

    /// @brief 销毁菜单及其内部项视口。
    ~Menu() override;

    /// @brief 设置菜单项控件。
    ///
    /// 行序即子控件顺序：键盘漫游、滚动与视觉顺序都按同一份顺序。分组标题、分隔线与
    /// 分组间隙也是 `MenuItem`（不同的 `kind()`），同样参与测量但不可选中；`Gap` 把
    /// 菜单切成多个独立圆角容器，组间留 2 DIP。写入后高亮回到“无”，旧下标不会再指向
    /// 新的一行。
    /// @param[in] value 菜单项控件列表。
    /// @return 自身引用，便于链式调用。
    Menu& items(std::vector<Ref<MenuItem>> value);

    /// @brief 当前菜单项控件。
    /// @return 菜单项控件列表的引用。
    const std::vector<Ref<MenuItem>>& items() const noexcept;

    /// @brief 菜单项数量。
    /// @return 行数（含分组标题、分隔线与分组间隙）。
    std::size_t itemCount() const noexcept;

    /// @brief 按下标取菜单项。
    /// @param[in] index 行下标。
    /// @return 菜单项指针；越界或空项时为 `nullptr`。
    MenuItem* itemAt(std::size_t index) const noexcept;

    /// @brief 设置激活回调。
    /// @param[in] handler 回调；空表示不关心。
    /// @return 自身引用，便于链式调用。
    Menu& onActivate(ActivateHandler handler);

    /// @brief 设置取消回调（Esc）。
    /// @param[in] handler 回调；空表示不关心。
    /// @return 自身引用，便于链式调用。
    Menu& onDismiss(DismissHandler handler);

    /// @brief 菜单打开时先高亮哪一行。
    ///
    /// 默认 `kNoEntry`：拿到焦点时落到第一行可选的行上。下拉选择框用它让菜单一打开就停在
    /// 当前选中项上。下标指向不可选的行（分隔线、分组标题、禁用）或越界时按默认处理。
    /// `items()` 换行时一并清掉——旧下标可能已经指到别人身上。
    /// @param index 行下标；`kNoEntry` 表示不指定。
    /// @return 自身引用，便于链式调用。
    Menu& initialHighlight(std::size_t index);

    /// @brief 菜单打开时先高亮的行。
    /// @return 行下标；没有指定时为 `kNoEntry`。
    std::size_t initialHighlight() const noexcept;

    /// @brief 当前高亮的行（也是 roving focus 的当前行）。
    /// @return 行下标；没有高亮时为 `kNoEntry`。
    std::size_t highlighted() const noexcept;

    /// @brief 内容相对容器的纵向滚动量。
    /// @return 偏移，单位 DIP；0 表示从第一行开始。
    float scrollOffset() const noexcept;

    /// @brief 没有高亮行的取值。
    static constexpr std::size_t kNoEntry = static_cast<std::size_t>(-1);

    /// @brief 菜单四周为阴影预留的空白。
    ///
    /// 与提示条同理：留白算进期望尺寸，浮层摆放时再扣掉，容器才会落在锚点上。
    /// @return 四边留白，单位 DIP。
    Thickness visualInset() const override;

protected:
    /// @brief 保存激活与关闭回调。
    /// @return 菜单事件载荷。
    std::shared_ptr<const detail::ElementPayload> snapshotPayload() const override;

    /// @brief 让菜单容器外观按内容尺寸给出期望尺寸（含内边距与阴影留白）。
    /// @param[in] availableSize 可用尺寸，单位 DIP。
    /// @return 期望尺寸，单位 DIP。
    Size measure(Size availableSize) override;

    /// @brief 把项视口摆进卡片，并把滚动偏移与内边距交给视口。
    /// @param[in] finalRect 最终矩形，单位 DIP。
    void arrange(Rect finalRect) override;

    /// @brief 绘制菜单容器（卡片与阴影）；各行由 `MenuItem` 自己绘制。
    /// @param[in,out] context 绘制上下文。
    void paint(PaintContext& context) override;

    /// @brief 键盘漫游：上下/Home/End 移动当前行与焦点，Enter/Space 激活，Esc 取消。
    /// @param[in,out] args 按键事件。
    void onKeyEvent(KeyEventArgs& args) override;

    /// @brief 指针：移动换当前行，按下激活。
    /// @param[in,out] args 指针事件。
    void onPointerEvent(PointerEventArgs& args) override;

    /// @brief 打字跳转：输入的首字母/文字跳到匹配的那一行。
    /// @param[in,out] args 文本输入事件。
    void onTextInput(TextInputEventArgs& args) override;

    /// @brief 拿到焦点时把当前行落到第一行可用的行上并交给它焦点。
    /// @param[in,out] args 焦点事件。
    void onFocusChanged(FocusEventArgs& args) override;

private:
    friend class MenuItem;

    class Impl;

    void initialize(Dispatcher* dispatcher);
    // 交给容器外观实现的输入快照；每次需要时按当前状态现做。
    style::MenuView view();
    // 按当前滚动位置算出每个分组容器的矩形（没有有效 Gap 时为空）。
    void updateGroupBounds();
    // 按整列内容更新每个菜单项的共享槽标志。
    void updatePresentation();
    // 让当前项成为唯一可聚焦的行，并决定是否显示键盘焦点环。
    void applyRovingFocus(bool focusVisible);
    // 鼠标悬停只更新当前行的视觉高亮，不移动真实焦点、不显示焦点环。
    void applyActiveHighlight();
    void highlightFromPointer(std::size_t index);
    void focusActiveItem();
    bool menuHasFocus() const;
    std::size_t indexOf(const MenuItem* item) const noexcept;
    // 把当前行挪到 `index`（可附带把真实焦点交给它，并控制焦点环可见性）。
    void setHighlighted(std::size_t index, bool moveFocus, bool focusVisible);
    // 把当前行挪到 `from` 之后（`step` 为 +1/-1）的第一个可用行，到头则回绕。
    void moveHighlight(int step);
    // 落到第一行/最后一行可用的行。
    void highlightFirst();
    void highlightLast();
    // 激活一行：有下一级的行只展开，叶子行才真的回调。
    void activate(std::size_t index);
    // 展开第 `index` 行的子菜单（锚点就是这一行）。
    void expand(std::size_t index);
    // 收起本菜单展开的子菜单（不动本菜单自己）。
    void collapseSubmenu();
    // 菜单住在浮层窗口里时，收起**本级**浮层（Esc / 左方向键回到上级）。
    void closeOverlay();
    // 选中一项之后收整条菜单链：上级菜单也不该留在屏幕上。
    void closeChain();
    // 把当前行滚进可见范围（菜单比可用高度高时）。
    void ensureVisible(std::size_t index);
    // 打字跳转：从当前行的下一行开始找以 `typed_` 开头的可用行。
    bool jumpToPrefix();
    // 菜单项获得文本输入时转到这里；焦点在菜单项上而不是菜单本身。
    void handleTextInput(TextInputEventArgs& args);
    // 一行的期望高度与整列内容高度。
    float itemExtent(std::size_t index) const;
    float totalItemHeight() const;
    // 某一行在菜单本地坐标里的矩形（已含滚动偏移）。
    Rect itemRectInMenu(std::size_t index) const;

    // 外观实现由当前设计语言包提供，编译期选定；控件只转发。
    detail::VisualSlot<style::createMenuVisual> visual_{visualHost()};
    std::unique_ptr<Impl> impl_;
};

} // namespace jewel
