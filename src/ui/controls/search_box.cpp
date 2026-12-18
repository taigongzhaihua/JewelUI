#include <jewel/ui/controls/search_box.hpp>

#include <algorithm>
#include <cmath>
#include <utility>

#include "ui/element_payloads.hpp"
#include "ui/input_internal.hpp"
#include "ui/widget_internal.hpp"

namespace jewel {

namespace {

// 搜索框内部的子文本框。它对外是普通的 `TextBox`，唯独不向元素快照报告任何属性：
// 声明式构建时原型里的内部文本框会被 `Widget::operator Element()` 顺手记成一个子
// 元素，如果那个快照带着文本框的默认属性，挂载时协调器就会把父控件刚转发过去的取值
// 又盖掉。这里让快照只携带"有这么个文本框"，内容始终由 `SearchBox` 自己转发。
class SearchBoxField final : public TextBox {
public:
    SearchBoxField() = default;
    explicit SearchBoxField(Dispatcher& dispatcher) : TextBox(dispatcher) {}

    static TypeId typeTag() noexcept { return typeIdOf<SearchBoxField>(); }
    TypeId typeId() const noexcept override { return typeTag(); }
    JEWEL_INSTANCE_FACTORY(SearchBoxField)

protected:
    void collectProperties(std::vector<PropertyEntry>&) const override {}
};

} // namespace

SearchBox::SearchBox() {
    initField(nullptr);
    focusable(false);
}

SearchBox::SearchBox(std::string text) {
    initField(nullptr);
    focusable(false);
    applyFieldText(std::move(text));
}

SearchBox::SearchBox(Dispatcher& dispatcher) : Control(dispatcher) {
    initField(&dispatcher);
    focusable(false);
}

SearchBox::~SearchBox() = default;

void SearchBox::initField(Dispatcher* dispatcher) {
    field_ = dispatcher != nullptr ? Ref<TextBox>(new SearchBoxField(*dispatcher))
                                   : Ref<TextBox>(new SearchBoxField());
    field_->acceptsReturn(false);
    field_->wrapping(TextWrapping::NoWrap);
    field_->placeholder(placeholder_);
    field_->variant("bare");
    detail::WidgetAccess::setChildren(*this, {field_});
    fieldTextSubscription_ =
        field_->observeProperty(TextBox::TextKey, [this](const std::string& value) {
            onFieldTextEdited(value);
        });
}

style::SearchBoxView SearchBox::view() const {
    return style::SearchBoxView{
        .theme = theme(),
        .bounds = localBounds(),
        .dpiScale = dpiScale(),
        .variant = variant_,
        .enabled = isEnabled(),
        .hovered = hovered_,
        .focused = focused_,
        .hasText = hasText(),
        .clearHovered = clearHovered_,
        .clearPressed = clearPressed_,
    };
}

const std::string& SearchBox::text() const noexcept { return field_->text(); }

bool SearchBox::hasText() const noexcept {
    return field_.get() != nullptr && !field_->text().empty();
}

SearchBox& SearchBox::text(std::string value) {
    setProperty(TextKey, std::move(value));
    return *this;
}

void SearchBox::writeText(std::string value) { applyFieldText(std::move(value)); }

void SearchBox::applyFieldText(std::string value) {
    if (field_.get() == nullptr || field_->text() == value) {
        return;
    }
    const bool previous = applyingText_;
    applyingText_ = true;
    field_->text(std::move(value));
    applyingText_ = previous;
    if (!hasText()) {
        clearHovered_ = false;
        clearPressed_ = false;
    }
    syncVisual();
}

void SearchBox::onFieldTextEdited(const std::string& value) {
    if (applyingText_) {
        return;
    }
    const std::string current = value;
    if (current.empty()) {
        clearHovered_ = false;
        clearPressed_ = false;
    }
    syncVisual();
    notifyPropertyChanged(TextKey);
    if (changed_) {
        changed_(current);
    }
}

void SearchBox::clearFromUser() {
    if (field_.get() == nullptr || field_->text().empty()) {
        return;
    }
    applyFieldText(std::string{});
    notifyPropertyChanged(TextKey);
    if (changed_) {
        changed_(std::string{});
    }
}

SearchBox& SearchBox::placeholder(std::string value) {
    setProperty(PlaceholderKey, std::move(value));
    return *this;
}

void SearchBox::writePlaceholder(std::string value) {
    if (placeholder_ == value) {
        return;
    }
    placeholder_ = std::move(value);
    if (field_.get() != nullptr) {
        field_->placeholder(placeholder_);
    }
    invalidatePaint();
}

SearchBox& SearchBox::variant(std::string value) {
    setProperty(VariantKey, std::move(value));
    return *this;
}

void SearchBox::writeVariant(std::string value) {
    if (variant_ == value) {
        return;
    }
    variant_ = std::move(value);
    syncVisual();
}

void SearchBox::clear() { text(std::string{}); }

void SearchBox::submit() {
    if (!submitted_) {
        return;
    }
    const std::string current = text();
    submitted_(current);
}

SearchBox& SearchBox::onTextChanged(TextHandler handler) {
    changed_ = std::move(handler);
    return *this;
}

SearchBox& SearchBox::onSubmit(SubmitHandler handler) {
    submitted_ = std::move(handler);
    return *this;
}

void SearchBox::focusField() {
    if (!isEnabled() || field_.get() == nullptr) {
        return;
    }
    if (InputRouter* router = detail::InputAccess::router(*this); router != nullptr) {
        (void)router->focus().focus(*field_);
    }
}

void SearchBox::setHovered(bool hovered) {
    if (hovered_ == hovered) {
        return;
    }
    hovered_ = hovered;
    syncVisual();
}

void SearchBox::setClearState(bool hovered, bool pressed) {
    if (clearHovered_ == hovered && clearPressed_ == pressed) {
        return;
    }
    clearHovered_ = hovered;
    clearPressed_ = pressed;
    syncVisual();
}

void SearchBox::setFocused(bool focused) {
    if (focused_ == focused) {
        return;
    }
    focused_ = focused;
    syncVisual();
}

void SearchBox::syncVisual() {
    if (visual_ != nullptr) {
        visual_->stateChanged(view());
    }
    invalidatePaint();
}

Size SearchBox::measure(Size availableSize) {
    const Size available = contentConstraint(availableSize);
    const style::SearchBoxView snapshot = view();
    const float insets = visual_->leadingInset(snapshot) + visual_->trailingInset(snapshot);
    Size fieldAvailable = available;
    if (std::isfinite(fieldAvailable.width)) {
        fieldAvailable.width = (std::max)(fieldAvailable.width - insets, 0.0f);
    }
    const Size fieldSize = detail::measureWidget(*field_, fieldAvailable);
    return visual_->measure(snapshot, available, fieldSize);
}

void SearchBox::arrange(Rect finalRect) {
    Control::arrange(finalRect);
    if (field_.get() != nullptr) {
        detail::arrangeWidget(*field_, visual_->fieldBounds(view()));
    }
}

void SearchBox::paint(PaintContext& context) { visual_->paint(context, view()); }

Shape SearchBox::surfaceGeometry() const { return visual_->surface(view()); }

void SearchBox::onPointerEvent(PointerEventArgs& args) {
    if (!isEnabled()) {
        return;
    }
    if (args.action == PointerAction::Enter || args.action == PointerAction::Move) {
        const bool overBar = localBounds().contains(args.position);
        setHovered(overBar);
        const bool overClear =
            overBar && hasText() && visual_->clearButtonAt(view(), args.position);
        setClearState(overClear, clearPressed_);
        return;
    }
    if (args.action == PointerAction::Leave) {
        setHovered(false);
        if (!clearPressed_) {
            setClearState(false, false);
        }
        return;
    }
    if (args.action == PointerAction::Cancel) {
        if (!clearPressed_) {
            return;
        }
        visual_->clearReleased(view());
        releasePointer();
        setClearState(false, false);
        args.handled = true;
        return;
    }
    if (args.phase != RoutingPhase::Target || args.button != PointerButton::Left) {
        return;
    }
    if (args.action == PointerAction::Down) {
        const bool overClear = hasText() && visual_->clearButtonAt(view(), args.position);
        focusField();
        if (overClear) {
            capturePointer();
            setClearState(true, true);
            visual_->clearPressed(view(), args.position);
        }
        args.handled = true;
        return;
    }
    if (args.action == PointerAction::Up) {
        if (!clearPressed_) {
            return;
        }
        args.handled = true;
        const bool overClear =
            hasText() && visual_->clearButtonAt(view(), args.position);
        visual_->clearReleased(view());
        releasePointer();
        setClearState(overClear && localBounds().contains(args.position), false);
        if (overClear) {
            clearFromUser();
        }
    }
}

void SearchBox::onKeyEvent(KeyEventArgs& args) {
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
        submit();
        args.handled = true;
        return;
    case KeyCode::Escape:
        if (hasText()) {
            clearFromUser();
            args.handled = true;
        }
        return;
    default:
        return;
    }
}

void SearchBox::onFocusChanged(FocusEventArgs& args) {
    Control::onFocusChanged(args);
    if (field_.get() != nullptr && args.source == field_.get()) {
        setFocused(args.focused);
    }
}

void SearchBox::onEnabledChanged(bool enabled) {
    if (field_.get() != nullptr) {
        field_->enabled(enabled);
    }
    if (!enabled) {
        hovered_ = false;
        clearHovered_ = false;
        clearPressed_ = false;
    }
    syncVisual();
}

void SearchBox::collectProperties(std::vector<PropertyEntry>& properties) const {
    Control::collectProperties(properties);
    addProperty(properties, TextKey, text());
    addProperty(properties, PlaceholderKey, placeholder_);
    addProperty(properties, VariantKey, variant_);
}

void SearchBox::applyCommand(const Command& command) {
    if (!command) {
        return;
    }
    onSubmit([command](const std::string&) { command(); });
}

std::shared_ptr<const detail::ElementPayload> SearchBox::snapshotPayload() const {
    // 回调是行为不是值：键无法比较 `std::function`，因此随载荷走。
    auto payload = std::make_shared<detail::SearchBoxPayload>();
    payload->onTextChanged = changed_;
    payload->onSubmit = submitted_;
    return payload;
}

void SearchBox::applyElement(const detail::ElementPayload& payload) {
    if (const auto* box = dynamic_cast<const detail::SearchBoxPayload*>(&payload)) {
        onTextChanged(box->onTextChanged);
        onSubmit(box->onSubmit);
    }
}

} // namespace jewel
