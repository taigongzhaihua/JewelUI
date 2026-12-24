#include <jewel/ui/controls/text_box.hpp>

#include <jewel/animation/interpolation.hpp>
#include <jewel/animation/keyframes.hpp>
#include <jewel/animation/property_target.hpp>
#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/graphics/stroke_style.hpp>
#include <jewel/style/color_role.hpp>
#include <jewel/style/control_visual.hpp>
#include <jewel/ui/control_paint.hpp>
#include <platform/api/display.hpp>
#include <platform/api/system.hpp>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <string_view>
#include <utility>

#include "ui/clipboard.hpp"
#include "ui/property_snapshot.hpp"

namespace jewel {

namespace {

// 滚轮一格滚动的距离（与 `ScrollViewer` 同值）。
constexpr float kNotchStep = 48.0f;
// 撤销栈上限：快照只有文本与两个下标，留 100 步足够，又不会让长文档常驻太多内存。
constexpr std::size_t kUndoLimit = 100;
// 连击阈值：两次按下间隔不超过它、且落点相近，就算同一次连击。
constexpr std::chrono::milliseconds kMultiClickInterval{500};
constexpr float kMultiClickSlop = 4.0f;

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
    // 文本可选择/可编辑：指针形状跟随悬停控件，I 型是这里唯一合理的形状。
    cursor(CursorShape::IBeam);
}

TextBox::TextBox(std::string text) : text_(std::move(text)), caret_(text_.size()), anchor_(caret_) {
    focusOnPress(true);
    cursor(CursorShape::IBeam);
}

TextBox::TextBox(Dispatcher& dispatcher) : Control(dispatcher) {
    focusOnPress(true);
    cursor(CursorShape::IBeam);
}

Ref<Widget> TextBox::contextMenuForOpening() {
    // 用户用 `contextMenu(...)` 声明了自己的菜单：原样用（它随元素快照一起走）。
    if (const Ref<Widget> custom = contextMenu(); custom != nullptr) {
        return custom;
    }
    if (!isEnabled()) {
        // 禁用的输入框不提供菜单：窗口继续沿父链问。
        return {};
    }
    if (defaultMenu_ == nullptr) {
        // 第一次要打开时才建：输入框是廉价对象，没有菜单就不该为它分配一棵控件树。
        defaultMenu_ = isAttached() ? Ref<Menu>(new Menu(dispatcher())) : Ref<Menu>(new Menu());
    }
    buildDefaultContextMenu();
    return defaultMenu_;
}

Command TextBox::menuCommand(std::function<void(TextBox&)> operation) {
    const WeakRef<Widget> guard = weakSelf();
    return Command([guard, operation = std::move(operation)] {
        // 菜单可能比输入框活得久（浮层持有菜单的引用）：输入框已经不在时命令什么都不做。
        if (const Ref<Widget> alive = guard.lock(); alive != nullptr) {
            if (auto* box = dynamic_cast<TextBox*>(alive.get()); box != nullptr) {
                operation(*box);
            }
        }
    });
}

void TextBox::buildDefaultContextMenu() {
    if (defaultMenu_ == nullptr) {
        return;
    }
    const bool editable = isEnabled();
    const bool hasSelection = selectionLength() > 0;
    const bool hasText = !text_.empty();
    const bool allSelected =
        hasText && selectionStart() == 0 && selectionLength() == text_.size();
    // 粘贴看的是剪贴板里此刻有没有文字：没有就不给点（点了也是白点）。
    const bool canPaste = editable && !detail::clipboardText().empty();
    const auto addItem = [this](std::vector<Ref<MenuItem>>& items, std::string label,
                                std::string shortcut, bool enabled, SvgDocument icon,
                                std::function<void(TextBox&)> operation) {
        Ref<MenuItem> item = isAttached() ? Ref<MenuItem>(new MenuItem(dispatcher()))
                                          : Ref<MenuItem>(new MenuItem());
        item->label(std::move(label));
        if (!shortcut.empty()) {
            item->shortcut(std::move(shortcut));
        }
        item->enabled(enabled);
        item->icon(std::move(icon));
        item->command(menuCommand(std::move(operation)));
        items.push_back(std::move(item));
    };
    const auto addGap = [this](std::vector<Ref<MenuItem>>& items) {
        Ref<MenuItem> item = isAttached() ? Ref<MenuItem>(new MenuItem(dispatcher()))
                                          : Ref<MenuItem>(new MenuItem());
        item->kind(MenuItemKind::Gap);
        items.push_back(std::move(item));
    };
    std::vector<Ref<MenuItem>> items;
    items.reserve(8);
    addItem(items, "撤销", "Ctrl+Z", editable && !undoStack_.empty(),
            style::standardIcon<style::StandardIcon::Undo>(),
            [](TextBox& box) { box.undo(); });
    addItem(items, "重做", "Ctrl+Y", editable && !redoStack_.empty(),
            style::standardIcon<style::StandardIcon::Redo>(),
            [](TextBox& box) { box.redo(); });
    addGap(items);
    addItem(items, "剪切", "Ctrl+X", editable && hasSelection,
            style::standardIcon<style::StandardIcon::Cut>(),
            [](TextBox& box) { box.cutSelection(); });
    addItem(items, "复制", "Ctrl+C", editable && hasSelection,
            style::standardIcon<style::StandardIcon::Copy>(),
            [](TextBox& box) { (void)box.copySelection(); });
    addItem(items, "粘贴", "Ctrl+V", canPaste,
            style::standardIcon<style::StandardIcon::Paste>(),
            [](TextBox& box) { box.paste(); });
    addGap(items);
    addItem(items, "全选", "Ctrl+A", editable && hasText && !allSelected,
            style::standardIcon<style::StandardIcon::SelectAll>(),
            [](TextBox& box) { box.selectAll(); });
    defaultMenu_->items(std::move(items));
}

void TextBox::setCommonState(CommonState value) {
    if (commonState_ != value) {
        commonState_ = value;
        invalidatePaint();
        visual_->stateChanged(view());
    }
}

style::TextBoxView TextBox::view() const {
    const CommonState common = commonState_;
    const std::size_t selection = selectionLength();
    return style::TextBoxView{
        .theme = theme(),
        .bounds = localBounds(),
        .dpiScale = dpiScale(),
        // 样式名原样交给包：框架不认识 "filled" 这些名字，也就不该替包解释。
        .variant = variant_,
        .enabled = isEnabled(),
        .hovered = common == CommonState::PointerOver,
        .focused = isFocused(),
        .multiline = isMultiline(),
        .hasText = !text_.empty(),
        .placeholderVisible = text_.empty() && composition_.empty() && !placeholder_.empty(),
        .compositionVisible = !composition_.empty(),
        .showCaret = isEnabled() && isFocused() && selection == 0 &&
                     (!caretOpacity_ || caretOpacity_->get() > 0.5f),
        .caret = caret_,
        .selectionStart = selectionStart(),
        .selectionLength = selection,
        .compositionLength = composition_.size(),
        .scrollOffset = scrollOffset_,
        .horizontalScrollOffset = horizontalScrollOffset_,
        // 光标宽度跟随系统（SM_CXBORDER 折算成 DIP）——它是用户的可访问性偏好，
        // 不是包的装饰选择。
        .caretWidth = caretWidth(),
        .layout = [this](float width, bool placeholder) -> const TextLayout& {
            return layoutFor(width, placeholder);
        },
    };
}

TextBox& TextBox::text(std::string value) {
    setProperty(TextProperty, std::move(value));
    return *this;
}

TextBox& TextBox::placeholder(std::string value) {
    setProperty(PlaceholderProperty, std::move(value));
    return *this;
}

TextBox& TextBox::inputFilter(InputFilter filter) {
    inputFilter_ = std::move(filter);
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
    detail::invalidateMeasureAndPaint(*this);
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
    setProperty(WrappingProperty, value);
    return *this;
}

TextBox& TextBox::variant(std::string value) {
    setProperty(VariantProperty, std::move(value));
    return *this;
}

void TextBox::writeVariant(std::string value) {
    if (variant_ == value) {
        return;
    }
    variant_ = std::move(value);
    // 样式名只改绘制：容器、轮廓、指示条都在外观实现里按 token 现算。
    invalidatePaint();
}

TextBox& TextBox::acceptsReturn(bool value) {
    setProperty(AcceptsReturnProperty, value);
    return *this;
}

void TextBox::writeWrapping(TextWrapping value) {
    if (wrapping_ == value) {
        return;
    }
    wrapping_ = value;
    dropLayout();
    detail::invalidateMeasureAndPaint(*this);
    ensureCaretVisible();
    refreshImeAnchor();
}

void TextBox::writeAcceptsReturn(bool value) {
    if (acceptsReturn_ == value) {
        return;
    }
    acceptsReturn_ = value;
    // 是否多行决定行数上限，布局必须重建。
    dropLayout();
    detail::invalidateMeasureAndPaint(*this);
    ensureCaretVisible();
    refreshImeAnchor();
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
    ensureCaretVisible();
    invalidatePaint();
    refreshImeAnchor();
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
    const float dpi = dpiScale();
    LayoutCache& cache = usePlaceholder ? placeholderLayout_ : textLayout_;
    const std::uint64_t version = usePlaceholder ? 0u : textVersion_;
    if (!cache.layout.empty() && cache.width == width && cache.dpi == dpi &&
        cache.textVersion == version && cache.placeholder == usePlaceholder) {
        return cache.layout;
    }
    // 字体、行高与文字色归外观实现；折行与行数上限归控件（它们是属性）。
    TextStyle style = visual_->textStyle(view(), usePlaceholder);
    style.wrapping = wrapping_;
    style.maxLines = isMultiline() ? 0u : 1u;
    // 输入法组合串也参与排版：它显示在光标处，盒子随组合内容长高。
    const std::string composed = usePlaceholder ? std::string{} : displayText();
    const std::string_view source = usePlaceholder ? std::string_view(placeholder_)
                                                   : std::string_view(composed);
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

Rect TextBox::contentBox() const { return visual_->contentBox(view()); }

bool TextBox::isMultiline() const noexcept {
    return acceptsReturn_ || wrapping_ == TextWrapping::Wrap;
}

float TextBox::caretWidth() const {
    return platform::pixelsToDip(platform::caretPreferences().widthPixels, dpiScale());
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

float TextBox::maxHorizontalScroll() const {
    if (wrapping_ != TextWrapping::NoWrap) {
        return 0.0f;
    }
    const Rect content = contentBox();
    if (content.width <= 0.0f) {
        return 0.0f;
    }
    const TextLayout& layout = layoutFor(content.width);
    float widest = 0.0f;
    for (const TextLine& line : layout.lines()) {
        widest = (std::max)(widest, line.width);
    }
    if (!(widest > 0.0f)) {
        return 0.0f;
    }
    return (std::max)(widest + caretWidth() - content.width, 0.0f);
}

void TextBox::clampScroll() {
    const float clamped = std::clamp(scrollOffset_, 0.0f, maxScroll());
    if (clamped == scrollOffset_) {
        return;
    }
    scrollOffset_ = clamped;
    invalidatePaint();
}

void TextBox::clampHorizontalScroll() {
    const float clamped = std::clamp(horizontalScrollOffset_, 0.0f, maxHorizontalScroll());
    if (clamped == horizontalScrollOffset_) {
        return;
    }
    horizontalScrollOffset_ = clamped;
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

void TextBox::scrollHorizontallyBy(float dx) {
    const float before = horizontalScrollOffset_;
    horizontalScrollOffset_ =
        std::clamp(horizontalScrollOffset_ + dx, 0.0f, maxHorizontalScroll());
    if (horizontalScrollOffset_ != before) {
        invalidatePaint();
        refreshImeAnchor();
    }
}

void TextBox::ensureCaretVisible() {
    // 首次排列前没有可滚动的视口，arrange 会用实际宽度定位光标。
    if (localBounds().isEmpty()) {
        return;
    }
    const Rect content = contentBox();
    const TextLayout& layout = layoutFor(content.width);
    const Rect caret = layout.caretRect(caret_);
    if (isMultiline()) {
        const float top = caret.y;
        const float bottom = caret.y + caret.height;
        if (top < scrollOffset_) {
            scrollOffset_ = top;
        } else if (content.height > 0.0f && bottom > scrollOffset_ + content.height) {
            scrollOffset_ = bottom - content.height;
        }
    }
    if (wrapping_ == TextWrapping::NoWrap && content.width > 0.0f) {
        const float left = caret.x;
        const float right = caret.x + caretWidth();
        float next = horizontalScrollOffset_;
        if (left < next) {
            next = left;
        } else if (right > next + content.width) {
            next = right - content.width;
        }
        next = std::clamp(next, 0.0f, maxHorizontalScroll());
        if (next != horizontalScrollOffset_) {
            horizontalScrollOffset_ = next;
            invalidatePaint();
        }
    }
    clampScroll();
    clampHorizontalScroll();
}

Size TextBox::measure(Size availableSize) {
    return visual_->measure(view(), contentConstraint(availableSize));
}

void TextBox::paint(PaintContext& context) { visual_->paint(context, view()); }

void TextBox::arrange(Rect finalRect) {
    Control::arrange(finalRect);
    // 尺寸变化可能让内容不再溢出（或溢出更多）：滚动偏移必须立刻回到合法范围并跟住光标。
    ensureCaretVisible();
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
    if (caretOpacity_) {
        caretOpacity_->set(1.0f);
    }
    // 减弱动效（`motionScale() == 0`）时光标常亮：它是定位信息，不是装饰。
    if (!isFocused() || theme().motionScale() <= 0.0f) {
        return;
    }
    // 闪烁节奏跟随系统设置（控制面板 → 键盘 → 光标闪烁频率）；用户把速率调成"无"时
    // 系统给 0，光标常亮。
    const platform::CaretPreferences caret = platform::caretPreferences();
    if (caret.blinkInterval.count() <= 0) {
        return;
    }
    if (!caretOpacity_) {
        caretOpacity_.emplace(animatedValue(1.0f));
    }
    // Step 插值让光标硬切换：前半周期显示、后半周期隐藏，循环播放。
    const anim::Duration half = std::chrono::duration_cast<anim::Duration>(caret.blinkInterval);
    std::vector<anim::Keyframe<float>> frames{{anim::Duration{}, 1.0f}, {half, 0.0f},
                                              {half * 2, 1.0f}};
    caretBlink_ = animate(anim::forever(anim::bind(
        anim::Keyframes<float, anim::Step<float>>{std::move(frames)}, caretOpacity_->target())));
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
    detail::invalidateMeasureAndPaint(*this);
    ensureCaretVisible();
    restartCaretBlink();
    notifyPropertyChanged(TextProperty);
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
    if (filtered.empty() || !allowsInsertion(filtered)) {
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
    detail::invalidateMeasureAndPaint(*this);
    ensureCaretVisible();
    restartCaretBlink();
    refreshImeAnchor();
    // 撤销也是一次文本变化：双向绑定与外部观察者都要看到新内容。
    notifyPropertyChanged(TextProperty);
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
    // 候选窗只需要位置与行高，光标的线宽归外观实现，这里因此给一个名义宽度。
    const TextLayout& layout =
        layoutFor(content.width, text_.empty() && composition_.empty());
    const float originX = content.x - horizontalScrollOffset_;
    const float originY = isMultiline() ? content.y - scrollOffset_
                                        : content.y + (content.height - layout.height()) * 0.5f;
    const Rect caret = layout.caretRect(caret_);
    reportImeCaret(Rect{originX + caret.x, originY + caret.y, 1.0f,
                        (std::max)(caret.height, 1.0f)});
}

bool TextBox::allowsInsertion(std::string_view inserted) const {
    if (!inputFilter_) {
        return true;
    }
    const std::size_t start = selectionStart();
    const std::size_t length = selectionLength();
    std::string candidate = text_;
    candidate.replace(start, length, inserted);
    return inputFilter_(candidate);
}

void TextBox::insertAtCaret(std::string_view utf8, bool typing) {
    recordEdit(typing);
    const std::size_t start = eraseSelection();
    text_.insert(start, utf8);
    ++textVersion_;
    caret_ = start + utf8.size();
    anchor_ = caret_;
    detail::invalidateMeasureAndPaint(*this);
    ensureCaretVisible();
    restartCaretBlink();
    refreshImeAnchor();
    // 键入同样要通知属性：双向绑定靠它把新文本写回状态。
    notifyPropertyChanged(TextProperty);
}

void TextBox::onPointerEvent(PointerEventArgs& args) {
    if (!isEnabled()) {
        return;
    }
    // 悬停与焦点各自成组：这里只把"指针在不在"翻译成组内状态，绘制那边只认状态。
    if (args.phase == RoutingPhase::Target && args.action == PointerAction::Enter) {
        setCommonState(CommonState::PointerOver);
        return;
    }
    if (args.action == PointerAction::Leave) {
        setCommonState(CommonState::Normal);
        return;
    }
    if (args.action == PointerAction::Cancel) {
        // 按下被取消了（捕获被收走、Esc、窗口失活）：拖动选区到此为止，抬起不会再来。
        dragging_ = false;
        setCommonState(isPointerOver() ? CommonState::PointerOver : CommonState::Normal);
        args.handled = true;
        return;
    }
    // 组合期间不接受指针改光标：输入法还握着那段文本。
    if (!composition_.empty()) {
        return;
    }
    if (args.action == PointerAction::Wheel && args.phase == RoutingPhase::Target) {
        const bool shift = hasModifier(args.modifiers, Modifier::Shift);
        if (wrapping_ == TextWrapping::NoWrap && (shift || !isMultiline())) {
            const float before = horizontalScrollOffset_;
            scrollHorizontallyBy(-args.wheelDelta * kNotchStep);
            args.handled = horizontalScrollOffset_ != before;
            return;
        }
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
    // 布局空间的原点：多行跟着纵向滚动，不折行跟着横向偏移；单行垂直居中。
    const float originX = content.x - horizontalScrollOffset_;
    const float originY = isMultiline() ? content.y - scrollOffset_
                                        : content.y + (content.height - layout.height()) * 0.5f;
    const Point local{args.position.x - originX, args.position.y - originY};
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
        if (allowsInsertion("\n")) {
            insertAtCaret("\n");
        }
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
            detail::invalidateMeasureAndPaint(*this);
            ensureCaretVisible();
            restartCaretBlink();
            refreshImeAnchor();
            notifyPropertyChanged(TextProperty);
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
            detail::invalidateMeasureAndPaint(*this);
            ensureCaretVisible();
            restartCaretBlink();
            refreshImeAnchor();
            notifyPropertyChanged(TextProperty);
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
    if (filtered.empty() || !allowsInsertion(filtered)) {
        if (!composition_.empty()) {
            setComposition({});
        }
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
    const auto next = isFocused() ? FocusState::Focused : FocusState::Unfocused;
    if (focusState_ != next) {
        focusState_ = next;
        invalidatePaint();
        visual_->stateChanged(view());
    }
    // 聚焦或失焦都结束当前这串输入：回来继续打字应该另起一步。
    breakTypingRun();
    // 聚焦：从可见开始闪烁；失焦：停掉闪烁并停在隐藏。
    if (isFocused()) {
        restartCaretBlink();
        ensureCaretVisible();
        // 光标从此存在：把它的位置交给输入法。
        refreshImeAnchor();
    } else {        // 失焦必须停掉循环动画：留着它窗口会一直按 16 ms 泵帧。
        stopCaretBlink();
        caretOpacity_.reset();
        // 失焦也丢掉组合串：输入法不再送结束消息时它不该留在画面上。
        if (!composition_.empty()) {
            composition_.clear();
            ++textVersion_;
            detail::invalidateMeasureAndPaint(*this);
        }
        // 光标没有了，候选窗锚点一并清空。
        reportImeCaret(Rect{});
    }
    invalidatePaint();
}

template <>
void detail::collectControlValues(const TextBox& field, std::vector<PropertyEntry>& properties) {
    snapshotProperties(field, properties, TextBox::TextProperty, TextBox::PlaceholderProperty,
                       TextBox::VariantProperty, TextBox::WrappingProperty, TextBox::AcceptsReturnProperty);
}

template JEWEL_API detail::PropertyPipe::PropertyPipe(const TextBox&);

void TextBox::collectProperties(std::vector<PropertyEntry>& properties) const {
    Control::collectProperties(properties);
    detail::collectControlValues(*this, properties);
}

} // namespace jewel
