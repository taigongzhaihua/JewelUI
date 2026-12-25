#include <jewel/ui/controls/card.hpp>

#include <jewel/ui/layout.hpp>

#include <optional>
#include <utility>

#include "ui/behaviors/activation.hpp"
#include "ui/element_payloads.hpp"
#include "ui/property_snapshot.hpp"

namespace jewel {

namespace {

// MD3 卡片的内容内边距：m3.material.io 给的默认留白是 16 DIP。
constexpr float kDefaultPadding = 16.0f;

} // namespace

Card::Card() {
    // 默认纯容器：Tab 不该停在它上面，它也没有悬停/按下可言。
    focusable(false);
    padding(Thickness::all(kDefaultPadding));
}

Card::Card(Element content) : Card() {
    ContentControl::content(std::move(content));
}

Card::Card(Dispatcher& dispatcher) : ContentControl(dispatcher) {
    focusable(false);
    padding(Thickness::all(kDefaultPadding));
}

Card& Card::variant(std::string value) {
    setProperty(VariantProperty, std::move(value));
    return *this;
}

void Card::writeVariant(std::string value) {
    if (variant_ == value) {
        return;
    }
    variant_ = std::move(value);
    // 样式名可能改变内边距（别的包也许会），因此一律重新测量。
    invalidateMeasure();
}

Card& Card::onClick(ClickHandler handler) {
    click_ = std::move(handler);
    if (click_) {
        interactive(true);
    }
    return *this;
}

void Card::performClick() {
    if (!interactive_ || !isEnabled()) {
        return;
    }
    if (click_) {
        RoutedEventArgs args;
        args.source = this;
        args.target = this;
        args.phase = RoutingPhase::Target;
        click_(args);
    }
    onActivated();
}

Card& Card::interactive(bool value) {
    setProperty(InteractiveProperty, value);
    return *this;
}

void Card::writeInteractive(bool value) {
    if (interactive_ == value) {
        return;
    }
    interactive_ = value;
    focusable(value);
    cursor(value ? CursorShape::Hand : CursorShape::Default);
    if (!value) {
        commonState_ = CommonState::Normal;
    }
    invalidatePaint();
    syncVisual();
}

void Card::setCommonState(CommonState value) {
    if (commonState_ == value) {
        return;
    }
    commonState_ = value;
    invalidatePaint();
    syncVisual();
}

void Card::syncVisual() { visual_->stateChanged(view()); }

void Card::pressedVisual(Point position) { visual_->pressed(view(), position); }

void Card::releasedVisual() { visual_->released(view()); }

style::CardView Card::view() const {
    const CommonState state = interactive_ ? commonState_ : CommonState::Normal;
    return style::CardView{
        .theme = theme(),
        .bounds = localBounds(),
        // 样式名原样交给包：框架不认识 "filled" 这些名字，也就不该替包解释。
        .variant = variant_,
        .interactive = interactive_,
        .enabled = isEnabled(),
        .hovered = interactive_ && state != CommonState::Normal,
        .pressed = interactive_ && state == CommonState::Pressed,
        .focused = interactive_ && isFocused(),
    };
}

Size Card::measure(Size availableSize) {
    // 挂载后的内容住在 `children()` 里：元素通道的 `content()` 只在声明式构建期非空，
    // 协调器挂载写的是子列表。因此按子控件测量（与 `Border` 同一条路），内边距留给
    // `measureWidget` 统一加回，这里加一次就重复了。
    std::optional<Size> measured;
    if (!children().empty()) {
        measured = ContentControl::measure(availableSize);
    }
    return visual_->measure(view(), contentConstraint(availableSize), measured);
}

void Card::paint(PaintContext& context) { visual_->paint(context, view()); }

void Card::onPointerEvent(PointerEventArgs& args) {
    if (!interactive_) {
        return;
    }
    // 内容子节点会先成为命中目标，悬停切换必须沿路由路径在捕获/冒泡阶段一并同步，
    // 否则指针刚移进正文，卡片就被当作已经离开。
    if (args.action == PointerAction::Enter) {
        if (commonState_ != CommonState::Pressed) {
            setCommonState(CommonState::PointerOver);
        }
        return;
    }
    if (args.action == PointerAction::Leave) {
        if (commonState_ != CommonState::Pressed) {
            setCommonState(CommonState::Normal);
        }
        return;
    }
    if (args.phase == RoutingPhase::Target) {
        detail::handlePress<&Card::setCommonState, &Card::pressedVisual, &Card::releasedVisual>(
            *this, args, [this] { performClick(); });
        return;
    }
    if (args.phase != RoutingPhase::Bubble || !isEnabled()) {
        return;
    }
    // 正文不是交互控件时，按在正文上的事件冒泡到这里才轮到卡片接管；子控件若已处理
    // （例如卡片里嵌了按钮），路由在目标阶段就停下，不会误触发整张卡片。
    if (args.action == PointerAction::Cancel) {
        if (commonState_ == CommonState::Pressed) {
            setCommonState(isPointerOver() ? CommonState::PointerOver : CommonState::Normal);
            releasedVisual();
            args.handled = true;
        }
        return;
    }
    if (args.button != PointerButton::Left) {
        return;
    }
    if (args.action == PointerAction::Down) {
        capturePointer();
        args.handled = true;
        setCommonState(CommonState::Pressed);
        pressedVisual(args.position);
        return;
    }
    if (args.action == PointerAction::Up) {
        args.handled = true;
        const bool inside = localBounds().contains(args.position);
        setCommonState(inside ? CommonState::PointerOver : CommonState::Normal);
        releasedVisual();
        if (inside) {
            performClick();
        }
    }
}

void Card::onKeyEvent(KeyEventArgs& args) {
    if (!interactive_) {
        return;
    }
    if (detail::targetKeyDown(*this, args) && detail::activationKey(args.code)) {
        performClick();
        args.handled = true;
    }
}

void Card::onFocusChanged(FocusEventArgs& args) {
    ContentControl::onFocusChanged(args);
    if (interactive_ && detail::updateFocusState(*this, focusState_)) {
        syncVisual();
    }
}

void Card::onEnabledChanged(bool enabled) {
    if (enabled) {
        syncVisual();
        return;
    }
    const bool hadPress = commonState_ == CommonState::Pressed;
    commonState_ = CommonState::Normal;
    if (hadPress) {
        visual_->released(view());
    }
    syncVisual();
}

void Card::applyCommand(const Command& command) {
    if (!command) {
        return;
    }
    onClick([command](const RoutedEventArgs&) { command(); });
}

void Card::collectProperties(std::vector<PropertyEntry>& properties) const {
    ContentControl::collectProperties(properties);
    detail::snapshotProperties(*this, properties, VariantProperty);
    // 默认不可交互时不写入焦点/指针快照：点击回调在属性之前安装，自动打开的
    // 可交互状态不能被基线 false 覆写；显式打开过的状态则随构建器快照往返。
    if (!interactive_) {
        std::erase_if(properties, [](const PropertyEntry& entry) {
            return entry.key == &Control::FocusableProperty ||
                   entry.key == &Widget::CursorProperty;
        });
        return;
    }
    addProperty(properties, InteractiveProperty, true);
}

std::shared_ptr<const detail::ElementPayload> Card::snapshotPayload() const {
    auto payload = std::make_shared<detail::CardPayload>();
    payload->onClick = click_;
    return payload;
}

void Card::applyElement(const detail::ElementPayload& payload) {
    if (const auto* card = dynamic_cast<const detail::CardPayload*>(&payload)) {
        onClick(card->onClick);
    }
}

} // namespace jewel
