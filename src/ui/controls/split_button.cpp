#include <jewel/ui/controls/split_button.hpp>

#include <utility>

namespace jewel {

SplitButton::SplitButton(std::string text) : Button(std::move(text)) {}

SplitButton::SplitButton(Dispatcher& dispatcher) : Button(dispatcher) {}

style::SplitButtonView SplitButton::view() const {
    return style::SplitButtonView{
        .theme = theme(),
        .text = text(),
        .bounds = localBounds(),
        .dpiScale = dpiScale(),
        // 样式名原样交给包：与 `Button` 同一套词表，框架不认识具体名字。
        .variant = variant(),
        .enabled = isEnabled(),
        .focused = isFocused(),
        .open = open_,
        .hoveredSegment = hoveredSegment_,
        .pressedSegment = pressedSegment_,
    };
}

void SplitButton::performClick() {
    if (!isEnabled()) {
        return;
    }
    const bool fromPointer = std::exchange(pointerRelease_, false);
    const int segment = std::exchange(pointerClick_, style::SplitButtonView::kNoSegment);
    if (fromPointer) {
        if (segment == style::SplitButtonView::kMenuSegment) {
            onDropDownActivated();
            return;
        }
        // 主段按下、在别处松开：既不算主动作，也不算展开下拉。
        if (segment != style::SplitButtonView::kMainSegment) {
            return;
        }
    }
    // 主段激活：点击回调之后走 `onActivated()`，分裂按钮把它留给"主段激活"本身。
    Button::performClick();
}

void SplitButton::setHoveredSegment(int segment) {
    if (hoveredSegment_ == segment) {
        return;
    }
    hoveredSegment_ = segment;
    invalidatePaint();
    visual_->stateChanged(view());
}

void SplitButton::setPressedSegment(int segment) {
    if (pressedSegment_ == segment) {
        return;
    }
    pressedSegment_ = segment;
    invalidatePaint();
    visual_->stateChanged(view());
}

Size SplitButton::measure(Size availableSize) {
    return visual_->measure(view(), contentConstraint(availableSize));
}

void SplitButton::paint(PaintContext& context) { visual_->paint(context, view()); }

void SplitButton::visualStateChanged() { visual_->stateChanged(view()); }

void SplitButton::visualPressed(Point position) { visual_->pressed(view(), position); }

void SplitButton::visualReleased() { visual_->released(view()); }

void SplitButton::onActivated() {
    // 主段激活就是主动作本身：下拉菜单是箭头段的语义，不从这里打开。
}

Ref<Widget> SplitButton::flyoutForOpening() {
    if (!isEnabled()) {
        return {};
    }
    return flyout();
}

void SplitButton::onFlyoutChanged(bool open) {
    if (open_ == open) {
        return;
    }
    open_ = open;
    invalidatePaint();
    visual_->stateChanged(view());
}

void SplitButton::onDropDownActivated() {
    if (!isEnabled() || flyoutForOpening() == nullptr) {
        return;
    }
    showFlyout();
}

void SplitButton::onPointerEvent(PointerEventArgs& args) {
    if (!isEnabled() || args.phase != RoutingPhase::Target) {
        return;
    }
    // 悬停按段算：路由器只在控件之间发 Enter/Leave，同一控件里换段只有 Move 会告诉我们。
    if (args.action == PointerAction::Enter || args.action == PointerAction::Move) {
        setHoveredSegment(visual_->segmentAt(view(), args.position));
    } else if (args.action == PointerAction::Leave) {
        setHoveredSegment(style::SplitButtonView::kNoSegment);
    } else if (args.action == PointerAction::Cancel) {
        // 按下被取消（捕获被收走、Esc、窗口失活）：两段都收回，抬起不会再来。
        setHoveredSegment(style::SplitButtonView::kNoSegment);
        setPressedSegment(style::SplitButtonView::kNoSegment);
        pointerRelease_ = false;
        pointerClick_ = style::SplitButtonView::kNoSegment;
    } else if (args.button == PointerButton::Left && args.action == PointerAction::Down) {
        const int segment = visual_->segmentAt(view(), args.position);
        setHoveredSegment(segment);
        setPressedSegment(segment);
    } else if (args.button == PointerButton::Left && args.action == PointerAction::Up) {
        // 松开事件来自捕获目标：本地坐标才决定松手时停在哪一段，并且必须与按下同一段。
        const int release = visual_->segmentAt(view(), args.position);
        pointerRelease_ = true;
        pointerClick_ =
            release == pressedSegment_ ? release : style::SplitButtonView::kNoSegment;
        setHoveredSegment(release);
    }
    // 汇总的普通/悬停/按下、点击分发与外观释放都走基类这一条路；分段语义已由上面记下。
    Button::onPointerEvent(args);
    if (args.button == PointerButton::Left && args.action == PointerAction::Up) {
        pointerRelease_ = false;
        pointerClick_ = style::SplitButtonView::kNoSegment;
        setPressedSegment(style::SplitButtonView::kNoSegment);
    }
}

void SplitButton::onKeyEvent(KeyEventArgs& args) {
    if (!isEnabled() || args.phase != RoutingPhase::Target || args.action != KeyAction::Down) {
        return;
    }
    switch (args.code) {
    case KeyCode::Enter:
    case KeyCode::Space:
        performClick();
        args.handled = true;
        break;
    case KeyCode::Down:
    case KeyCode::F4:
        // 展开下拉菜单（`↓`、`Alt+↓` 与 `F4`）：与下拉选择框同一组手势。
        onDropDownActivated();
        args.handled = true;
        break;
    default:
        break;
    }
}

} // namespace jewel
