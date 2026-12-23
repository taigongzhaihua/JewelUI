#include <jewel/ui/controls/number_box.hpp>

#include <jewel/graphics/box_shape.hpp>

#include <algorithm>
#include <charconv>
#include <cmath>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>

#include "ui/element_payloads.hpp"
#include "ui/widget_internal.hpp"
#include "ui/property_snapshot.hpp"

namespace jewel {

namespace {

constexpr int kUpSpin = style::NumberBoxView::kUpSpin;
constexpr int kDownSpin = style::NumberBoxView::kDownSpin;
constexpr int kNoSpin = style::NumberBoxView::kNoSpin;

// 步长：负值与非有限值按 0 处理，步进因此不再改变取值（而不是反向走）。
double sanitizeStep(double value) noexcept {
    return std::isfinite(value) && value > 0.0 ? value : 0.0;
}

bool isSpaceChar(char value) noexcept { return value == ' ' || value == '\t'; }

// 用户输入校验：允许空串、待输入的正负号、数字、最多一个小数点，以及启用千分位后的
// 整数组逗号；不接受字母或其他字符。
bool isValidPartialNumber(std::string_view text, bool grouping) noexcept {
    while (!text.empty() && isSpaceChar(text.front())) {
        text.remove_prefix(1);
    }
    while (!text.empty() && isSpaceChar(text.back())) {
        text.remove_suffix(1);
    }
    if (text.empty()) {
        return true;
    }
    std::size_t index = 0;
    if (text.front() == '-' || text.front() == '+') {
        index = 1;
        if (index == text.size()) {
            return true;
        }
    }
    bool digits = false;
    bool dot = false;
    for (; index < text.size(); ++index) {
        const char value = text[index];
        if (value >= '0' && value <= '9') {
            digits = true;
            continue;
        }
        if (value == '.') {
            if (dot) {
                return false;
            }
            dot = true;
            continue;
        }
        if (value == ',') {
            if (!grouping || dot || index == 0 || text[index - 1] < '0' ||
                text[index - 1] > '9') {
                return false;
            }
            if (index + 1 < text.size() && (text[index + 1] < '0' || text[index + 1] > '9')) {
                return false;
            }
            continue;
        }
        return false;
    }
    return digits || dot;
}

// 把编辑文本解析成有限数字：允许首尾空白，整段必须是一个合法数字，不接受 nan / inf。
bool parseNumber(std::string_view text, double& out, bool grouping) noexcept {
    while (!text.empty() && isSpaceChar(text.front())) {
        text.remove_prefix(1);
    }
    while (!text.empty() && isSpaceChar(text.back())) {
        text.remove_suffix(1);
    }
    if (text.empty()) {
        return false;
    }
    std::string compact;
    if (grouping && text.find(',') != std::string_view::npos) {
        compact.reserve(text.size());
        for (const char value : text) {
            if (value != ',') {
                compact.push_back(value);
            }
        }
        text = compact;
    }
    if (!text.empty() && text.front() == '+') {
        text.remove_prefix(1);
    }
    if (text.empty()) {
        return false;
    }
    double value = 0.0;
    const char* first = text.data();
    const char* last = first + text.size();
    const std::from_chars_result result = std::from_chars(first, last, value);
    if (result.ec != std::errc{} || result.ptr != last || !std::isfinite(value)) {
        return false;
    }
    out = value;
    return true;
}

// 最短往返表示：12 → "12"、12.5 → "12.5"；负零归一成 "0"。
std::string formatNumber(double value, bool grouping) {
    if (value == 0.0) {
        value = 0.0;
    }
    char buffer[64];
    const std::to_chars_result result = std::to_chars(buffer, buffer + sizeof(buffer), value);
    if (result.ec != std::errc{}) {
        return {};
    }
    const std::string_view plain(buffer, result.ptr);
    if (!grouping || plain.find_first_of("eE") != std::string_view::npos) {
        return std::string(plain);
    }
    const bool negative = !plain.empty() && plain.front() == '-';
    const std::size_t digitBegin = negative ? 1 : 0;
    const std::size_t dot = plain.find('.');
    const std::size_t digitEnd = dot == std::string_view::npos ? plain.size() : dot;
    const std::size_t digitCount = digitEnd - digitBegin;
    std::string grouped;
    grouped.reserve(plain.size() + digitCount / 3);
    if (negative) {
        grouped.push_back('-');
    }
    for (std::size_t index = 0; index < digitCount; ++index) {
        if (index > 0 && (digitCount - index) % 3 == 0) {
            grouped.push_back(',');
        }
        grouped.push_back(plain[digitBegin + index]);
    }
    if (dot != std::string_view::npos) {
        grouped.append(plain.substr(dot));
    }
    return grouped;
}

} // namespace

NumberBox::NumberBox() {
    initField(nullptr);
    focusable(false);
}

NumberBox::NumberBox(double value) {
    initField(nullptr);
    focusable(false);
    this->value(value);
}

NumberBox::NumberBox(Dispatcher& dispatcher) : Control(dispatcher) {
    initField(&dispatcher);
    focusable(false);
}

NumberBox::~NumberBox() = default;

void NumberBox::initField(Dispatcher* dispatcher) {
    detail::WidgetAccess::ownChildTree(*this);
    field_ = dispatcher != nullptr ? Ref<TextBox>(new TextBox(*dispatcher))
                                   : Ref<TextBox>(new TextBox());
    field_->acceptsReturn(false);
    field_->wrapping(TextWrapping::NoWrap);
    field_->placeholder(placeholder_);
    field_->variant(variant_);
    field_->inputFilter([this](std::string_view candidate) {
        return isValidPartialNumber(candidate, thousandsSeparator_);
    });
    field_->text(formatNumber(value_, thousandsSeparator_));
    detail::WidgetAccess::setChildren(*this, {field_});
}

style::NumberBoxView NumberBox::view() const {
    return style::NumberBoxView{
        .theme = theme(),
        .bounds = localBounds(),
        .dpiScale = dpiScale(),
        .variant = variant_,
        .enabled = isEnabled(),
        .hoveredSpin = hoveredSpin_,
        .pressedSpin = pressedSpin_,
    };
}

const std::string& NumberBox::text() const noexcept { return field_->text(); }

void NumberBox::showValue() {
    if (field_.get() == nullptr) {
        return;
    }
    const std::string formatted = formatNumber(value_, thousandsSeparator_);
    if (field_->text() != formatted) {
        field_->text(formatted);
    }
}

NumberBox& NumberBox::value(double value) {
    setProperty(ValueProperty, value);
    return *this;
}

void NumberBox::writeValue(double value) {
    // NaN 没有大小关系，夹不进去；忽略它，免得取值跑到范围外。
    if (std::isnan(value)) {
        return;
    }
    const double clamped = (std::clamp)(value, minimum_, maximum_);
    if (value_ == clamped) {
        return;
    }
    value_ = clamped;
    showValue();
    invalidatePaint();
}

NumberBox& NumberBox::minimum(double value) {
    setProperty(MinimumProperty, value);
    return *this;
}

void NumberBox::writeMinimum(double value) {
    if (std::isnan(value) || minimum_ == value) {
        return;
    }
    minimum_ = value;
    if (maximum_ < minimum_) {
        maximum_ = minimum_;
    }
    const double before = value_;
    clampValue();
    if (value_ != before) {
        showValue();
    }
    invalidatePaint();
}

NumberBox& NumberBox::maximum(double value) {
    setProperty(MaximumProperty, value);
    return *this;
}

void NumberBox::writeMaximum(double value) {
    if (std::isnan(value)) {
        return;
    }
    const double next = (std::max)(value, minimum_);
    if (maximum_ == next) {
        return;
    }
    maximum_ = next;
    const double before = value_;
    clampValue();
    if (value_ != before) {
        showValue();
    }
    invalidatePaint();
}

void NumberBox::clampValue() { value_ = (std::clamp)(value_, minimum_, maximum_); }

NumberBox& NumberBox::step(double value) {
    setProperty(StepProperty, value);
    return *this;
}

void NumberBox::writeStep(double value) { step_ = sanitizeStep(value); }

NumberBox& NumberBox::largeStep(double value) {
    setProperty(LargeStepProperty, value);
    return *this;
}

void NumberBox::writeLargeStep(double value) { largeStep_ = sanitizeStep(value); }

NumberBox& NumberBox::placeholder(std::string value) {
    setProperty(PlaceholderProperty, std::move(value));
    return *this;
}

void NumberBox::writePlaceholder(std::string value) {
    if (placeholder_ == value) {
        return;
    }
    placeholder_ = std::move(value);
    if (field_.get() != nullptr) {
        field_->placeholder(placeholder_);
    }
    invalidatePaint();
}

NumberBox& NumberBox::variant(std::string value) {
    setProperty(VariantProperty, std::move(value));
    return *this;
}

void NumberBox::writeVariant(std::string value) {
    if (variant_ == value) {
        return;
    }
    variant_ = std::move(value);
    if (field_.get() != nullptr) {
        field_->variant(variant_);
    }
    detail::invalidateMeasureAndPaint(*this);
    visual_->stateChanged(view());
}

NumberBox& NumberBox::thousandsSeparator(bool value) {
    setProperty(ThousandsSeparatorProperty, value);
    return *this;
}

void NumberBox::writeThousandsSeparator(bool value) {
    if (thousandsSeparator_ == value) {
        return;
    }
    thousandsSeparator_ = value;
    showValue();
    invalidateMeasure();
}

void NumberBox::commit() { commitText(); }

void NumberBox::commitText() {
    if (field_.get() == nullptr) {
        return;
    }
    double parsed = 0.0;
    if (parseNumber(field_->text(), parsed, thousandsSeparator_)) {
        const double clamped = (std::clamp)(parsed, minimum_, maximum_);
        const double before = value_;
        if (clamped != before) {
            setFromInput(clamped);
            return;
        }
        // 合法但等于当前值：仍把文本改回规范格式（"42.0" → "42"）。
        showValue();
        return;
    }
    // 非法输入退回当前取值。
    showValue();
}

void NumberBox::setFromInput(double value) {
    const double before = value_;
    // 走属性通道：夹取、文本与失效都在那里，几条入口因此不会写出不一样的值。
    this->value(value);
    if (value_ != before && changed_) {
        changed_(value_);
    }
}

void NumberBox::stepBy(double delta) {
    if (!isEnabled() || delta == 0.0 || field_.get() == nullptr) {
        return;
    }
    double base = value_;
    double parsed = 0.0;
    if (parseNumber(field_->text(), parsed, thousandsSeparator_)) {
        base = (std::clamp)(parsed, minimum_, maximum_);
    }
    const double next = (std::clamp)(base + delta, minimum_, maximum_);
    if (next != value_) {
        setFromInput(next);
        return;
    }
    // 数值没变（已经到头，或文本里的合法值正好被步进抵消）：文本仍要回到规范格式。
    showValue();
}

NumberBox& NumberBox::onValueChanged(ValueHandler handler) {
    changed_ = std::move(handler);
    return *this;
}

void NumberBox::setSpinState(int hovered, int pressed) {
    if (hoveredSpin_ == hovered && pressedSpin_ == pressed) {
        return;
    }
    hoveredSpin_ = hovered;
    pressedSpin_ = pressed;
    invalidatePaint();
    visual_->stateChanged(view());
}

Size NumberBox::measure(Size availableSize) {
    const Size available = contentConstraint(availableSize);
    const float trailing = visual_->trailingInset(view());
    Size fieldAvailable = available;
    if (std::isfinite(fieldAvailable.width)) {
        fieldAvailable.width = (std::max)(fieldAvailable.width - trailing, 0.0f);
    }
    const Size fieldSize = detail::measureWidget(*field_, fieldAvailable);
    return visual_->measure(view(), available, fieldSize);
}

void NumberBox::arrange(Rect finalRect) {
    Control::arrange(finalRect);
    if (field_.get() != nullptr) {
        detail::arrangeWidget(*field_, visual_->fieldBounds(view()));
    }
}

void NumberBox::paint(PaintContext& context) { visual_->paint(context, view()); }

void NumberBox::onPointerEvent(PointerEventArgs& args) {
    if (!isEnabled() || args.phase != RoutingPhase::Target) {
        return;
    }
    if (args.action == PointerAction::Enter || args.action == PointerAction::Move) {
        setSpinState(visual_->spinAt(view(), args.position), pressedSpin_);
        return;
    }
    if (args.action == PointerAction::Leave) {
        if (pressedSpin_ < 0) {
            setSpinState(kNoSpin, kNoSpin);
        }
        return;
    }
    if (args.action == PointerAction::Cancel) {
        if (pressedSpin_ < 0) {
            return;
        }
        pressedSpin_ = kNoSpin;
        hoveredSpin_ = kNoSpin;
        releasePointer();
        invalidatePaint();
        visual_->stateChanged(view());
        args.handled = true;
        return;
    }
    if (args.button != PointerButton::Left) {
        return;
    }
    if (args.action == PointerAction::Down) {
        const int spin = visual_->spinAt(view(), args.position);
        if (spin < 0) {
            return;
        }
        args.handled = true;
        hoveredSpin_ = spin;
        pressedSpin_ = spin;
        capturePointer();
        invalidatePaint();
        visual_->stateChanged(view());
        return;
    }
    if (args.action == PointerAction::Up) {
        if (pressedSpin_ < 0) {
            return;
        }
        args.handled = true;
        const int released = visual_->spinAt(view(), args.position);
        const int fired = pressedSpin_;
        pressedSpin_ = kNoSpin;
        releasePointer();
        hoveredSpin_ = localBounds().contains(args.position) ? released : kNoSpin;
        invalidatePaint();
        visual_->stateChanged(view());
        // 按下与松开落在同一个按钮上才算一次步进。
        if (released == fired) {
            stepBy(fired == kUpSpin ? step_ : -step_);
        }
    }
}

void NumberBox::onKeyEvent(KeyEventArgs& args) {
    // 焦点在内部文本框上：这里只拦捕获阶段的按键（在文本框看见之前），其余全归文本框。
    if (!isEnabled() || args.action != KeyAction::Down ||
        args.phase != RoutingPhase::Capture) {
        return;
    }
    if (field_.get() == nullptr || args.source != field_.get()) {
        return;
    }
    switch (args.code) {
    case KeyCode::Enter:
    case KeyCode::NumpadEnter:
        commitText();
        args.handled = true;
        return;
    case KeyCode::Up:
        stepBy(step_);
        args.handled = true;
        return;
    case KeyCode::Down:
        stepBy(-step_);
        args.handled = true;
        return;
    case KeyCode::PageUp:
        stepBy(largeStep_);
        args.handled = true;
        return;
    case KeyCode::PageDown:
        stepBy(-largeStep_);
        args.handled = true;
        return;
    case KeyCode::Escape:
        // 丢弃尚未提交的文本，回到当前取值的规范写法。
        showValue();
        args.handled = true;
        return;
    default:
        return;
    }
}

void NumberBox::onFocusChanged(FocusEventArgs& args) {
    Control::onFocusChanged(args);
    // 子文本框失焦（点到别处、切走焦点）：提交当前输入。
    if (!args.focused && field_.get() != nullptr && args.source == field_.get()) {
        commitText();
    }
}

void NumberBox::onEnabledChanged(bool enabled) {
    if (field_.get() != nullptr) {
        field_->enabled(enabled);
    }
    if (!enabled) {
        hoveredSpin_ = kNoSpin;
        pressedSpin_ = kNoSpin;
    }
    visual_->stateChanged(view());
}

Shape NumberBox::surfaceGeometry() const {
    // 整只控件（文本框与步进列）都是自己的命中区域；文本框子控件盖住左边那一块。
    return rectShape(localBounds(), CornerRadii{});
}

void NumberBox::applyCommand(const Command& command) {
    if (!command) {
        return;
    }
    onValueChanged([command](double) { command(); });
}

void NumberBox::collectProperties(std::vector<PropertyEntry>& properties) const {
    Control::collectProperties(properties);
    detail::snapshotProperties(*this, properties, ValueProperty, MinimumProperty, MaximumProperty, StepProperty,
                               LargeStepProperty, PlaceholderProperty, VariantProperty, ThousandsSeparatorProperty);
}

std::shared_ptr<const detail::ElementPayload> NumberBox::snapshotPayload() const {
    // 回调是行为不是值：键无法比较 `std::function`，因此随载荷走。
    auto payload = std::make_shared<detail::NumberBoxPayload>();
    payload->onValueChanged = changed_;
    return payload;
}

void NumberBox::applyElement(const detail::ElementPayload& payload) {
    if (const auto* box = dynamic_cast<const detail::NumberBoxPayload*>(&payload)) {
        onValueChanged(box->onValueChanged);
    }
}

} // namespace jewel
