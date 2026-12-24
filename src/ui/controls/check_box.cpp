#include <jewel/ui/controls/check_box.hpp>

#include <utility>

#include "ui/behaviors/activation.hpp"
#include "ui/element_payloads.hpp"
#include "ui/property_snapshot.hpp"

namespace jewel {

CheckBox::CheckBox(std::string text) : text_(std::move(text)) {}

CheckBox::CheckBox(Dispatcher& dispatcher) : Control(dispatcher) {}

CheckBox::~CheckBox() = default;

void CheckBox::setCommonState(CommonState value) {
    if (commonState_ != value) {
        commonState_ = value;
        invalidatePaint();
        visual_->stateChanged(view());
    }
}

style::CheckBoxView CheckBox::view() const {
    const CommonState state = commonState_;
    return style::CheckBoxView{
        .theme = theme(),
        .bounds = localBounds(),
        .dpiScale = dpiScale(),
        .enabled = isEnabled(),
        .hovered = state != CommonState::Normal,
        .pressed = state == CommonState::Pressed,
        .focused = isFocused(),
        .checked = state_ == CheckState::Checked,
        .indeterminate = state_ == CheckState::Indeterminate,
    };
}

CheckBox& CheckBox::text(std::string value) {
    setProperty(TextProperty, std::move(value));
    return *this;
}

void CheckBox::writeText(std::string value) {
    if (text_ == value) {
        return;
    }
    text_ = std::move(value);
    // 文本进排版，尺寸随之变化。
    invalidateMeasure();
}

CheckBox& CheckBox::isThreeState(bool value) {
    setProperty(IsThreeStateProperty, value);
    return *this;
}

void CheckBox::writeThreeState(bool value) {
    threeState_ = value;
}

CheckBox& CheckBox::checkState(CheckState value) {
    setProperty(CheckStateProperty, value);
    return *this;
}

void CheckBox::writeCheckState(CheckState value) {
    if (state_ == value) {
        return;
    }
    state_ = value;
    invalidatePaint();
    if (isAttached()) {
        visual_->stateChanged(view());
    }
}

void CheckBox::toggle() {
    // 与 WPF 的循环一致：未选 → 已选 →（三态时）不确定 → 未选。不确定态是"底下那组值
    // 不一致"，用户点一下应当把它变成确定值，所以它之后回到未选。
    CheckState next = CheckState::Unchecked;
    switch (state_) {
    case CheckState::Unchecked:
        next = CheckState::Checked;
        break;
    case CheckState::Checked:
        next = threeState_ ? CheckState::Indeterminate : CheckState::Unchecked;
        break;
    case CheckState::Indeterminate:
        next = CheckState::Unchecked;
        break;
    }
    checkState(next);
    if (toggled_) {
        toggled_(state_);
    }
}

CheckBox& CheckBox::onToggled(ToggleHandler handler) {
    toggled_ = std::move(handler);
    return *this;
}

void CheckBox::updateLayout(float availableWidth) {
    const style::CheckBoxView snapshot = view();
    const TextStyle style = visual_->labelStyle(snapshot);
    if (layoutWidth_ == availableWidth && !layout_.empty() && layout_.text() == text_ &&
        layout_.style().key() == style.key() && layout_.foreground() == style.foreground) {
        // 几何与文本都没变，只有主题可能换了画刷。
        return;
    }
    layoutWidth_ = availableWidth;
    layout_ = TextLayout::create(text_, style, availableWidth, dpiScale());
}

Size CheckBox::measure(Size availableSize) {
    const Size inner = contentConstraint(availableSize);
    const style::CheckBoxView snapshot = view();
    // 方框与状态层先占掉固定的一块，标签只能拿剩下的宽度，否则量出来的宽度会多出一截。
    const float leading = visual_->leadingWidth(snapshot);
    const float budget =
        std::isfinite(inner.width) ? (std::max)(inner.width - leading, 0.0f) : 0.0f;
    updateLayout(budget);
    return visual_->measure(snapshot, inner, Size{layout_.width(), layout_.height()});
}

void CheckBox::paint(PaintContext& context) {
    // 被拉伸后宽度可能与测量时不同，落笔前按最终宽度重排一次；缓存让第二趟很便宜。
    const style::CheckBoxView snapshot = view();
    const float leading = visual_->leadingWidth(snapshot);
    updateLayout((std::max)(localBounds().width - leading, 0.0f));
    visual_->paint(context, snapshot, layout_);
}

void CheckBox::onPointerEvent(PointerEventArgs& args) {
    detail::handlePress<&CheckBox::setCommonState>(*this, args, [this] { toggle(); });
}

void CheckBox::onKeyEvent(KeyEventArgs& args) {
    if (detail::targetKeyDown(*this, args) && detail::activationKey(args.code)) {
        toggle();
        args.handled = true;
    }
}

void CheckBox::onFocusChanged(FocusEventArgs& args) {
    Control::onFocusChanged(args);
    if (detail::updateFocusState(*this, focusState_)) {
        visual_->stateChanged(view());
    }
}

void CheckBox::applyCommand(const Command& command) {
    if (!command) {
        return;
    }
    onToggled([command](CheckState) { command(); });
}

template <>
void detail::collectControlValues(const CheckBox& check, std::vector<PropertyEntry>& properties) {
    snapshotProperties(check, properties, CheckBox::TextProperty, CheckBox::CheckStateProperty,
                       CheckBox::IsThreeStateProperty);
}

template JEWEL_API detail::PropertyPipe::PropertyPipe(const CheckBox&);

void CheckBox::collectProperties(std::vector<PropertyEntry>& properties) const {
    Control::collectProperties(properties);
    detail::collectControlValues(*this, properties);
}

std::shared_ptr<const detail::ElementPayload> CheckBox::snapshotPayload() const {
    // Handlers are behaviour, not data: a key cannot compare `std::function`, so the
    // callback travels in the payload while every observable value lives in a key.
    auto payload = std::make_shared<detail::CheckBoxPayload>();
    payload->onToggled = toggled_;
    return payload;
}

void CheckBox::applyElement(const detail::ElementPayload& payload) {
    if (const auto* box = dynamic_cast<const detail::CheckBoxPayload*>(&payload)) {
        onToggled(box->onToggled);
    }
}

} // namespace jewel
