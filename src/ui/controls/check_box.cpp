#include <jewel/ui/controls/check_box.hpp>

#include <utility>

#include "ui/element_payloads.hpp"

namespace jewel {

namespace {

const char* nameOf(CheckBox::CommonState state) noexcept {
    switch (state) {
    case CheckBox::CommonState::Normal:
        return "Normal";
    case CheckBox::CommonState::PointerOver:
        return "PointerOver";
    case CheckBox::CommonState::Pressed:
        return "Pressed";
    }
    return "Normal";
}

const char* nameOf(CheckBox::FocusState state) noexcept {
    return state == CheckBox::FocusState::Focused ? "Focused" : "Unfocused";
}

const char* nameOf(CheckBox::CheckState state) noexcept {
    switch (state) {
    case CheckBox::CheckState::Unchecked:
        return "Unchecked";
    case CheckBox::CheckState::Checked:
        return "Checked";
    case CheckBox::CheckState::Indeterminate:
        return "Indeterminate";
    }
    return "Unchecked";
}

} // namespace

CheckBox::CheckBox(std::string text) : text_(std::move(text)) {}

CheckBox::CheckBox(Dispatcher& dispatcher) : Control(dispatcher) {}

CheckBox::~CheckBox() = default;

VisualStateManager CheckBox::buildStates() {
    // 三组互不干扰：悬停/按下、焦点、勾选可以同时成立。状态名保留下来供模板分支与诊断，
    // "这个状态该长什么样"则交给外观实现。
    return VisualStateManager::builder("CheckBox")
        .group(StateGroupDecl<CommonState>("CommonStates", CommonState::Normal)
                   .names([](CommonState state) { return std::string(nameOf(state)); }))
        .group(StateGroupDecl<FocusState>("FocusStates", FocusState::Unfocused)
                   .names([](FocusState state) { return std::string(nameOf(state)); }))
        .group(StateGroupDecl<CheckState>("CheckStates", CheckState::Unchecked)
                   .names([](CheckState state) { return std::string(nameOf(state)); }))
        .onChange([this] {
            invalidatePaint();
            // 状态变了才通知实现：它自己按快照差异决定起哪些过渡。
            visual_->stateChanged(view());
        })
        .build();
}

style::CheckBoxView CheckBox::view() const {
    const CommonState state = states_.currentState<CommonState>();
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
    setProperty(TextKey, std::move(value));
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
    setProperty(IsThreeStateKey, value);
    return *this;
}

void CheckBox::writeThreeState(bool value) {
    threeState_ = value;
}

CheckBox& CheckBox::checkState(CheckState value) {
    setProperty(CheckStateKey, value);
    return *this;
}

void CheckBox::writeCheckState(CheckState value) {
    if (state_ == value) {
        return;
    }
    state_ = value;
    // 还没上屏时没有时钟，`animateVisual()` 会直接落到终点，因此不需要在这里特判。
    states_.goToState(state_);
    invalidatePaint();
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
    if (!isEnabled() || args.phase != RoutingPhase::Target) {
        return;
    }
    if (args.action == PointerAction::Enter) {
        states_.goToState(isPressed() ? CommonState::Pressed : CommonState::PointerOver);
        return;
    }
    if (args.action == PointerAction::Leave) {
        states_.goToState(CommonState::Normal);
        return;
    }
    if (args.action == PointerAction::Cancel) {
        // 按下被取消了：抬起不会再来，按下态收回去也不算切换。
        states_.goToState(isPointerOver() ? CommonState::PointerOver : CommonState::Normal);
        args.handled = true;
        return;
    }
    if (args.button != PointerButton::Left) {
        return;
    }
    if (args.action == PointerAction::Down) {
        args.handled = true;
        states_.goToState(CommonState::Pressed);
        return;
    }
    if (args.action == PointerAction::Up) {
        const bool inside = localBounds().contains(args.position);
        states_.goToState(inside ? CommonState::PointerOver : CommonState::Normal);
        if (inside) {
            toggle();
        }
        args.handled = true;
    }
}

void CheckBox::onKeyEvent(KeyEventArgs& args) {
    if (!isEnabled() || args.phase != RoutingPhase::Target || args.action != KeyAction::Down) {
        return;
    }
    if (args.code == KeyCode::Space || args.code == KeyCode::Enter) {
        toggle();
        args.handled = true;
    }
}

void CheckBox::onFocusChanged(FocusEventArgs& args) {
    Control::onFocusChanged(args);
    // 祖先也会收到这个事件，因此读自己的焦点标志而不是事件里的方向。
    states_.goToState(isFocused() ? FocusState::Focused : FocusState::Unfocused);
}

void CheckBox::applyCommand(const Command& command) {
    if (!command) {
        return;
    }
    onToggled([command](CheckState) { command(); });
}

void CheckBox::collectProperties(std::vector<PropertyEntry>& properties) const {
    Control::collectProperties(properties);
    addProperty(properties, TextKey, text_);
    addProperty(properties, CheckStateKey, state_);
    addProperty(properties, IsThreeStateKey, threeState_);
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
