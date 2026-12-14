#include <jewel/ui/controls/radio_button.hpp>

#include <algorithm>
#include <utility>

#include "ui/element_payloads.hpp"
#include "ui/input_internal.hpp"

namespace jewel {

namespace {

const char* nameOf(RadioButton::CommonState state) noexcept {
    switch (state) {
    case RadioButton::CommonState::Normal:
        return "Normal";
    case RadioButton::CommonState::PointerOver:
        return "PointerOver";
    case RadioButton::CommonState::Pressed:
        return "Pressed";
    }
    return "Normal";
}

const char* nameOf(RadioButton::FocusState state) noexcept {
    return state == RadioButton::FocusState::Focused ? "Focused" : "Unfocused";
}

const char* nameOf(RadioButton::CheckState state) noexcept {
    return state == RadioButton::CheckState::Checked ? "Checked" : "Unchecked";
}

// 按树中顺序收集 `root` 子树里分组名等于 `groupName` 的单选按钮。组内顺序就是方向键的顺序，
// 因此必须与声明顺序（子控件向量的顺序）一致。
void collectRadios(Widget& root, std::string_view groupName, std::vector<RadioButton*>& out) {
    if (auto* radio = dynamic_cast<RadioButton*>(&root);
        radio != nullptr && radio->groupName() == groupName) {
        out.push_back(radio);
    }
    for (const Ref<Widget>& child : root.children()) {
        if (child) {
            collectRadios(*child, groupName, out);
        }
    }
}

} // namespace

RadioButton::RadioButton(std::string text) : text_(std::move(text)) {}

RadioButton::RadioButton(Dispatcher& dispatcher) : Control(dispatcher) {}

RadioButton::~RadioButton() = default;

VisualStateManager RadioButton::buildStates() {
    // 三组互不干扰：悬停/按下、焦点、选中可以同时成立。状态名保留下来供模板分支与诊断，
    // "这个状态该长什么样"则交给外观实现。
    return VisualStateManager::builder("RadioButton")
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

style::RadioButtonView RadioButton::view() const {
    const CommonState state = states_.currentState<CommonState>();
    return style::RadioButtonView{
        .theme = theme(),
        .bounds = localBounds(),
        .dpiScale = dpiScale(),
        .enabled = isEnabled(),
        .hovered = state != CommonState::Normal,
        .pressed = state == CommonState::Pressed,
        .focused = isFocused(),
        .checked = state_ == CheckState::Checked,
    };
}

RadioButton& RadioButton::text(std::string value) {
    setProperty(TextKey, std::move(value));
    return *this;
}

void RadioButton::writeText(std::string value) {
    if (text_ == value) {
        return;
    }
    text_ = std::move(value);
    // 文本进排版，尺寸随之变化。
    invalidateMeasure();
}

RadioButton& RadioButton::groupName(std::string value) {
    setProperty(GroupNameKey, std::move(value));
    return *this;
}

void RadioButton::writeGroupName(std::string value) {
    if (groupName_ == value) {
        return;
    }
    groupName_ = std::move(value);
    // 换组后"组内最多一个选中"要重新成立：新的一组若已有选中，自己既然是选中的，
    // 就得让原来那些让位——否则改名会拼出两个选中。
    if (isChecked()) {
        uncheckGroup();
    }
}

RadioButton& RadioButton::checked(bool value) {
    setProperty(IsCheckedKey, value);
    return *this;
}

void RadioButton::writeChecked(bool value) {
    const CheckState next = value ? CheckState::Checked : CheckState::Unchecked;
    if (state_ == next) {
        return;
    }
    state_ = next;
    // 还没上屏时没有时钟，`animateVisual()` 会直接落到终点，因此不需要在这里特判。
    states_.goToState(state_);
    invalidatePaint();
    if (value) {
        // 互斥也走程序化路径：绑定里写 `true` 与用户点一下的效果必须一样。
        uncheckGroup();
    }
}

void RadioButton::select() {
    if (isChecked()) {
        // 单选按钮不能"点掉"：点已选中的那一项什么也不发生。
        return;
    }
    checked(true);
    if (checked_) {
        checked_();
    }
}

RadioButton& RadioButton::onChecked(CheckedHandler handler) {
    checked_ = std::move(handler);
    return *this;
}

std::vector<RadioButton*> RadioButton::group() const {
    std::vector<RadioButton*> result;
    if (!groupName_.empty()) {
        // 有名组可以跨容器：从树根扫下来，组就是"同名的那几个"。
        const Widget* root = this;
        while (root->parent() != nullptr) {
            root = root->parent();
        }
        collectRadios(const_cast<Widget&>(*root), groupName_, result);
        return result;
    }
    // 无名组只看同一个父控件的直接子控件：嵌套容器各自成组（与 WPF 一致）。
    const Widget* parent = this->parent();
    if (parent == nullptr) {
        // 还没挂进树：组就是自己。
        result.push_back(const_cast<RadioButton*>(this));
        return result;
    }
    for (const Ref<Widget>& child : parent->children()) {
        auto* radio = dynamic_cast<RadioButton*>(child.get());
        if (radio != nullptr && radio->groupName().empty()) {
            result.push_back(radio);
        }
    }
    return result;
}

void RadioButton::uncheckGroup() {
    for (RadioButton* peer : group()) {
        if (peer != this && peer->isChecked()) {
            peer->checked(false);
        }
    }
}

void RadioButton::moveSelection(int step) {
    const std::vector<RadioButton*> peers = group();
    if (peers.size() < 2) {
        return;
    }
    const auto it = std::find(peers.begin(), peers.end(), this);
    if (it == peers.end()) {
        return;
    }
    const std::size_t index = static_cast<std::size_t>(it - peers.begin());
    const std::size_t count = peers.size();
    const std::size_t target = step > 0 ? (index + 1) % count : (index + count - 1) % count;
    RadioButton* next = peers[target];
    if (next == this) {
        return;
    }
    // 先移焦点再选中：选中会回调应用代码，而应用代码可能重建这棵树，之后不能再碰 `next`。
    if (InputRouter* router = detail::InputAccess::router(*this); router != nullptr) {
        router->focus().focus(*next);
    }
    next->select();
}

void RadioButton::updateLayout(float availableWidth) {
    const style::RadioButtonView snapshot = view();
    const TextStyle style = visual_->labelStyle(snapshot);
    if (layoutWidth_ == availableWidth && !layout_.empty() && layout_.text() == text_ &&
        layout_.style().key() == style.key() && layout_.foreground() == style.foreground) {
        // 几何与文本都没变，只有主题可能换了画刷。
        return;
    }
    layoutWidth_ = availableWidth;
    layout_ = TextLayout::create(text_, style, availableWidth, dpiScale());
}

Size RadioButton::measure(Size availableSize) {
    const Size inner = contentConstraint(availableSize);
    const style::RadioButtonView snapshot = view();
    // 圆圈与状态层先占掉固定的一块，标签只能拿剩下的宽度，否则量出来的宽度会多出一截。
    const float leading = visual_->leadingWidth(snapshot);
    const float budget =
        std::isfinite(inner.width) ? (std::max)(inner.width - leading, 0.0f) : 0.0f;
    updateLayout(budget);
    return visual_->measure(snapshot, inner, Size{layout_.width(), layout_.height()});
}

void RadioButton::paint(PaintContext& context) {
    // 被拉伸后宽度可能与测量时不同，落笔前按最终宽度重排一次；缓存让第二趟很便宜。
    const style::RadioButtonView snapshot = view();
    const float leading = visual_->leadingWidth(snapshot);
    updateLayout((std::max)(localBounds().width - leading, 0.0f));
    visual_->paint(context, snapshot, layout_);
}

void RadioButton::onPointerEvent(PointerEventArgs& args) {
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
        // 按下被取消了：抬起不会再来，按下态收回去也不算选中。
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
            select();
        }
        args.handled = true;
    }
}

void RadioButton::onKeyEvent(KeyEventArgs& args) {
    if (!isEnabled() || args.phase != RoutingPhase::Target || args.action != KeyAction::Down) {
        return;
    }
    switch (args.code) {
    case KeyCode::Space:
    case KeyCode::Enter:
        select();
        args.handled = true;
        break;
    case KeyCode::Right:
    case KeyCode::Down:
        moveSelection(1);
        args.handled = true;
        break;
    case KeyCode::Left:
    case KeyCode::Up:
        moveSelection(-1);
        args.handled = true;
        break;
    default:
        break;
    }
}

void RadioButton::onFocusChanged(FocusEventArgs& args) {
    Control::onFocusChanged(args);
    // 祖先也会收到这个事件，因此读自己的焦点标志而不是事件里的方向。
    states_.goToState(isFocused() ? FocusState::Focused : FocusState::Unfocused);
}

void RadioButton::applyCommand(const Command& command) {
    if (!command) {
        return;
    }
    onChecked([command] { command(); });
}

void RadioButton::collectProperties(std::vector<PropertyEntry>& properties) const {
    Control::collectProperties(properties);
    addProperty(properties, TextKey, text_);
    addProperty(properties, GroupNameKey, groupName_);
    addProperty(properties, IsCheckedKey, state_ == CheckState::Checked);
}

std::shared_ptr<const detail::ElementPayload> RadioButton::snapshotPayload() const {
    // Handlers are behaviour, not data: a key cannot compare `std::function`, so the
    // callback travels in the payload while every observable value lives in a key.
    auto payload = std::make_shared<detail::RadioButtonPayload>();
    payload->onChecked = checked_;
    return payload;
}

void RadioButton::applyElement(const detail::ElementPayload& payload) {
    if (const auto* radio = dynamic_cast<const detail::RadioButtonPayload*>(&payload)) {
        onChecked(radio->onChecked);
    }
}

} // namespace jewel
