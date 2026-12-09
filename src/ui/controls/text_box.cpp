#include <jewel/ui/controls/text_box.hpp>

#include <jewel/animation/interpolation.hpp>
#include <jewel/animation/keyframes.hpp>
#include <jewel/animation/property_target.hpp>
#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/graphics/stroke_style.hpp>
#include <jewel/style/color_role.hpp>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <utility>

#include "ui/clipboard.hpp"
#include "ui/controls/control_paint.hpp"
#include "ui/controls/control_paint.hpp"



namespace jewel {

namespace {

// MD3 填充文本框度量位于 4 DIP 网格；圆角是形状 token 而非字面量，设计语言
// 因此可以重新设计文本框。
constexpr float kHorizontalPadding = 12.0f;
constexpr float kVerticalPadding = 10.0f;
constexpr float kMinHeight = 40.0f;
constexpr float kMinWidth = 120.0f;
constexpr float kCaretWidth = 2.0f;
// 滚轮一格滚动的距离（与 `ScrollViewer` 同值）。
constexpr float kNotchStep = 48.0f;
// 撤销栈上限：快照只有文本与两个下标，留 100 步足够，又不会让长文档常驻太多内存。
constexpr std::size_t kUndoLimit = 100;
// 悬停状态层强度（设计 08 §5.5 的设计参考值，不是主题 token）。
constexpr float kHoverAlpha = 0.08f;
// 填充式的底部激活指示条：静止 1 DIP、聚焦 2 DIP（MD3 的两个档位）。
constexpr float kIndicatorRest = 1.0f;
constexpr float kIndicatorFocused = 2.0f;
// 填充式的上圆角与描边式的四角圆角：MD3 的文本框用 extra-small。
constexpr float kFieldCornerRadius = 4.0f;
// 连击阈值：两次按下间隔不超过它、且落点相近，就算同一次连击。
constexpr std::chrono::milliseconds kMultiClickInterval{500};
constexpr float kMultiClickSlop = 4.0f;

const char* nameOf(TextBox::CommonState state) noexcept {
    return state == TextBox::CommonState::PointerOver ? "PointerOver" : "Normal";
}

const char* nameOf(TextBox::FocusState state) noexcept {
    return state == TextBox::FocusState::Focused ? "Focused" : "Unfocused";
}

// 从 `offset` 的首字节开始的 UTF-8 序列字节长度。
std::size_t sequenceLength(unsigned char lead) noexcept {
    if ((lead & 0x80u) == 0u) {
        return 1;
    }
    if ((lead & 0xE0u) == 0xC0u) {
        return 2;
    }
    if ((lead & 0xF0u) == 0xE0u) {
        return 3;
    }
    if ((lead & 0xF8u) == 0xF0u) {
        return 4;
    }
    return 1;
}

// 词字符：ASCII 的字母数字下划线，以及所有非 ASCII 字节（CJK 按"整段算一个词"处理）。
bool isWordByte(unsigned char value) noexcept {
    return value >= 0x80u || std::isalnum(value) != 0 || value == '_';
}

// 可以进入文本框的字节：可见字符加上（多行时的）换行。
//
// 键入与粘贴共用一条规则：Windows 对 `Ctrl+A`、退格、回车也会发 `WM_CHAR`
// （0x01/0x08/0x0D），剪贴板里也常有行尾符与制表符。写进文本就是看不见的垃圾
// 字节——退格时会像是"删了却看不出删了什么"。
//
// 制表符两种来源处理不同：键入时它属于焦点导航（焦点已经移走，字符不能再落进
// 新焦点），粘贴时它是分隔符，换成一个空格比丢掉整列内容更接近原意。
enum class InsertionSource { Typing, Paste };

std::string filterInsertion(std::string_view text, bool multiline, InsertionSource source) {
    std::string filtered;
    filtered.reserve(text.size());
    for (std::size_t index = 0; index < text.size();) {
        const auto lead = static_cast<unsigned char>(text[index]);
        const std::size_t length = (std::min)(sequenceLength(lead), text.size() - index);
        if (lead == '\n') {
            if (multiline) {
                filtered.append(text.substr(index, length));
            }
        } else if (lead == '\r') {
            // 单行粘贴常带 CRLF；CR 一律丢掉，多行时 LF 还在。
        } else if (lead == '\t') {
            if (source == InsertionSource::Paste) {
                filtered.push_back(' ');
            }
        } else if (lead >= 0x20u && lead != 0x7Fu) {
            filtered.append(text.substr(index, length));
        }
        index += length;
    }
    return filtered;
}

} // namespace

// 输入控件是唯一一类"指针按下就该拿到焦点"的控件：没有焦点就没法打字。其余控件把
// 焦点留给键盘与程序化请求（设计 05 §9.2）。
TextBox::TextBox() noexcept {
    focusOnPress(true);
}

TextBox::TextBox(std::string text) : text_(std::move(text)), caret_(text_.size()), anchor_(caret_) {
    focusOnPress(true);
}

TextBox::TextBox(Dispatcher& dispatcher) : Control(dispatcher) {
    focusOnPress(true);
}

VisualStateManager TextBox::buildStates() {
    // 与 Button 同一套写法：每组一个枚举、一组进入动作，动作只描述"这个状态该是什么样"，
    // 因此切换幂等、可任意打断（同一锚定值上的新动画自动替换旧的）。
    return VisualStateManager::builder("TextBox")
        .group(StateGroupDecl<CommonState>("CommonStates", CommonState::Normal)
                   .names([](CommonState state) { return std::string(nameOf(state)); })
                   .onEnter(CommonState::Normal, [this] { applyCommonState(CommonState::Normal); })
                   .onEnter(CommonState::PointerOver,
                            [this] { applyCommonState(CommonState::PointerOver); }))
        .group(StateGroupDecl<FocusState>("FocusStates", FocusState::Unfocused)
                   .names([](FocusState state) { return std::string(nameOf(state)); })
                   .onEnter(FocusState::Unfocused,
                            [this] { applyFocusState(FocusState::Unfocused); })
                   .onEnter(FocusState::Focused, [this] { applyFocusState(FocusState::Focused); }))
        .onChange([this] { invalidatePaint(); })
        // 状态只在输入回调里切换，就地处理即可：不绑调度器，声明式构建也不会踩到空调度器。
        .build();
}

void TextBox::applyCommonState(CommonState state) {
    const style::MotionToken token = state == CommonState::Normal
                                         ? style::MotionToken::StandardAccelerate
                                         : style::MotionToken::StandardDecelerate;
    const detail::AnimMotion motion = detail::motionOf(theme(), token);
    animate(anim::tween(hover_, state == CommonState::Normal ? 0.0f : 1.0f, motion.duration,
                        motion.easing));
}

void TextBox::applyFocusState(FocusState state) {
    const style::MotionToken token = state == FocusState::Focused
                                         ? style::MotionToken::StandardDecelerate
                                         : style::MotionToken::StandardAccelerate;
    const detail::AnimMotion motion = detail::motionOf(theme(), token);
    animate(anim::tween(focus_, state == FocusState::Focused ? 1.0f : 0.0f, motion.duration,
                        motion.easing));
}

Brush TextBox::containerFill() const {
    if (!isEnabled()) {
        // MD3 禁用容器：on-surface 的 4% 铺在下面，文字再降到 38%。
        return SolidBrush{theme().color(style::ColorRole::OnSurface).withAlpha(0.04f)};
    }
    if (variant_ == TextFieldVariant::Outlined) {
        // 描边式的容器是透明的：只画轮廓，背景交给下面的内容。
        return Brush::none();
    }
    return resolveBackground(theme().brush(style::ColorRole::SurfaceContainerHighest));
}

style::ColorRole TextBox::indicatorRole() const {
    if (!isEnabled()) {
        return style::ColorRole::OnSurface;
    }
    if (isFocused() || isPointerOver()) {
        return style::ColorRole::Primary;
    }
    // MD3：填充式的激活指示条静止时是 `OnSurfaceVariant`，描边式的静止轮廓是 `Outline`。
    return variant_ == TextFieldVariant::Filled ? style::ColorRole::OnSurfaceVariant
                                                : style::ColorRole::Outline;
}

TextBox& TextBox::text(std::string value) {
    setProperty(TextKey, std::move(value));
    return *this;
}

TextBox& TextBox::placeholder(std::string value) {
    setProperty(PlaceholderKey, std::move(value));
    return *this;
}

void TextBox::writeText(std::string value) {
    if (text_ == value) {
        return;
    }
    text_ = std::move(value);
    composition_.clear();
    // 程序化换掉整段内容等于打开一份新文档：旧历史再撤销回去只会让人困惑。
    undoStack_.clear();
    redoStack_.clear();
    lastEditTyping_ = false;
    ++textVersion_;
    caret_ = text_.size();
    anchor_ = caret_;
    invalidateMeasure();
    invalidatePaint();
    ensureCaretVisible();
    refreshImeAnchor();
}

void TextBox::writePlaceholder(std::string value) {
    if (placeholder_ == value) {
        return;
    }
    placeholder_ = std::move(value);
    invalidatePaint();
}

TextBox& TextBox::wrapping(TextWrapping value) {
    setProperty(WrappingKey, value);
    return *this;
}

TextBox& TextBox::variant(TextFieldVariant value) {
    setProperty(VariantKey, value);
    return *this;
}

void TextBox::writeVariant(TextFieldVariant value) {
    if (variant_ == value) {
        return;
    }
    variant_ = value;
    // 变体只改绘制：容器、轮廓、指示条都在 `paint()` 里按 token 现算。
    invalidatePaint();
}

TextBox& TextBox::acceptsReturn(bool value) {
    setProperty(AcceptsReturnKey, value);
    return *this;
}

void TextBox::writeWrapping(TextWrapping value) {
    if (wrapping_ == value) {
        return;
    }
    wrapping_ = value;
    dropLayout();
    invalidateMeasure();
    clampScroll();
}

void TextBox::writeAcceptsReturn(bool value) {
    if (acceptsReturn_ == value) {
        return;
    }
    acceptsReturn_ = value;
    // 是否多行决定行数上限，布局必须重建。
    dropLayout();
    invalidateMeasure();
    clampScroll();
}

std::size_t TextBox::selectionStart() const noexcept {
    return (std::min)(caret_, anchor_);
}

std::size_t TextBox::selectionLength() const noexcept {
    return (std::max)(caret_, anchor_) - (std::min)(caret_, anchor_);
}

void TextBox::selectAll() {
    breakTypingRun();
    anchor_ = 0;
    caret_ = text_.size();
    invalidatePaint();
}

void TextBox::selectWordAt(std::size_t offset) {
    breakTypingRun();
    if (text_.empty()) {
        caret_ = 0;
        anchor_ = 0;
        invalidatePaint();
        return;
    }
    const std::size_t at = (std::min)(offset, text_.size());
    // 双击落在词内就选中整个词；落在空白/标点上只选中那一簇。
    std::size_t begin = at;
    while (begin > 0 && isWordByte(static_cast<unsigned char>(text_[begin - 1]))) {
        begin = previousBoundary(begin);
    }
    std::size_t end = at;
    while (end < text_.size() && isWordByte(static_cast<unsigned char>(text_[end]))) {
        end = nextBoundary(end);
    }
    if (begin == end && end < text_.size()) {
        // 点中的不是词字符：把这一簇本身选上，双击至少有可见反馈。
        end = nextBoundary(end);
    }
    anchor_ = begin;
    caret_ = end;
    ensureCaretVisible();
    invalidatePaint();
    restartCaretBlink();
    refreshImeAnchor();
}

void TextBox::selectParagraphAt(std::size_t offset) {
    breakTypingRun();
    const std::size_t at = (std::min)(offset, text_.size());
    // 段落以换行为界：向前找上一个换行（不含当前位置），向后找下一个。
    const std::size_t newlineBefore = at == 0 ? std::string::npos : text_.rfind('\n', at - 1);
    anchor_ = newlineBefore == std::string::npos ? 0 : newlineBefore + 1;
    const std::size_t newlineAfter = text_.find('\n', at);
    caret_ = newlineAfter == std::string::npos ? text_.size() : newlineAfter;
    ensureCaretVisible();
    invalidatePaint();
    restartCaretBlink();
    refreshImeAnchor();
}

std::size_t TextBox::previousBoundary(std::size_t offset) const {
    if (offset == 0) {
        return 0;
    }
    std::size_t previous = offset - 1;
    // Walk back over continuation bytes to the lead of the cluster.
    while (previous > 0 && (static_cast<unsigned char>(text_[previous]) & 0xC0u) == 0x80u) {
        --previous;
    }
    return previous;
}

std::size_t TextBox::nextBoundary(std::size_t offset) const {
    if (offset >= text_.size()) {
        return text_.size();
    }
    return (std::min)(offset + sequenceLength(static_cast<unsigned char>(text_[offset])),
                      text_.size());
}

std::string TextBox::displayText() const {
    if (composition_.empty()) {
        return text_;
    }
    std::string display = text_;
    display.insert(caret_, composition_);
    return display;
}

void TextBox::setComposition(std::string_view text) {
    if (composition_ == text) {
        return;
    }
    // 组合串是另一次输入：提交后的文本不并进之前那串键入。
    breakTypingRun();
    composition_ = text;
    // 组合串改变的是排版内容：与文本变化共用同一个版本号，缓存因此一起失效。
    ++textVersion_;
    invalidateMeasure();
    // 排版变了不等于"要重画"：控件的绘制列表按 paintVersion 缓存，不在这里置脏
    // 就会一直重放旧内容，新字符要等到别的失效（例如光标闪烁）才出现。
    invalidatePaint();
    ensureCaretVisible();
    refreshImeAnchor();
}

const TextLayout& TextBox::layoutFor(float width, bool usePlaceholder) const {
    const style::TypeStyle& body = theme().typography(style::TypeScale::BodyLarge);
    const float dpi = dpiScale();
    LayoutCache& cache = usePlaceholder ? placeholderLayout_ : textLayout_;
    const std::uint64_t version = usePlaceholder ? 0u : textVersion_;
    if (!cache.layout.empty() && cache.width == width && cache.dpi == dpi &&
        cache.textVersion == version && cache.placeholder == usePlaceholder) {
        return cache.layout;
    }
    TextStyle style;
    style.font = resolveFont(body.font);
    style.lineHeight = body.lineHeight;
    style.letterSpacing = body.letterSpacing;
    // 折行由控件自己决定：单行时一行到底，多行时按内容宽度折行；显式换行始终保留。
    style.wrapping = wrapping_;
    style.maxLines = isMultiline() ? 0u : 1u;
    // 输入法组合串也参与排版：它显示在光标处，盒子随组合内容长高。
    const std::string composed = usePlaceholder ? std::string{} : displayText();
    const std::string_view source = usePlaceholder ? std::string_view(placeholder_)
                                                   : std::string_view(composed);
    style.foreground = usePlaceholder
                           ? resolveForeground(theme().brush(style::ColorRole::OnSurfaceVariant))
                           : resolveForeground(theme().brush(style::ColorRole::OnSurface));
    // 禁用态整段降到 38%：与 MD3 的 disabled content 一致，控件也不再报告光标。
    if (!isEnabled()) {
        style.foreground = SolidBrush{theme().color(style::ColorRole::OnSurface).withAlpha(0.38f)};
    }
    cache.layout = TextLayout::create(source, style, width, dpi);
    cache.width = width;
    cache.dpi = dpi;
    cache.textVersion = version;
    cache.placeholder = usePlaceholder;
    return cache.layout;
}

void TextBox::dropLayout() {
    textLayout_ = LayoutCache{};
    placeholderLayout_ = LayoutCache{};
}

Rect TextBox::contentBox() const {
    const Rect bounds = localBounds();
    return Rect{bounds.x + kHorizontalPadding,
                bounds.y + kVerticalPadding,
                (std::max)(bounds.width - 2.0f * kHorizontalPadding, 0.0f),
                (std::max)(bounds.height - 2.0f * kVerticalPadding, 0.0f)};
}

bool TextBox::isMultiline() const noexcept {
    return acceptsReturn_ || wrapping_ == TextWrapping::Wrap;
}

float TextBox::maxScroll() const {
    if (!isMultiline()) {
        return 0.0f;
    }
    const Rect content = contentBox();
    if (content.height <= 0.0f) {
        return 0.0f;
    }
    const TextLayout& layout = layoutFor(content.width);
    return (std::max)(layout.height() - content.height, 0.0f);
}

void TextBox::clampScroll() {
    const float clamped = std::clamp(scrollOffset_, 0.0f, maxScroll());
    if (clamped == scrollOffset_) {
        return;
    }
    scrollOffset_ = clamped;
    invalidatePaint();
}

void TextBox::scrollBy(float dy) {
    const float before = scrollOffset_;
    scrollOffset_ += dy;
    clampScroll();
    if (scrollOffset_ != before) {
        invalidatePaint();
        refreshImeAnchor();
    }
}

void TextBox::ensureCaretVisible() {
    if (!isMultiline()) {
        return;
    }
    const Rect content = contentBox();
    const TextLayout& layout = layoutFor(content.width);
    const Rect caret = layout.caretRect(caret_);
    const float top = caret.y;
    const float bottom = caret.y + caret.height;
    if (top < scrollOffset_) {
        scrollOffset_ = top;
    } else if (content.height > 0.0f && bottom > scrollOffset_ + content.height) {
        scrollOffset_ = bottom - content.height;
    }
    clampScroll();
}

Size TextBox::measure(Size availableSize) {
    const Size inner = contentConstraint(availableSize);
    const float bounded = std::isfinite(inner.width) ? inner.width : 0.0f;
    const float fieldWidth = bounded > 0.0f ? bounded : 0.0f;
    const float textWidth = (std::max)(fieldWidth - 2.0f * kHorizontalPadding, 0.0f);
    const TextLayout& layout = layoutFor(textWidth, text_.empty());
    const float width = (std::max)(fieldWidth, kMinWidth);
    const float height =
        (std::max)(layout.height() + 2.0f * kVerticalPadding, kMinHeight);
    // 单行按文本宽度增长；多行按可用宽度折行，高度随内容增长。
    if (!isMultiline() && text_.size() > 0) {
        return Size{(std::max)((std::max)(layout.width() + 2.0f * kHorizontalPadding, kMinWidth),
                              fieldWidth),
                    height};
    }
    return Size{width, height};
}

Shape TextBox::surfaceShape() const {
    const Rect bounds = localBounds();
    // 填充式只有上圆角（MD3 filled），描边式四角都圆。
    CornerRadii corners = resolveCornerRadii(CornerRadii::uniform(
        theme().cornerRadius(style::ShapeScale::ExtraSmall)));
    if (variant_ == TextFieldVariant::Filled) {
        corners.bottomLeft = 0.0f;
        corners.bottomRight = 0.0f;
    }
    return rectShape(bounds, corners, resolveCornerSmoothing(CornerSmoothing{}));
}

void TextBox::paint(PaintContext& context) {
    const Theme& theme = this->theme();
    const Shape surface = surfaceShape();
    const Rect bounds = localBounds();

    const Brush container = containerFill();
    if (!container.isNone()) {
        context.drawShape(surface, container);
    }
    // 悬停状态层：同一轮廓上再叠一层半透明填充，不建图层、不改几何。
    if (const float hover = hover_.get(); hover > 0.0f && isEnabled()) {
        context.drawShape(surface, SolidBrush{theme.color(style::ColorRole::OnSurface)
                                                  .withAlpha(kHoverAlpha * hover)});
    }

    // 轮廓与激活指示条：两者都从"静止"过渡到"聚焦"，因此用同一个进度画两层——
    // 底层的弱色始终在，聚焦色按进度叠上去，颜色就不需要在两种画刷之间插值。
    const float progress = focus_.get();
    const style::ColorRole role = indicatorRole();
    const Brush restBrush = SolidBrush{theme.color(role).withAlpha(isEnabled() ? 1.0f : 0.38f)};
    const Brush focusedBrush = SolidBrush{theme.color(style::ColorRole::Primary)};
    if (variant_ == TextFieldVariant::Filled) {
        // 底部激活指示条：静止 1 DIP、聚焦 2 DIP，宽度铺满。
        const float thickness = kIndicatorRest + (kIndicatorFocused - kIndicatorRest) * progress;
        const Rect rule{bounds.x, bounds.bottom() - thickness, bounds.width, thickness};
        context.drawShape(rectShape(rule), restBrush);
        if (progress > 0.0f && isEnabled()) {
            context.drawShape(rectShape(rule), SolidBrush{theme.color(style::ColorRole::Primary)
                                                              .withAlpha(progress)});
        }
    } else {
        // 描边式：四周轮廓，宽度与颜色同样按聚焦进度过渡。
        const float thickness = kIndicatorRest + (kIndicatorFocused - kIndicatorRest) * progress;
        BorderStyle outline;
        for (const BorderEdge edge : {BorderEdge::Top, BorderEdge::Right, BorderEdge::Bottom,
                                      BorderEdge::Left}) {
            outline.edge(edge).width = thickness;
            outline.edge(edge).brush = restBrush;
        }
        const BorderStyle border = resolveBorderStyle(outline);
        if (!border.isEmpty()) {
            context.drawBorder(surface, border);
        }
        if (progress > 0.0f && isEnabled()) {
            BorderStyle focused;
            for (const BorderEdge edge : {BorderEdge::Top, BorderEdge::Right, BorderEdge::Bottom,
                                          BorderEdge::Left}) {
                focused.edge(edge).width = thickness;
                focused.edge(edge).brush = SolidBrush{theme.color(style::ColorRole::Primary)
                                                          .withAlpha(progress)};
            }
            if (const BorderStyle overlay = resolveBorderStyle(focused); !overlay.isEmpty()) {
                context.drawBorder(surface, overlay);
            }
        }
    }

    const Rect content = contentBox();
    if (content.isEmpty()) {
        return;
    }

    const bool showPlaceholder =
        text_.empty() && composition_.empty() && !placeholder_.empty();
    const TextLayout& layout = layoutFor(content.width, showPlaceholder);
    // 多行从顶部开始并跟着滚动；单行垂直居中。
    const float originY =
        isMultiline() ? content.y - scrollOffset_
                      : content.y + (content.height - layout.height()) * 0.5f;
    const Point origin{content.x, originY};

    context.pushClip(rectShape(content));
    if (selectionLength() > 0 && !showPlaceholder) {
        const Brush selection =
            SolidBrush{theme.color(style::ColorRole::Primary).withAlpha(0.24f)};
        for (const Rect& rect : layout.selectionRect(selectionStart(),
                                                     selectionStart() + selectionLength())) {
            context.drawShape(rectShape(Rect{origin.x + rect.x,
                                             origin.y + rect.y,
                                             rect.width,
                                             rect.height}),
                              selection);
        }
    }
    context.drawText(layout, origin);
    // 输入法组合串画下划线：与正文同样排版，只是没有写进 `text_`。禁用态不接受输入，
    // 组合串本来也不会出现，这里仍判一次以免将来漏掉。
    if (!composition_.empty() && isEnabled()) {
        const Brush underline = SolidBrush{theme.color(style::ColorRole::Primary)};
        for (const Rect& rect : layout.selectionRect(caret_, caret_ + composition_.size())) {
            context.drawShape(rectShape(Rect{origin.x + rect.x,
                                             origin.y + rect.y + rect.height - 1.0f,
                                             rect.width,
                                             1.0f}),
                              underline);
        }
    }
    if (isEnabled() && isFocused() && selectionLength() == 0 && caretOpacity_.get() > 0.5f) {
        const Rect caretRect = layout.caretRect(caret_);
        context.drawShape(rectShape(Rect{origin.x + caretRect.x,
                                         origin.y + caretRect.y,
                                         kCaretWidth,
                                         caretRect.height}),
                          theme.brush(style::ColorRole::Primary));
    }
    context.popClip();
    // 多行内容超出时画一条右缘滚动指示：轨道宽度按可见比例，位置按滚动比例。
    if (isMultiline()) {
        const float overflow = maxScroll();
        if (overflow > 0.0f && layout.height() > 0.0f) {
            const float trackHeight = content.height;
            const float thumbHeight =
                (std::max)(trackHeight * (content.height / layout.height()), 8.0f);
            const float travel = trackHeight - thumbHeight;
            const float t = std::clamp(scrollOffset_ / overflow, 0.0f, 1.0f);
            const float thumbY = content.y + travel * t;
            context.drawShape(rectShape(Rect{content.right() - 3.0f, thumbY, 3.0f, thumbHeight},
                                        CornerRadii::uniform(1.5f)),
                              SolidBrush{theme.color(style::ColorRole::OnSurfaceVariant)
                                             .withAlpha(0.38f)});
        }
    }
}

void TextBox::arrange(Rect finalRect) {
    Control::arrange(finalRect);
    // 尺寸变化可能让内容不再溢出（或溢出更多）：滚动偏移必须立刻回到合法范围。
    clampScroll();
    // 控件换了位置，输入法候选窗也要跟着挪。
    refreshImeAnchor();
}

void TextBox::moveCaretTo(std::size_t offset, bool extend) {
    // 换了输入位置：后续键入不再和之前的合成一步。
    breakTypingRun();
    caret_ = (std::min)(offset, text_.size());
    if (!extend) {
        anchor_ = caret_;
    }
    ensureCaretVisible();
    invalidatePaint();
    restartCaretBlink();
    refreshImeAnchor();
}

void TextBox::moveCaret(bool forward, bool extend) {
    moveCaretTo(forward ? nextBoundary(caret_) : previousBoundary(caret_), extend);
}

void TextBox::moveCaretVertically(bool up, bool extend) {
    const TextLayout& layout = layoutFor(contentBox().width);
    if (layout.lineCount() == 0) {
        return;
    }
    const std::size_t index = lineIndexAt(caret_);
    if (up && index == 0) {
        moveCaretTo(layout.lines().front().beginByte, extend);
        return;
    }
    if (!up && index + 1 >= layout.lineCount()) {
        moveCaretTo(layout.lines().back().endByte, extend);
        return;
    }
    // 目标行与光标同列：命中探针落在目标行的垂直中线、横向保持光标的 x。
    const TextLine& line = layout.lines()[up ? index - 1 : index + 1];
    const Rect caret = layout.caretRect(caret_);
    const TextHitResult hit =
        layout.hitTest(Point{caret.x, line.bounds.y + line.bounds.height * 0.5f});
    const std::size_t offset = hit.trailing ? nextBoundary(hit.byteOffset) : hit.byteOffset;
    moveCaretTo(std::clamp(offset, line.beginByte, line.endByte), extend);
}

void TextBox::moveCaretLineEdge(bool toEnd, bool extend) {
    const TextLayout& layout = layoutFor(contentBox().width);
    if (layout.lineCount() == 0) {
        moveCaretTo(toEnd ? text_.size() : 0, extend);
        return;
    }
    const TextLine& line = layout.lines()[lineIndexAt(caret_)];
    moveCaretTo(toEnd ? line.endByte : line.beginByte, extend);
}

std::size_t TextBox::lineIndexAt(std::size_t offset) const {
    const TextLayout& layout = layoutFor(contentBox().width);
    const std::span<const TextLine> lines = layout.lines();
    if (lines.empty()) {
        return 0;
    }
    // 软换行处（上一行的行尾 == 下一行的行首）算在下一行：光标在那里也画在下一行。
    std::size_t index = 0;
    for (std::size_t candidate = 1; candidate < lines.size(); ++candidate) {
        if (lines[candidate].beginByte > offset) {
            break;
        }
        index = candidate;
    }
    return index;
}

void TextBox::moveCaretWord(bool forward, bool extend) {
    moveCaretTo(forward ? nextWord(caret_) : previousWord(caret_), extend);
}

std::size_t TextBox::previousWord(std::size_t offset) const {
    std::size_t index = (std::min)(offset, text_.size());
    // 先退过空白，再退过一个词。
    while (index > 0 && !isWordByte(static_cast<unsigned char>(text_[index - 1]))) {
        index = previousBoundary(index);
    }
    while (index > 0 && isWordByte(static_cast<unsigned char>(text_[index - 1]))) {
        index = previousBoundary(index);
    }
    return index;
}

std::size_t TextBox::nextWord(std::size_t offset) const {
    std::size_t index = (std::min)(offset, text_.size());
    while (index < text_.size() &&
           !isWordByte(static_cast<unsigned char>(text_[index]))) {
        index = nextBoundary(index);
    }
    while (index < text_.size() &&
           isWordByte(static_cast<unsigned char>(text_[index]))) {
        index = nextBoundary(index);
    }
    // 再吃掉词尾的空白：Ctrl+右 落在下一个词的开头（与多数编辑器一致）。
    while (index < text_.size() &&
           !isWordByte(static_cast<unsigned char>(text_[index]))) {
        index = nextBoundary(index);
    }
    return index;
}

void TextBox::stopCaretBlink() {
    if (!caretBlink_.isValid()) {
        return;
    }
    caretBlink_.stop();
    caretBlink_ = anim::AnimationHandle{};
}

void TextBox::restartCaretBlink() {
    // 每次移动光标都重新计时：先停掉上一轮，循环动画永远不会自己结束。
    stopCaretBlink();
    caretOpacity_.set(1.0f);
    // 减弱动效（`motionScale() == 0`）时光标常亮：它是定位信息，不是装饰。
    if (!isFocused() || theme().motionScale() <= 0.0f) {
        return;
    }
    // Step 插值让光标硬切换：前半周期显示、后半周期隐藏，循环播放。
    const anim::Duration half = std::chrono::duration_cast<anim::Duration>(caretBlinkHalf);
    std::vector<anim::Keyframe<float>> frames{{anim::Duration{}, 1.0f}, {half, 0.0f},
                                              {half * 2, 1.0f}};
    caretBlink_ = animate(anim::forever(anim::bind(
        anim::Keyframes<float, anim::Step<float>>{std::move(frames)}, caretOpacity_.target())));
}

std::size_t TextBox::eraseSelection() {
    const std::size_t start = selectionStart();
    const std::size_t length = selectionLength();
    if (length == 0) {
        return caret_;
    }
    text_.erase(start, length);
    ++textVersion_;
    caret_ = start;
    anchor_ = start;
    invalidateMeasure();
    invalidatePaint();
    ensureCaretVisible();
    restartCaretBlink();
    notifyPropertyChanged(TextKey);
    return start;
}

bool TextBox::copySelection() {
    if (selectionLength() == 0) {
        return false;
    }
    return detail::setClipboardText(
        std::string_view(text_).substr(selectionStart(), selectionLength()));
}

void TextBox::cutSelection() {
    // 先复制：写剪贴板失败时不能把文本删掉，否则内容就丢了。
    if (!copySelection()) {
        return;
    }
    recordEdit(false);
    eraseSelection();
    restartCaretBlink();
}

void TextBox::paste() {
    std::string text = detail::clipboardText();
    if (text.empty()) {
        return;
    }
    // 粘贴与键入走同一条过滤：单行框里不会凭空出现换行，制表符换成空格。
    std::string filtered = filterInsertion(text, isMultiline(), InsertionSource::Paste);
    if (filtered.empty()) {
        return;
    }
    // 粘贴是独立的一步：既不并进前面那串键入，也不被后面的键入吞掉。
    insertAtCaret(filtered, false);
}

void TextBox::recordEdit(bool typing) {
    // 连续键入合并成一步：撤销一次删掉刚敲的整段，而不是一个字符一个字符往回退。
    if (typing && lastEditTyping_ && !undoStack_.empty()) {
        return;
    }
    undoStack_.push_back(EditSnapshot{text_, caret_, anchor_});
    if (undoStack_.size() > kUndoLimit) {
        undoStack_.erase(undoStack_.begin());
    }
    redoStack_.clear();
    lastEditTyping_ = typing;
}

void TextBox::applySnapshot(std::string text, std::size_t caret, std::size_t anchor) {
    composition_.clear();
    text_ = std::move(text);
    caret_ = (std::min)(caret, text_.size());
    anchor_ = (std::min)(anchor, text_.size());
    ++textVersion_;
    invalidateMeasure();
    invalidatePaint();
    ensureCaretVisible();
    restartCaretBlink();
    refreshImeAnchor();
    // 撤销也是一次文本变化：双向绑定与外部观察者都要看到新内容。
    notifyPropertyChanged(TextKey);
}

void TextBox::undo() {
    if (undoStack_.empty()) {
        return;
    }
    EditSnapshot previous = std::move(undoStack_.back());
    undoStack_.pop_back();
    redoStack_.push_back(EditSnapshot{text_, caret_, anchor_});
    lastEditTyping_ = false;
    applySnapshot(std::move(previous.text), previous.caret, previous.anchor);
}

void TextBox::redo() {
    if (redoStack_.empty()) {
        return;
    }
    EditSnapshot next = std::move(redoStack_.back());
    redoStack_.pop_back();
    undoStack_.push_back(EditSnapshot{text_, caret_, anchor_});
    lastEditTyping_ = false;
    applySnapshot(std::move(next.text), next.caret, next.anchor);
}

void TextBox::refreshImeAnchor() {
    // 没有焦点就没有光标：锚点由 `onFocusChanged()` 在失焦时清掉。这里不能顺手清，
    // 否则多框布局里另一个没焦点的框重排一次就把正在输入的那个框的锚点抹了。
    if (!isFocused()) {
        return;
    }
    const Rect content = contentBox();
    if (content.isEmpty()) {
        reportImeCaret(Rect{});
        return;
    }
    // 与 `paint()` 用同一份排版与同样的起点：候选窗必须贴着真正画出来的光标。
    const TextLayout& layout =
        layoutFor(content.width, text_.empty() && composition_.empty());
    const float originY = isMultiline() ? content.y - scrollOffset_
                                        : content.y + (content.height - layout.height()) * 0.5f;
    const Rect caret = layout.caretRect(caret_);
    reportImeCaret(Rect{content.x + caret.x, originY + caret.y, kCaretWidth,
                        (std::max)(caret.height, 1.0f)});
}

void TextBox::insertAtCaret(std::string_view utf8, bool typing) {
    recordEdit(typing);
    const std::size_t start = eraseSelection();
    text_.insert(start, utf8);
    ++textVersion_;
    caret_ = start + utf8.size();
    anchor_ = caret_;
    invalidateMeasure();
    invalidatePaint();
    ensureCaretVisible();
    restartCaretBlink();
    refreshImeAnchor();
    // 键入同样要通知属性：双向绑定靠它把新文本写回状态。
    notifyPropertyChanged(TextKey);
}

void TextBox::onPointerEvent(PointerEventArgs& args) {
    if (!isEnabled()) {
        return;
    }
    // 悬停与焦点各自成组：这里只把"指针在不在"翻译成组内状态，绘制那边只认状态。
    if (args.phase == RoutingPhase::Target && args.action == PointerAction::Enter) {
        states_.goToState(CommonState::PointerOver);
        return;
    }
    if (args.action == PointerAction::Leave) {
        states_.goToState(CommonState::Normal);
        return;
    }
    // 组合期间不接受指针改光标：输入法还握着那段文本。
    if (!composition_.empty()) {
        return;
    }
    if (args.action == PointerAction::Wheel && args.phase == RoutingPhase::Target) {
        if (!isMultiline()) {
            return;
        }
        scrollBy(-args.wheelDelta * kNotchStep);
        args.handled = true;
        return;
    }
    if (args.button != PointerButton::Left && args.action != PointerAction::Move) {
        return;
    }
    const Rect content = contentBox();
    const TextLayout& layout = layoutFor(content.width, text_.empty());
    // 布局空间的原点：多行跟着滚动，单行垂直居中。
    const float originY = isMultiline() ? content.y - scrollOffset_
                                        : content.y + (content.height - layout.height()) * 0.5f;
    const Point local{args.position.x - content.x, args.position.y - originY};
    if (args.action == PointerAction::Move) {
        // Move 事件不带按键状态：拖动期间按左键移动处理。
        if (!dragging_) {
            return;
        }
        const TextHitResult hit = layout.hitTest(local);
        moveCaretTo(hit.trailing ? nextBoundary(hit.byteOffset) : hit.byteOffset, true);
        args.handled = true;
        return;
    }
    if (args.action == PointerAction::Down && args.phase == RoutingPhase::Target) {
        const TextHitResult hit = layout.hitTest(local);
        // Hit testing maps to a cluster start; a click in the right half of the
        // cluster puts the caret after it.
        const std::size_t offset = hit.trailing ? nextBoundary(hit.byteOffset) : hit.byteOffset;
        // 连击：同一位置、间隔在阈值内。多击的语义由选中范围表达。
        const auto now = std::chrono::steady_clock::now();
        const Point window = args.windowPosition;
        const bool sameSpot = std::abs(window.x - lastClickPosition_.x) <= kMultiClickSlop &&
                              std::abs(window.y - lastClickPosition_.y) <= kMultiClickSlop;
        const bool chained =
            clickCount_ > 0 && sameSpot && now - lastClickTime_ <= kMultiClickInterval;
        clickCount_ = chained ? clickCount_ + 1 : 1;
        lastClickTime_ = now;
        lastClickPosition_ = window;

        if (clickCount_ >= 3) {
            selectParagraphAt(offset);
            dragging_ = false;
        } else if (clickCount_ == 2) {
            selectWordAt(offset);
            dragging_ = false;
        } else {
            moveCaretTo(offset, hasModifier(args.modifiers, Modifier::Shift));
            dragging_ = true;
        }
        args.handled = true;
        return;
    }
    if (args.action == PointerAction::Up) {
        dragging_ = false;
        args.handled = true;
    }
}

void TextBox::onKeyEvent(KeyEventArgs& args) {
    if (!isEnabled() || args.phase != RoutingPhase::Target || args.action != KeyAction::Down) {
        return;
    }
    // 组合期间的按键属于输入法：退格在删拼音、回车在提交候选，控件不能同时动文本。
    if (!composition_.empty()) {
        return;
    }
    const bool shift = hasModifier(args.modifiers, Modifier::Shift);
    const bool control = hasModifier(args.modifiers, Modifier::Control);
    switch (args.code) {
    case KeyCode::Left:
        if (control) {
            moveCaretWord(false, shift);
        } else {
            moveCaret(false, shift);
        }
        break;
    case KeyCode::Right:
        if (control) {
            moveCaretWord(true, shift);
        } else {
            moveCaret(true, shift);
        }
        break;
    case KeyCode::Up:
        moveCaretVertically(true, shift);
        break;
    case KeyCode::Down:
        moveCaretVertically(false, shift);
        break;
    case KeyCode::Home:
        // Ctrl+Home 到文本开头；多行时 Home 回到当前视觉行的行首。
        if (control) {
            moveCaretTo(0, shift);
        } else if (isMultiline()) {
            moveCaretLineEdge(false, shift);
        } else {
            moveCaretTo(0, shift);
        }
        break;
    case KeyCode::End:
        if (control) {
            moveCaretTo(text_.size(), shift);
        } else if (isMultiline()) {
            moveCaretLineEdge(true, shift);
        } else {
            moveCaretTo(text_.size(), shift);
        }
        break;
    case KeyCode::PageUp:
        scrollBy(-contentBox().height);
        moveCaretVertically(true, shift);
        break;
    case KeyCode::PageDown:
        scrollBy(contentBox().height);
        moveCaretVertically(false, shift);
        break;
    case KeyCode::Enter:
    case KeyCode::NumpadEnter:
        if (!acceptsReturn_) {
            return;
        }
        insertAtCaret("\n");
        break;
    case KeyCode::Backspace: {
        const bool hadSelection = selectionLength() > 0;
        if (!hadSelection && caret_ == 0) {
            // 光标已经在开头：没有可删的，也不该占一步撤销。
            break;
        }
        recordEdit(false);
        const std::size_t start = eraseSelection();
        if (!hadSelection) {
            const std::size_t previous = previousBoundary(start);
            text_.erase(previous, start - previous);
            ++textVersion_;
            caret_ = previous;
            anchor_ = previous;
            invalidateMeasure();
            invalidatePaint();
            ensureCaretVisible();
            restartCaretBlink();
            refreshImeAnchor();
            notifyPropertyChanged(TextKey);
        }
        break;
    }
    case KeyCode::Delete: {
        // Shift+Delete 是"剪切"的老约定，优先于向后删除。
        if (shift) {
            cutSelection();
            break;
        }
        const bool hadSelection = selectionLength() > 0;
        if (!hadSelection && caret_ >= text_.size()) {
            break;
        }
        recordEdit(false);
        const std::size_t start = eraseSelection();
        if (!hadSelection) {
            text_.erase(start, nextBoundary(start) - start);
            ++textVersion_;
            invalidateMeasure();
            invalidatePaint();
            ensureCaretVisible();
            restartCaretBlink();
            refreshImeAnchor();
            notifyPropertyChanged(TextKey);
        }
        break;
    }
    case KeyCode::Z:
        if (!control) {
            return;
        }
        // Ctrl+Shift+Z 与 Ctrl+Y 一样是重做：两种习惯都有人用。
        if (shift) {
            redo();
        } else {
            undo();
        }
        break;
    case KeyCode::Y:
        if (!control) {
            return;
        }
        redo();
        break;
    case KeyCode::Insert:
        // Shift+Insert 粘贴、Ctrl+Insert 复制：与 Windows 编辑控件一致的老习惯。
        if (control) {
            copySelection();
        } else if (shift) {
            paste();
        } else {
            return;
        }
        break;
    case KeyCode::A:
        if (!control) {
            return;
        }
        selectAll();
        break;
    case KeyCode::C:
        if (!control) {
            return;
        }
        copySelection();
        break;
    case KeyCode::X:
        if (!control) {
            return;
        }
        cutSelection();
        break;
    case KeyCode::V:
        if (!control) {
            return;
        }
        paste();
        break;
    default:
        return;
    }
    args.handled = true;
}

void TextBox::onTextInput(TextInputEventArgs& args) {
    if (!isEnabled() || args.phase != RoutingPhase::Target) {
        return;
    }
    if (args.composition) {
        // 输入法组合串：只做就地显示，等提交时再写入文本。
        setComposition(args.text);
        args.handled = true;
        return;
    }
    // 只接受可见字符：Ctrl+A、退格、回车这些按键在 Windows 上也会产生一个 WM_CHAR
    // （0x01/0x08/0x0D）。写进文本就是看不见的垃圾字节——退格时会像是"删了却看不出
    // 删了什么"。
    const std::string filtered = filterInsertion(args.text, isMultiline(), InsertionSource::Typing);
    if (filtered.empty()) {
        args.handled = true;
        return;
    }
    composition_.clear();
    insertAtCaret(filtered);
    args.handled = true;
}

void TextBox::onFocusChanged(FocusEventArgs& args) {
    Control::onFocusChanged(args);
    // 焦点是一组状态：绘制那边只认状态，不直接问 `isFocused()`。
    states_.goToState(isFocused() ? FocusState::Focused : FocusState::Unfocused);
    // 聚焦或失焦都结束当前这串输入：回来继续打字应该另起一步。
    breakTypingRun();
    // 聚焦：从可见开始闪烁；失焦：停掉闪烁并停在隐藏。
    if (isFocused()) {
        restartCaretBlink();
        // 光标从此存在：把它的位置交给输入法。
        refreshImeAnchor();
    } else {        // 失焦必须停掉循环动画：留着它窗口会一直按 16 ms 泵帧。
        stopCaretBlink();
        caretOpacity_.set(0.0f);
        // 失焦也丢掉组合串：输入法不再送结束消息时它不该留在画面上。
        if (!composition_.empty()) {
            composition_.clear();
            ++textVersion_;
            invalidateMeasure();
            invalidatePaint();
        }
        // 光标没有了，候选窗锚点一并清空。
        reportImeCaret(Rect{});
    }
    invalidatePaint();
}

void TextBox::collectProperties(std::vector<PropertyEntry>& properties) const {
    Control::collectProperties(properties);
    addProperty(properties, TextKey, text_);
    addProperty(properties, PlaceholderKey, placeholder_);
    addProperty(properties, VariantKey, variant_);
}

} // namespace jewel
