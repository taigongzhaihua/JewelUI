#pragma once

/// @file
/// @brief 静态文本控件 `TextBlock`：主题字号阶梯、排版与装饰线。

// MSVC 未启用 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/graphics/brush.hpp>
#include <jewel/style/color_role.hpp>
#include <jewel/style/control_visual.hpp>
#include <jewel/text/text_layout.hpp>
#include <jewel/text/text_style.hpp>
#include <jewel/ui/control.hpp>

#include <cstdint>
#include <initializer_list>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace jewel {

/// @brief 使用主题字号阶梯绘制的静态文本（设计 05 §2.2、§7.1）。
///
/// 字体、行高与字距来自 `theme().typography()`，设计语言或主题切换因此无需
/// 修改控件代码即可改变文本外观。`font()` 写入完整字体（含字号）并优先于令牌；
/// `fontFamily()`/`fontSize()`/`fontWeight()`/`fontStyle()` 在那之上逐项叠加，
/// 与 Flutter 的 `TextStyle.copyWith` 同构；其余 setter 每次只覆盖一个令牌。
///
/// 文本块不参与命中测试，也不能获得焦点：标签不会从拥有它的控件那里抢走指针。
/// 绘制是文本布局变成字形运行的唯一位置，装饰线也因此在这里绘制。
///
/// @par 生命周期
/// 由 `Ref<T>` 持有；布局缓存随控件销毁。
/// @par 线程安全
/// 仅限 UI 线程。
class JEWEL_API TextBlock : public Control {
public:
    /// @brief 构造空文本块，字号阶梯为 `BodyMedium`。
    TextBlock() noexcept;

    /// @brief 以初始文本构造文本块。
    /// @param text 文本内容，按 UTF-8 保存。
    explicit TextBlock(std::string text);

    /// @brief 在指定调度器上构造空文本块。
    /// @param[in] dispatcher 绑定到 UI 线程的调度器。
    explicit TextBlock(Dispatcher& dispatcher);

    /// @brief 该类型的运行时标识。
    /// @return `TextBlock` 的 `TypeId`。
    static TypeId typeTag() noexcept { return typeIdOf<TextBlock>(); }

    /// @brief 实例的运行时类型标识。
    /// @return 恒为 `typeTag()`。
    TypeId typeId() const noexcept override { return typeTag(); }
    JEWEL_INSTANCE_FACTORY(TextBlock)

    /// @brief 设置文本内容。
    /// @param value 文本，按 UTF-8 保存；空字符串表示不绘制。
    /// @return 自身引用，便于链式调用。
    TextBlock& text(std::string value);

    /// @brief 选择主题字号阶梯。
    /// @param value 字号阶梯；默认 `style::TypeScale::BodyMedium`。
    /// @return 自身引用，便于链式调用。
    TextBlock& typeScale(style::TypeScale value);

    /// @brief 设置完整字体覆盖。
    ///
    /// 写入 `Control::FontProperty`；细分覆盖（`fontFamily()`/`fontSize()`/
    /// `fontWeight()`/`fontStyle()`）叠加在它之上。
    /// @param[in] value 字体，含字号，单位 DIP。
    /// @return 自身引用。
    TextBlock& font(Font value);

    /// @brief 读取整体字体覆盖。
    /// @return 字体；未覆盖时为无效字体。
    const Font& font() const noexcept { return Control::font(); }

    /// @brief 设置文本前景色。
    ///
    /// 写入 `Control::ForegroundProperty`；空画刷表示不覆盖，绘制沿用主题前景色
    /// （`OnSurface`）。
    /// @param value 画刷。
    /// @return 自身引用，便于链式调用。
    TextBlock& foreground(Brush value);

    /// @brief 设置行高。
    /// @param multiplier 相对字号的倍数；未设置时取令牌值。
    /// @return 自身引用，便于链式调用。
    TextBlock& lineHeight(float multiplier);

    /// @brief 设置字距。
    /// @param dip 每个字簇之后的额外推进量，单位 DIP；未设置时取令牌值。
    /// @return 自身引用，便于链式调用。
    TextBlock& letterSpacing(float dip);

    /// @brief 设置行内对齐方式。
    /// @param value 对齐方式；默认 `TextAlignment::Start`。
    /// @return 自身引用，便于链式调用。
    TextBlock& alignment(TextAlignment value);

    /// @brief 设置换行方式。
    /// @param value 换行方式；默认 `TextWrapping::Wrap`。
    /// @return 自身引用，便于链式调用。
    TextBlock& wrapping(TextWrapping value);

    /// @brief 设置超出行数时的截断方式。
    /// @param value 截断方式；默认 `TextTrimming::None`。
    /// @return 自身引用，便于链式调用。
    TextBlock& trimming(TextTrimming value);

    /// @brief 设置最大行数。
    /// @param value 最大行数；0 表示不限，超出的行被丢弃。
    /// @return 自身引用，便于链式调用。
    TextBlock& maxLines(std::uint32_t value);

    /// @brief 设置装饰线。
    /// @param value 装饰线列表，按绘制顺序排列；空列表表示没有装饰线。
    /// @return 自身引用，便于链式调用。
    TextBlock& decorations(std::initializer_list<TextDecoration> value);

    /// @brief 当前文本内容。
    /// @return 文本的引用；未设置时为空。
    const std::string& text() const noexcept { return text_; }

    /// @brief 当前字号阶梯。
    /// @return 字号阶梯；默认 `style::TypeScale::BodyMedium`。
    style::TypeScale typeScale() const noexcept { return typeScale_; }

    /// @brief 当前行高倍数。
    /// @return 相对字号的倍数；未设置时为空，由令牌决定。
    std::optional<float> lineHeight() const noexcept { return lineHeight_; }

    /// @brief 当前字距。
    /// @return 每个字簇之后的额外推进量，单位 DIP；未设置时为空，由令牌决定。
    std::optional<float> letterSpacing() const noexcept { return letterSpacing_; }

    /// @brief 当前行内对齐方式。
    /// @return 对齐方式；默认 `TextAlignment::Start`。
    TextAlignment alignment() const noexcept { return alignment_; }

    /// @brief 当前换行方式。
    /// @return 换行方式；默认 `TextWrapping::Wrap`。
    TextWrapping wrapping() const noexcept { return wrapping_; }

    /// @brief 当前截断方式。
    /// @return 截断方式；默认 `TextTrimming::None`。
    TextTrimming trimming() const noexcept { return trimming_; }

    /// @brief 当前最大行数。
    /// @return 最大行数；0 表示不限。
    std::uint32_t maxLines() const noexcept { return maxLines_; }

    /// @brief 当前装饰线。
    /// @return 装饰线列表的副本；未设置时为空。
    std::vector<TextDecoration> decorations() const { return decorations_; }

    /// @brief 当前显式前景覆盖。
    /// @return 覆盖用的画刷；空表示由设计包决定文字色。
    Brush foreground() const;

    /// @brief 最近一次测量产生的布局。
    /// @return 布局的引用；文本块尚未测量时为空布局。
    const TextLayout& textLayout() const noexcept { return layout_; }

protected:
    Size measure(Size availableSize) override;
    void paint(PaintContext& context) override;
    void collectProperties(std::vector<PropertyEntry>& properties) const override;

private:
    // 交给外观实现的输入快照。
    style::TextBlockView view() const;
    // 外观实现给的令牌加上显式覆盖，即把文本变成布局所需的全部输入。
    TextStyle resolveStyle() const;
    // 按 `availableWidth` 排版；相同输入的重复调用由布局缓存直接命中。
    void updateLayout(float availableWidth);

    // 属性键下方的原始写入函数。
    std::string textValue() const { return text_; }

    void writeText(std::string value);
    void writeTypeScale(style::TypeScale value);
    void writeLineHeight(std::optional<float> value);
    void writeLetterSpacing(std::optional<float> value);
    void writeAlignment(TextAlignment value);
    void writeWrapping(TextWrapping value);
    void writeTrimming(TextTrimming value);
    void writeMaxLines(std::uint32_t value);
    void writeDecorations(std::vector<TextDecoration> value);

public:
    // 属性标识（设计 05 §3.4）。`Font` 与 `Foreground` 复用 `Control` 的外观键：
    // `Control::FontProperty` 与 `Control::ForegroundProperty`。
    /// @brief 属性标识：文本内容。
    ///
    /// 写入该键会触发重新测量。
    /// @param Text 名称实参 `"TextBlock.Text"` 的末段，仅参与标识比较。
    /// @param Measure 失效实参，写入后触发重新测量。
    /// @return 以 `"TextBlock.Text"` 为名的属性标识。
    static inline const PropertyDescriptor<std::string> TextProperty =
        detail::makeProperty<std::string, TextBlock, &TextBlock::writeText, &TextBlock::textValue>(
            "TextBlock.Text", Invalidation::Measure);

    /// @brief 属性标识：字号阶梯。
    ///
    /// 写入该键会触发重新测量。
    /// @param TypeScale 名称实参 `"TextBlock.TypeScale"` 的末段，仅参与标识比较。
    /// @param Measure 失效实参，写入后触发重新测量。
    /// @return 以 `"TextBlock.TypeScale"` 为名的属性标识。
    static inline const PropertyDescriptor<style::TypeScale> TypeScaleProperty =
        detail::makeProperty<style::TypeScale,
                             TextBlock,
                             &TextBlock::writeTypeScale,
                             &TextBlock::typeScale>("TextBlock.TypeScale", Invalidation::Measure);

    /// @brief 属性标识：行高倍数。
    ///
    /// 写入该键会触发重新测量。
    /// @param LineHeight 名称实参 `"TextBlock.LineHeight"` 的末段，仅参与标识比较。
    /// @param Measure 失效实参，写入后触发重新测量。
    /// @return 以 `"TextBlock.LineHeight"` 为名的属性标识。
    static inline const PropertyDescriptor<std::optional<float>> LineHeightProperty =
        detail::makeProperty<std::optional<float>,
                             TextBlock,
                             &TextBlock::writeLineHeight,
                             &TextBlock::lineHeight>("TextBlock.LineHeight", Invalidation::Measure);

    /// @brief 属性标识：字距。
    ///
    /// 写入该键会触发重新测量。
    /// @param LetterSpacing 名称实参 `"TextBlock.LetterSpacing"` 的末段，仅参与标识
    ///        比较。
    /// @param Measure 失效实参，写入后触发重新测量。
    /// @return 以 `"TextBlock.LetterSpacing"` 为名的属性标识。
    static inline const PropertyDescriptor<std::optional<float>> LetterSpacingProperty =
        detail::makeProperty<std::optional<float>,
                             TextBlock,
                             &TextBlock::writeLetterSpacing,
                             &TextBlock::letterSpacing>("TextBlock.LetterSpacing",
                                                        Invalidation::Measure);

    /// @brief 属性标识：行内对齐方式。
    ///
    /// 写入该键会触发重新测量。
    /// @param Alignment 名称实参 `"TextBlock.Alignment"` 的末段，仅参与标识比较。
    /// @param Measure 失效实参，写入后触发重新测量。
    /// @return 以 `"TextBlock.Alignment"` 为名的属性标识。
    static inline const PropertyDescriptor<TextAlignment> AlignmentProperty = detail::
        makeProperty<TextAlignment, TextBlock, &TextBlock::writeAlignment, &TextBlock::alignment>(
            "TextBlock.Alignment", Invalidation::Measure);

    /// @brief 属性标识：换行方式。
    ///
    /// 写入该键会触发重新测量。
    /// @param Wrapping 名称实参 `"TextBlock.Wrapping"` 的末段，仅参与标识比较。
    /// @param Measure 失效实参，写入后触发重新测量。
    /// @return 以 `"TextBlock.Wrapping"` 为名的属性标识。
    static inline const PropertyDescriptor<TextWrapping> WrappingProperty = detail::
        makeProperty<TextWrapping, TextBlock, &TextBlock::writeWrapping, &TextBlock::wrapping>(
            "TextBlock.Wrapping", Invalidation::Measure);

    /// @brief 属性标识：截断方式。
    ///
    /// 写入该键会触发重新测量。
    /// @param Trimming 名称实参 `"TextBlock.Trimming"` 的末段，仅参与标识比较。
    /// @param Measure 失效实参，写入后触发重新测量。
    /// @return 以 `"TextBlock.Trimming"` 为名的属性标识。
    static inline const PropertyDescriptor<TextTrimming> TrimmingProperty = detail::
        makeProperty<TextTrimming, TextBlock, &TextBlock::writeTrimming, &TextBlock::trimming>(
            "TextBlock.Trimming", Invalidation::Measure);

    /// @brief 属性标识：最大行数。
    ///
    /// 写入该键会触发重新测量。
    /// @param MaxLines 名称实参 `"TextBlock.MaxLines"` 的末段，仅参与标识比较。
    /// @param Measure 失效实参，写入后触发重新测量。
    /// @return 以 `"TextBlock.MaxLines"` 为名的属性标识。
    static inline const PropertyDescriptor<std::uint32_t> MaxLinesProperty = detail::
        makeProperty<std::uint32_t, TextBlock, &TextBlock::writeMaxLines, &TextBlock::maxLines>(
            "TextBlock.MaxLines", Invalidation::Measure);

    /// @brief 属性标识：装饰线。
    ///
    /// 写入该键会触发重新测量；实现位于 `.cpp`，因为列表类型不需要额外适配。
    static const PropertyDescriptor<std::vector<TextDecoration>> DecorationsProperty;

private:
    std::string text_;
    style::TypeScale typeScale_ = style::TypeScale::BodyMedium;
    std::optional<float> lineHeight_;
    std::optional<float> letterSpacing_;
    TextAlignment alignment_ = TextAlignment::Start;
    TextWrapping wrapping_ = TextWrapping::Wrap;
    TextTrimming trimming_ = TextTrimming::None;
    std::uint32_t maxLines_ = 0;
    std::vector<TextDecoration> decorations_;
    TextLayout layout_;
    float layoutWidth_ = -1.0f;
    // 外观实现（字体、文字色、落笔）由当前设计语言包提供，编译期选定。
    detail::VisualSlot<style::createTextBlockVisual> visual_{visualHost()};
};

} // namespace jewel
