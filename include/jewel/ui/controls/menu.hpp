#pragma once

/// @file
/// @brief 菜单 `Menu`：一列可点的行，外观（容器、行高、高亮）由设计包决定。

// MSVC 未启用 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/style/control_visual.hpp>
#include <jewel/ui/control.hpp>
#include <jewel/ui/controls/menu_entry.hpp>
#include <jewel/ui/type_id.hpp>

#include <cstddef>
#include <functional>
#include <string>
#include <vector>

namespace jewel {

/// @brief 菜单控件：一组行 + 一个高亮行，自己处理键盘漫游。
///
/// 它只是"菜单的内容"，不负责出现与消失：浮层窗口、点外面关闭、Esc 这类**弹出语义**归
/// `Popup`（见设计 05 §12.2），菜单只把它收到的激活与取消上报给宿主。这样同一个 `Menu`
/// 既能挂在浮层里（下拉菜单），也能当窗口里的常驻菜单用。
///
/// 行怎么画、每行多高、命中哪一行、行首放标记还是图标，全在设计包的 `MenuVisual` 里；
/// 控件只存顺序、高亮下标与两个回调。每一行选中之后做什么写在 `MenuEntry::command` 上
/// （与按钮的 `Command` 同一个意思），因此同一份菜单既可以是外观演示，也能真的操作状态。
class JEWEL_API Menu : public Control {
public:
    /// @brief 激活某一行时的回调。
    ///
    /// 叶子行被选中时先执行它自己的 `MenuEntry::command`，再调用这个回调。行的动作写在
    /// 行上；这里只留给"所有行都适用"的收尾（记日志、统计）。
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

    /// @brief 设置菜单项。
    ///
    /// 行序即数据序：键盘上下移动与绘制都按同一份顺序，分隔线也占一行（但不可选中）。
    /// 写入后高亮回到"无"，避免下标指到已经不存在的行。
    /// @param[in] value 菜单项。
    /// @return 自身引用，便于链式调用。
    Menu& items(std::vector<MenuEntry> value);

    /// @brief 当前菜单项。
    /// @return 菜单项的引用。
    const std::vector<MenuEntry>& items() const noexcept { return items_; }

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
    std::size_t initialHighlight() const noexcept { return initialHighlight_; }

    /// @brief 当前高亮的行。
    /// @return 行下标；没有高亮时为 `kNoEntry`。
    std::size_t highlighted() const noexcept { return highlighted_; }

    /// @brief 内容相对容器的纵向滚动量。
    /// @return 偏移，单位 DIP；0 表示从第一行开始。
    float scrollOffset() const noexcept { return scrollOffset_; }

    /// @brief 没有高亮行的取值。
    static constexpr std::size_t kNoEntry = style::MenuView::kNoEntry;

    /// @brief 菜单四周为阴影预留的空白。
    ///
    /// 与提示条同理：留白算进期望尺寸，浮层摆放时再扣掉，容器才会落在锚点上。
    /// @return 四边留白，单位 DIP。
    Thickness visualInset() const override;

protected:
    /// @brief 让外观实现按行内容给出期望尺寸（含内边距与阴影留白）。
    /// @param[in] availableSize 可用尺寸，单位 DIP。
    /// @return 期望尺寸，单位 DIP。
    Size measure(Size availableSize) override;

    /// @brief 绘制菜单：容器、分隔线、每一行与高亮都由外观实现负责。
    /// @param[in,out] context 绘制上下文。
    void paint(PaintContext& context) override;

    /// @brief 键盘漫游：上下/Home/End 移动高亮，Enter/Space 激活，Esc 取消。
    /// @param[in,out] args 按键事件。
    void onKeyEvent(KeyEventArgs& args) override;

    /// @brief 指针：移动换高亮，按下激活。
    /// @param[in,out] args 指针事件。
    void onPointerEvent(PointerEventArgs& args) override;

    /// @brief 打字跳转：输入的首字母/文字跳到匹配的那一行。
    /// @param[in,out] args 文本输入事件。
    void onTextInput(TextInputEventArgs& args) override;

    /// @brief 拿到焦点时把高亮落到第一行可用的行上。
    /// @param[in,out] args 焦点事件。
    void onFocusChanged(FocusEventArgs& args) override;

private:
    // 交给外观实现的输入快照；每次需要时按当前状态现做。
    style::MenuView view() const;
    // 把高亮挪到 `from` 之后（`step` 为 +1/-1）的第一个可用行，到头则回绕。
    void moveHighlight(int step);
    // 落到第一行/最后一行可用的行。
    void highlightFirst();
    void highlightLast();
    // 激活一行：有下一级的行只展开，叶子行才真的回调。
    void activate(std::size_t index);
    void setHighlighted(std::size_t index);
    // 展开第 `index` 行的子菜单（锚点就是这一行）。
    void expand(std::size_t index);
    // 收起本菜单展开的子菜单（不动本菜单自己）。
    void collapseSubmenu();
    // 菜单住在浮层窗口里时，收起**本级**浮层（Esc / 左方向键回到上级）。
    void closeOverlay();
    // 选中一项之后收整条菜单链：上级菜单也不该留在屏幕上。
    void closeChain();
    // 把高亮行滚进可见范围（菜单比可用高度高时）。
    void ensureVisible(std::size_t index);
    // 打字跳转：从高亮行的下一行开始找以 `prefix_` 开头的可用行。
    bool jumpToPrefix();

    std::vector<MenuEntry> items_;
    std::size_t highlighted_ = kNoEntry;
    // 打开时先落在哪一行（下拉框用当前选中项）；`kNoEntry` 表示落到第一行可选的行。
    std::size_t initialHighlight_ = kNoEntry;
    // 当前展开着子菜单的行；`kNoEntry` 表示没有。指针悬停据此判断要不要重新展开，
    // 焦点回到本菜单时清空——那一刻说明下一级已经收起了。
    std::size_t expandedRow_ = kNoEntry;
    float scrollOffset_ = 0.0f;
    // 打字跳转的缓冲区：连续输入算一个词，找不到匹配时退回最后一个字符。
    std::string typed_;
    ActivateHandler activate_;
    DismissHandler dismiss_;
    // 外观实现由当前设计语言包提供，编译期选定；控件只转发。
    std::unique_ptr<style::MenuVisual> visual_ = style::createMenuVisual(visualHost());
};

} // namespace jewel
