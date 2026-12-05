#pragma once

/// @file
/// @brief 单行文本编辑器 `TextBox`：输入、光标、选择与占位文本。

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

#include <cstddef>
#include <memory>
#include <string>
#include <string_view>

namespace jewel {

/// @brief 单行文本编辑器（设计 05 §7.1、§9.4）。
///
/// 目前可用：输入（含平台输入法送来的文本）、光标移动、退格与删除、Shift 选择、
/// 单击定位光标、拖拽选择，以及文本为空时显示的占位文本。剪贴板、撤销与预编辑
/// 下划线在 §9.4 中定义，随后续输入里程碑落地。
///
/// 控件用主题的 `BodyLarge` 字号在 MD3 填充文本框表面上自绘；光标是 `Primary`
/// 颜色、宽 2 DIP 的细条。
///
/// @par 生命周期
/// 由 `Ref<T>` 持有；布局缓存随控件销毁。
/// @par 线程安全
/// 仅限 UI 线程。
class JEWEL_API TextBox : public Control {
public:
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

    /// @brief 当前文本。
    /// @return 文本的引用；未输入时为空。
    const std::string& text() const noexcept { return text_; }

    /// @brief 当前占位文本。
    /// @return 占位文本的引用；未设置时为空。
    const std::string& placeholder() const noexcept { return placeholder_; }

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

private:
    std::string textValue() const { return text_; }
    std::string placeholderValue() const { return placeholder_; }
    void writeText(std::string value);
    void writePlaceholder(std::string value);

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

protected:
    Size measure(Size availableSize) override;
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
    // `text_`（或占位文本）在 `width` 内的布局。
    TextLayout buildLayout(float width, bool usePlaceholder) const;
    // 输入框表面的圆角矩形，绘制与命中共用。
    Shape surfaceShape() const;
    // 删除选择范围（如果有），返回它的起始偏移。
    std::size_t eraseSelection();
    // 在光标处插入 `utf8`，替换当前选择范围。
    void insertAtCaret(std::string_view utf8);
    // 光标按字簇左移或右移；`extend` 为真时扩展选择范围。
    void moveCaret(bool forward, bool extend);
    void moveCaretTo(std::size_t offset, bool extend);
    // `offset` 之前或之后的字簇边界的字节偏移。
    std::size_t previousBoundary(std::size_t offset) const;
    std::size_t nextBoundary(std::size_t offset) const;

    std::string text_;
    std::string placeholder_;
    // 字节偏移，始终位于字簇边界。
    std::size_t caret_ = 0;
    // 选择范围的另一端；没有选择时与 `caret_` 相等。
    std::size_t anchor_ = 0;
    bool dragging_ = false;
};

} // namespace jewel
