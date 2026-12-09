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
#include <jewel/text/text_layout.hpp>
#include <jewel/ui/control.hpp>
#include <jewel/ui/input.hpp>
#include <jewel/ui/property_key.hpp>
#include <jewel/ui/visual_states.hpp>

#include <cstddef>
#include <chrono>
#include <cstdint>
#include <memory>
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
/// 光标移动都会把光标滚进可见区域）。
///
/// @par 布局缓存
/// 折行意味着每次测量都要重新整形文本，因此布局按（文本版本、宽度、DPI、占位标志）缓存：
/// 文本、折行方式或 DPI 没变时不再重新整形。
///
/// 控件用主题的 `BodyLarge` 字号在 MD3 填充文本框表面上自绘；光标是 `Primary`
/// 颜色、宽 2 DIP 的细条，聚焦时按 1 秒周期闪烁。
///
/// @par 生命周期
/// 由 `Ref<T>` 持有；布局缓存随控件销毁。
/// @par 线程安全
/// 仅限 UI 线程。
class JEWEL_API TextBox : public Control {
public:
    /// @brief 文本框的 MD3 变体。
    enum class TextFieldVariant : std::uint8_t {
        Filled,   ///< 填充式：`SurfaceContainerHighest` 容器、上圆角、底部激活指示条。
        Outlined, ///< 描边式：透明底、四周 1 DIP `Outline` 轮廓，聚焦时变 2 DIP `Primary`。
    };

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
    /// `Wrap` 时按内容宽度折行（视觉行可以多于一行），`NoWrap` 时一行到底、水平溢出被裁剪。
    /// @param value 折行方式。
    /// @return 自身引用，便于链式调用。
    TextBox& wrapping(TextWrapping value);

    /// @brief 设置外观变体。
    ///
    /// 变体只改绘制：容器、轮廓与激活指示条各自取主题 token，交互与编辑行为完全一致。
    /// @param value 变体。
    /// @return 自身引用，便于链式调用。
    TextBox& variant(TextFieldVariant value);

    /// @brief 当前外观变体。
    /// @return 变体；默认 `Filled`。
    TextFieldVariant variant() const noexcept { return variant_; }

    /// @brief 当前主状态。
    /// @return 状态组里的当前状态。
    CommonState commonState() const { return states_.currentState<CommonState>(); }

    /// @brief 当前焦点状态。
    /// @return 焦点组里的当前状态。
    FocusState focusState() const { return states_.currentState<FocusState>(); }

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

    /// @brief 光标闪烁的半周期。
    ///
    /// 这是系统级的光标节奏（与 Windows 默认光标闪烁一致），不是设计语言里的动效 token：
    /// 它不随设计包变化，也不参与 `motionScale`——减弱动效时光标改为常亮。
    static constexpr std::chrono::milliseconds caretBlinkHalf{500};

    /// @brief 当前纵向滚动偏移。
    /// @return 内容向上滚过的距离，单位 DIP；单行时为 0。
    float scrollOffset() const noexcept { return scrollOffset_; }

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
    TextFieldVariant variantValue() const noexcept { return variant_; }
    void writeText(std::string value);
    void writePlaceholder(std::string value);
    void writeWrapping(TextWrapping value);
    void writeAcceptsReturn(bool value);
    void writeVariant(TextFieldVariant value);

public:
    // 属性标识（设计 05 §3.4）。
    /// @brief 属性标识：文本内容。
    ///
    /// 写入该键会触发重新测量，并把光标移到末尾。
    /// @param Text 名称实参 `"TextBox.Text"` 的末段，仅参与标识比较。
    /// @param Measure 失效实参，写入后触发重新测量。
    /// @return 以 `"TextBox.Text"` 为名的属性标识。
    static inline const PropertyKey<std::string> TextKey =
        detail::makeProperty<std::string, TextBox, &TextBox::writeText, &TextBox::textValue>(
            "TextBox.Text", Invalidation::Measure);

    /// @brief 属性标识：占位文本。
    ///
    /// 写入该键只触发重绘。
    /// @param Placeholder 名称实参 `"TextBox.Placeholder"` 的末段，仅参与标识比较。
    /// @param Paint 失效实参，写入后触发重绘。
    /// @return 以 `"TextBox.Placeholder"` 为名的属性标识。
    static inline const PropertyKey<std::string> PlaceholderKey =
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
    static inline const PropertyKey<TextWrapping> WrappingKey =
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
    static inline const PropertyKey<bool> AcceptsReturnKey =
        detail::makeProperty<bool,
                             TextBox,
                             &TextBox::writeAcceptsReturn,
                             &TextBox::acceptsReturn>("TextBox.AcceptsReturn",
                                                      Invalidation::Measure);

    /// @brief 属性标识：外观变体。
    ///
    /// 写入该键只触发重绘（变体不改尺寸）。
    /// @param Variant 名称实参 `"TextBox.Variant"` 的末段，仅参与标识比较。
    /// @param Paint 失效实参，写入后触发重绘。
    /// @return 以 `"TextBox.Variant"` 为名的属性标识。
    static inline const PropertyKey<TextFieldVariant> VariantKey =
        detail::makeProperty<TextFieldVariant,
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
    void collectProperties(std::vector<PropertyEntry>& properties) const override;
    /// @brief 输入框表面：命中范围与圆角一致。
    /// @return 表面形状。
    Shape surfaceGeometry() const override { return surfaceShape(); }

private:
    // 状态组声明：悬停与焦点各成一组，互斥组内切换、彼此并行。
    VisualStateManager buildStates();
    void applyCommonState(CommonState state);
    void applyFocusState(FocusState state);
    // 容器填充：变体 + 禁用态一起决定。
    Brush containerFill() const;
    // 轮廓（描边式）或激活指示条（填充式）的当前颜色角色。
    style::ColorRole indicatorRole() const;
    // 文本（或占位文本）在 `width` 内的布局；文本、宽度、DPI 或样式没变时复用上一次结果。
    const TextLayout& layoutFor(float width, bool usePlaceholder = false) const;
    // 文本或影响布局的样式变了：丢弃缓存。
    void dropLayout();
    // 输入框表面的圆角矩形，绘制与命中共用。
    Shape surfaceShape() const;
    // 内边距以内的绘制区（不含滚动）。
    Rect contentBox() const;
    // 是否可以纵向滚动：接受回车或折行都算多行。
    bool isMultiline() const noexcept;
    // 内容高度超出的部分，单位 DIP。
    float maxScroll() const;
    void clampScroll();
    // 把光标滚进可见区域。
    void ensureCaretVisible();
    void scrollBy(float dy);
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
    // `offset` 之前或之后的字簇边界的字节偏移。
    std::size_t previousBoundary(std::size_t offset) const;
    std::size_t nextBoundary(std::size_t offset) const;
    // `offset` 之前（`forward` 为假）或之后的一个词边界。
    std::size_t previousWord(std::size_t offset) const;
    std::size_t nextWord(std::size_t offset) const;

    std::string text_;
    std::string placeholder_;
    TextFieldVariant variant_ = TextFieldVariant::Filled;
    // 状态组：悬停与焦点各一组，进入动作把锚定值动到目标，绘制只读锚定值。
    VisualStateManager states_ = buildStates();
    // 悬停/焦点的过渡进度：0 静止、1 完全生效。不是属性，只在 `paint()` 里读。
    anim::AnimatedValue<float> hover_ = animatedValue(0.0f);
    anim::AnimatedValue<float> focus_ = animatedValue(0.0f);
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
    bool dragging_ = false;
    // 光标可见度：1 显示、0 隐藏，由闪烁动画驱动。
    anim::AnimatedValue<float> caretOpacity_ = animatedValue(1.0f);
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
};

} // namespace jewel
