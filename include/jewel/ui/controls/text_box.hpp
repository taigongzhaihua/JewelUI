#pragma once

/// @file
/// @brief 文本编辑器 `TextBox`：输入、折行、滚动、光标与选择。

// MSVC 未启用 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/graphics/brush.hpp>
#include <jewel/graphics/shape.hpp>
#include <jewel/style/control_visual.hpp>
#include <jewel/text/text_layout.hpp>
#include <jewel/ui/command.hpp>
#include <jewel/ui/control.hpp>
#include <jewel/ui/controls/menu.hpp>
#include <jewel/ui/input.hpp>
#include <jewel/ui/property_descriptor.hpp>

#include <cstddef>
#include <chrono>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace jewel {

/// @brief 文本编辑器（设计 05 §7.1、§9.4）。
///
/// 输入（含平台输入法送来的文本）、退格与删除、Shift 选择、单击定位光标、拖拽选择、
/// 上下左右/Home/End 移动、Ctrl + 左右按词移动、Ctrl+A 全选，以及文本为空时显示的
/// 占位文本。
///
/// @par 折行与滚动
/// `wrapping(Wrap)` 按内容宽度折行，`acceptsReturn(true)` 让回车插入换行；两者任一打开
/// 都算多行编辑器——期望高度随内容增长，实际高度不够时纵向滚动（滚轮、PageUp/PageDown、
/// 光标移动都会把光标滚进可见区域）。`wrapping(NoWrap)` 时文本不折行，超出内容宽的部分
/// 可横向滚动：光标移动、输入与滚轮都会保持光标可见。
///
/// @par 布局缓存
/// 折行意味着每次测量都要重新整形文本，因此布局按（文本版本、宽度、DPI、占位标志）缓存：
/// 文本、折行方式或 DPI 没变时不再重新整形。
///
/// 字体、行高、字距与文字色由设计包的视觉实现给出（`TextBoxVisual::textStyle()`）；
/// 控件只决定折行方式与行数上限。容器、轮廓或激活指示条、选区、输入法组合串、光标与多行
/// 滚动条同样全部由实现画出（设计 08 §5.9）。
///
/// @par 默认右键菜单
/// 文本框自带一份文字处理菜单（撤销/重做、剪切/复制/粘贴、全选）。菜单项在每次打开前按
/// 当下的状态重建：有没有选区决定剪切、复制可不可用，剪贴板里有没有文字决定粘贴，撤销栈
/// 决定撤销与重做；命令走的是与快捷键完全相同的那几条编辑操作。这份菜单不在
/// `contextMenu` 属性里（那个属性留给用户自己声明的菜单，会随元素快照一起走），而是由
/// `contextMenuForOpening()` 现给；用户用 `contextMenu(...)` 给了自己的菜单时，窗口用
/// 用户的那份。
///
/// @par 生命周期
/// 由 `Ref<T>` 持有；布局缓存随控件销毁。
/// @par 线程安全
/// 仅限 UI 线程。
class JEWEL_API TextBox : public Control {
public:
    /// @brief 主状态组：同一时刻只有一个是当前状态。
    enum class CommonState : std::uint8_t {
        Normal,      ///< 指针不在文本框上。
        PointerOver, ///< 指针悬停在文本框上。
    };

    /// @brief 焦点状态组：与主状态组并行。
    enum class FocusState : std::uint8_t {
        Unfocused, ///< 没有键盘焦点。
        Focused,   ///< 持有键盘焦点并显示光标。
    };

    /// @brief 用户插入文本前的校验回调。
    ///
    /// 参数是插入后的完整候选文本（已考虑当前选区），返回是否允许这次插入。它只约束
    /// 键入、回车换行与粘贴，不拦截程序化 `text()` 写入。
    using InputFilter = std::function<bool(std::string_view)>;

    /// @brief 构造空文本框，光标位于 0。
    TextBox() noexcept;

    /// @brief 以初始文本构造文本框，光标位于文本末尾。
    /// @param text 初始文本，按 UTF-8 保存。
    explicit TextBox(std::string text);

    /// @brief 在指定调度器上构造空文本框。
    /// @param[in] dispatcher 绑定到 UI 线程的调度器。
    explicit TextBox(Dispatcher& dispatcher);

    /// @brief 该类型的运行时标识。
    /// @return `TextBox` 的 `TypeId`。
    static TypeId typeTag() noexcept { return typeIdOf<TextBox>(); }

    /// @brief 实例的运行时类型标识。
    /// @return 恒为 `typeTag()`。
    TypeId typeId() const noexcept override { return typeTag(); }
    JEWEL_INSTANCE_FACTORY(TextBox)

    /// @brief 设置文本并把光标移到末尾。
    ///
    /// 与程序化重置语义相同：选择范围被清除。
    /// @param value 文本，按 UTF-8 保存。
    /// @return 自身引用，便于链式调用。
    TextBox& text(std::string value);

    /// @brief 设置占位文本。
    ///
    /// 文本为空时显示，用于提示可输入的内容。
    /// @param value 占位文本，按 UTF-8 保存；空字符串表示不显示。
    /// @return 自身引用，便于链式调用。
    TextBox& placeholder(std::string value);

    /// @brief 设置折行方式。
    ///
    /// `Wrap` 时按内容宽度折行（视觉行可以多于一行），`NoWrap` 时文本不折行、超出内容宽
    /// 的部分可横向滚动。
    /// @param value 折行方式。
    /// @return 自身引用，便于链式调用。
    TextBox& wrapping(TextWrapping value);

    /// @brief 设置外观样式名。
    ///
    /// 名字由当前设计语言包解释，框架不认识任何具体名字。写入该键只触发重绘。
    /// @param value 样式名；空字符串表示用设计包的默认样式。
    /// @return 自身引用，便于链式调用。
    TextBox& variant(std::string value);

    /// @brief 当前外观样式名。
    /// @return 样式名；未设置时为空，表示由设计包决定。
    const std::string& variant() const noexcept { return variant_; }

    /// @brief 设置用户输入校验回调。
    /// @param[in] filter 插入前的候选文本校验；空函数表示不限制。
    /// @return 自身引用，便于链式调用。
    TextBox& inputFilter(InputFilter filter);

    /// @brief 当前用户输入校验回调。
    /// @return 校验回调；未设置时为空。
    const InputFilter& inputFilter() const noexcept { return inputFilter_; }

    /// @brief 当前主状态。
    /// @return 状态组里的当前状态。
    CommonState commonState() const { return commonState_; }

    /// @brief 当前焦点状态。
    /// @return 焦点组里的当前状态。
    FocusState focusState() const { return focusState_; }

    /// @brief 是否接受回车。
    ///
    /// 为假时按回车不插入换行（单行输入框的默认行为）；为真时插入 `\n`，控件随之变成
    /// 可纵向滚动的多行编辑器。
    /// @param value 是否接受回车。
    /// @return 自身引用，便于链式调用。
    TextBox& acceptsReturn(bool value);

    /// @brief 当前折行方式。
    /// @return 折行方式。
    TextWrapping wrapping() const noexcept { return wrapping_; }

    /// @brief 是否接受回车。
    /// @return 接受回车时为 `true`。
    bool acceptsReturn() const noexcept { return acceptsReturn_; }

    /// @brief 当前纵向滚动偏移。
    /// @return 内容向上滚过的距离，单位 DIP；单行时为 0。
    float scrollOffset() const noexcept { return scrollOffset_; }

    /// @brief 当前横向滚动偏移。
    /// @return 不折行时内容向左滚过的距离，单位 DIP；折行时为 0。
    float horizontalScrollOffset() const noexcept { return horizontalScrollOffset_; }

    /// @brief 当前文本。
    /// @return 文本的引用；未输入时为空。
    const std::string& text() const noexcept { return text_; }

    /// @brief 当前占位文本。
    /// @return 占位文本的引用；未设置时为空。
    const std::string& placeholder() const noexcept { return placeholder_; }

    /// @brief 输入法正在组合的文本。
    ///
    /// 组合串只显示在光标处（带下划线），不进入 `text()`；提交后由一次普通文本
    /// 输入写入，组合串随之清空。
    /// @return 组合串的引用；没有组合时为空。
    const std::string& composition() const noexcept { return composition_; }

    /// @brief 光标位置。
    /// @return 相对 `text()` 的字节偏移，始终位于字簇边界。
    std::size_t caretIndex() const noexcept { return caret_; }

    /// @brief 选择范围的起点。
    /// @return 锚点与光标中较小者的字节偏移。
    std::size_t selectionStart() const noexcept;

    /// @brief 选择范围的字节长度。
    /// @return 字节数；只显示光标时为 0。
    std::size_t selectionLength() const noexcept;

    /// @brief 全选文本。
    ///
    /// 选择范围覆盖整个文本，光标移到末尾。
    void selectAll();

    /// @brief 选中 `offset` 所在的一个词（双击）。
    ///
    /// 词的边界与 `Ctrl+←/→` 一致：ASCII 字母数字与下划线成词，连续的非 ASCII
    /// 字节（CJK）算一段。落在空白上时只选中那一簇。
    /// @param offset 字节偏移。
    void selectWordAt(std::size_t offset);

    /// @brief 选中 `offset` 所在的段落（三击）。
    ///
    /// 段落以换行为界，因此多行框里三击选中一行文字，单行框里等于全选。
    /// @param offset 字节偏移。
    void selectParagraphAt(std::size_t offset);

private:
    std::string textValue() const { return text_; }
    std::string placeholderValue() const { return placeholder_; }
    std::string variantValue() const { return variant_; }
    void writeText(std::string value);
    void writePlaceholder(std::string value);
    void writeWrapping(TextWrapping value);
    void writeAcceptsReturn(bool value);
    void writeVariant(std::string value);

public:
    // 属性标识（设计 05 §3.4）。
    /// @brief 属性标识：文本内容。
    ///
    /// 写入该键会触发重新测量，并把光标移到末尾。
    /// @param Text 名称实参 `"TextBox.Text"` 的末段，仅参与标识比较。
    /// @param Measure 失效实参，写入后触发重新测量。
    /// @return 以 `"TextBox.Text"` 为名的属性标识。
    static inline const PropertyDescriptor<std::string> TextProperty =
        detail::makeProperty<std::string, TextBox, &TextBox::writeText, &TextBox::textValue>(
            "TextBox.Text", Invalidation::Measure);

    /// @brief 属性标识：占位文本。
    ///
    /// 写入该键只触发重绘。
    /// @param Placeholder 名称实参 `"TextBox.Placeholder"` 的末段，仅参与标识比较。
    /// @param Paint 失效实参，写入后触发重绘。
    /// @return 以 `"TextBox.Placeholder"` 为名的属性标识。
    static inline const PropertyDescriptor<std::string> PlaceholderProperty =
        detail::makeProperty<std::string,
                             TextBox,
                             &TextBox::writePlaceholder,
                             &TextBox::placeholderValue>("TextBox.Placeholder",
                                                         Invalidation::Paint);

    /// @brief 属性标识：折行方式。
    ///
    /// 写入该键会触发重新测量（折行改变行数与高度）。
    /// @param Wrapping 名称实参 `"TextBox.Wrapping"` 的末段，仅参与标识比较。
    /// @param Measure 失效实参，写入后触发重新测量。
    /// @return 以 `"TextBox.Wrapping"` 为名的属性标识。
    static inline const PropertyDescriptor<TextWrapping> WrappingProperty =
        detail::makeProperty<TextWrapping,
                             TextBox,
                             &TextBox::writeWrapping,
                             &TextBox::wrapping>("TextBox.Wrapping", Invalidation::Measure);

    /// @brief 属性标识：是否接受回车。
    ///
    /// 写入该键会触发重新测量（多行与单行的期望尺寸不同）。
    /// @param AcceptsReturn 名称实参 `"TextBox.AcceptsReturn"` 的末段，仅参与标识比较。
    /// @param Measure 失效实参，写入后触发重新测量。
    /// @return 以 `"TextBox.AcceptsReturn"` 为名的属性标识。
    static inline const PropertyDescriptor<bool> AcceptsReturnProperty =
        detail::makeProperty<bool,
                             TextBox,
                             &TextBox::writeAcceptsReturn,
                             &TextBox::acceptsReturn>("TextBox.AcceptsReturn",
                                                      Invalidation::Measure);

    /// @brief 属性标识：外观样式名。
    ///
    /// 样式名归设计包解释，因此键只比较字符串；写入该键只触发重绘（样式名不改尺寸）。
    /// @param Variant 名称实参 `"TextBox.Variant"` 的末段，仅参与标识比较。
    /// @param Paint 失效实参，写入后触发重绘。
    /// @return 以 `"TextBox.Variant"` 为名的属性标识。
    static inline const PropertyDescriptor<std::string> VariantProperty =
        detail::makeProperty<std::string,
                             TextBox,
                             &TextBox::writeVariant,
                             &TextBox::variantValue>("TextBox.Variant", Invalidation::Paint);

protected:
    Size measure(Size availableSize) override;
    void arrange(Rect finalRect) override;
    void paint(PaintContext& context) override;
    void onPointerEvent(PointerEventArgs& args) override;
    void onKeyEvent(KeyEventArgs& args) override;
    void onTextInput(TextInputEventArgs& args) override;
    void onFocusChanged(FocusEventArgs& args) override;
    Ref<Widget> contextMenuForOpening() override;
    void collectProperties(std::vector<PropertyEntry>& properties) const override;
    /// @brief 输入框表面：命中范围与圆角一致。
    /// @return 表面形状。
    Shape surfaceGeometry() const override { return visual_->surface(view()); }

private:
    void setCommonState(CommonState value);
    // 交给外观实现的输入快照。
    style::TextBoxView view() const;
    // 文本（或占位文本）在 `width` 内的布局；文本、宽度、DPI 或样式没变时复用上一次结果。
    const TextLayout& layoutFor(float width, bool usePlaceholder = false) const;
    // 文本或影响布局的样式变了：丢弃缓存。
    void dropLayout();
    // 内边距以内的绘制区（不含滚动）。
    Rect contentBox() const;
    // 是否可以纵向滚动：接受回车或折行都算多行。
    bool isMultiline() const noexcept;
    // 内容高度超出的部分，单位 DIP。
    float maxScroll() const;
    void clampScroll();
    // 不折行时横向可滚动的距离（含光标宽度），单位 DIP。
    float maxHorizontalScroll() const;
    void clampHorizontalScroll();
    // 把光标滚进可见区域。
    void ensureCaretVisible();
    void scrollBy(float dy);
    void scrollHorizontallyBy(float dx);
    float caretWidth() const;
    // 更新输入法组合串（显示在光标处，不写入文本）。
    void setComposition(std::string_view text);
    // 参与排版与绘制的文本：已提交文本 + 光标处的组合串。
    std::string displayText() const;
    // 删除选择范围（如果有），返回它的起始偏移。
    std::size_t eraseSelection();
    // 在光标处插入 `utf8`，替换当前选择范围。
    //
    // `typing` 决定这一步能否与前后连续键入合并；粘贴传 `false`，使它自占一步。
    void insertAtCaret(std::string_view utf8, bool typing = true);
    // 把插入文本套进当前选区后交给用户输入校验回调。
    bool allowsInsertion(std::string_view inserted) const;
    // 把选择范围写进剪贴板；没有选择时什么也不做。
    bool copySelection();
    // 复制并删除选择范围；写剪贴板失败时保留文本。
    void cutSelection();
    // 把剪贴板文本插入光标处，经过与键入相同的过滤。
    void paste();
    // 把光标矩形报告给窗口，供输入法安放候选窗；没有光标时报告空矩形。
    void refreshImeAnchor();
    // 撤销与重做：按编辑前的文本、光标与选择还原。
    void undo();
    void redo();
    // 记下当前状态作为一步可撤销的编辑；连续键入合并成一步。
    void recordEdit(bool typing);
    // 应用一步历史状态。
    void applySnapshot(std::string text, std::size_t caret, std::size_t anchor);
    // 打断"连续键入合并成一步"的规则：光标移动、选区变化、换个地方输入都算新的一步。
    void breakTypingRun() noexcept { lastEditTyping_ = false; }
    // 光标按字簇左移或右移；`extend` 为真时扩展选择范围。
    void moveCaret(bool forward, bool extend);
    void moveCaretTo(std::size_t offset, bool extend);
    // 按视觉行上下移动光标，保持横向位置。
    void moveCaretVertically(bool up, bool extend);
    // 移到当前视觉行的行首或行尾。
    void moveCaretLineEdge(bool toEnd, bool extend);
    // 光标所在的视觉行下标（软换行处算在下一行）。
    std::size_t lineIndexAt(std::size_t offset) const;
    // 按词移动（Ctrl + 左右）。
    void moveCaretWord(bool forward, bool extend);
    // 光标闪烁：聚焦时起一个 1 秒周期的可见/隐藏动画，失焦时停在隐藏。
    void restartCaretBlink();
    // 停掉正在跑的闪烁动画（换新周期或失焦时）。
    void stopCaretBlink();
    // 按当前状态重建默认菜单的行：可用项看选区、剪贴板与撤销栈。
    void buildDefaultContextMenu();
    // 默认菜单里的一条命令：菜单可能比输入框活得久（浮层持有它的引用），因此拿弱引用，
    // 输入框不在时什么都不做。
    Command menuCommand(std::function<void(TextBox&)> operation);
    // `offset` 之前或之后的字簇边界的字节偏移。
    std::size_t previousBoundary(std::size_t offset) const;
    std::size_t nextBoundary(std::size_t offset) const;
    // `offset` 之前（`forward` 为假）或之后的一个词边界。
    std::size_t previousWord(std::size_t offset) const;
    std::size_t nextWord(std::size_t offset) const;

    std::string text_;
    std::string placeholder_;
    // 外观样式名：空表示由设计包决定，框架不认识任何具体名字。
    std::string variant_;
    InputFilter inputFilter_;
    // 状态组：悬停与焦点各一组，状态一变就交给外观实现去起过渡。
    CommonState commonState_ = CommonState::Normal;
    FocusState focusState_ = FocusState::Unfocused;
    // 外观实现（绘制、度量、动画）由当前设计语言包提供，编译期选定；控件只转发状态。
    detail::VisualSlot<style::createTextBoxVisual> visual_{visualHost()};
    // 连击计数：与上一次按下同一位置、间隔在阈值内就算同一次连击。
    int clickCount_ = 0;
    std::chrono::steady_clock::time_point lastClickTime_{};
    Point lastClickPosition_{};
    // 输入法的组合串：只在光标处显示，回车/选词提交时才进入 `text_`。
    std::string composition_;
    // 字节偏移，始终位于字簇边界。
    std::size_t caret_ = 0;
    // 选择范围的另一端；没有选择时与 `caret_` 相等。
    std::size_t anchor_ = 0;
    TextWrapping wrapping_ = TextWrapping::NoWrap;
    bool acceptsReturn_ = false;
    // 内容向上滚过的距离，单位 DIP；单行时恒为 0。
    float scrollOffset_ = 0.0f;
    // 不折行时内容向左滚过的距离，单位 DIP；折行时恒为 0。
    float horizontalScrollOffset_ = 0.0f;
    bool dragging_ = false;
    // 光标可见度：1 显示、0 隐藏，由闪烁动画驱动。
    std::optional<anim::AnimatedValue<float>> caretOpacity_;
    // 闪烁动画的句柄。循环动画永远不会播完，必须由控件自己停：句柄是播放状态的
    // 唯一所有者，留着旧的就会让每一帧多推进一个动画。
    anim::AnimationHandle caretBlink_;
    // 布局缓存：`width`/`dpi`/文本版本/占位标志任一变化就重建。
    struct LayoutCache {
        TextLayout layout;
        float width = -1.0f;
        float dpi = 0.0f;
        std::uint64_t textVersion = 0;
        bool placeholder = false;
    };
    mutable LayoutCache textLayout_;
    mutable LayoutCache placeholderLayout_;
    // 每次文本变化自增，用来让缓存失效（文本可能只是原地修改）。
    std::uint64_t textVersion_ = 0;
    // 撤销/重做栈：每一步只存编辑前的文本与光标、选择，历史因此不持有旧布局。
    struct EditSnapshot {
        std::string text;
        std::size_t caret = 0;
        std::size_t anchor = 0;
    };
    std::vector<EditSnapshot> undoStack_;
    std::vector<EditSnapshot> redoStack_;
    // 上一步是不是连续键入：为真时下一个键入字符不再单独占一步。
    bool lastEditTyping_ = false;
    // 默认右键菜单：第一次要打开时才建（输入框是廉价对象），每次打开前按当前状态重建行。
    // 它不在 `contextMenu` 属性里——那个属性随元素快照走，会把这份带着本控件弱引用的菜单
    // 复制到另一个实例上。
    Ref<Menu> defaultMenu_;
};

} // namespace jewel
