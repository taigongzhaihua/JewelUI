#include <jewel/ui/controls/title_bar.hpp>

#include <jewel/core/frame_clock.hpp>
#include <jewel/ui/window.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <utility>

#include "ui/property_snapshot.hpp"

namespace jewel {

TitleBar::TitleBar() { initialize(); }

TitleBar::TitleBar(std::string title) : title_(std::move(title)) { initialize(); }

TitleBar::TitleBar(Dispatcher& dispatcher) : Control(dispatcher) { initialize(); }

void TitleBar::initialize() {
    // 系统标题栏的按钮不在 Tab 链里，自绘标题栏保持同一习惯。
    focusable(false);
}

TitleBar& TitleBar::title(std::string value) {
    setProperty(TitleProperty, std::move(value));
    return *this;
}

TitleBar& TitleBar::icon(SvgDocument value) {
    setProperty(IconProperty, std::move(value));
    return *this;
}

TitleBar& TitleBar::showMinimize(bool value) {
    setProperty(ShowMinimizeProperty, value);
    return *this;
}

TitleBar& TitleBar::showMaximize(bool value) {
    setProperty(ShowMaximizeProperty, value);
    return *this;
}

TitleBar& TitleBar::showClose(bool value) {
    setProperty(ShowCloseProperty, value);
    return *this;
}

void TitleBar::writeTitle(std::string value) {
    if (title_ == value) {
        return;
    }
    title_ = std::move(value);
    detail::invalidateMeasureAndPaint(*this);
}

void TitleBar::writeIcon(SvgDocument value) {
    if (icon_ == value) {
        return;
    }
    icon_ = std::move(value);
    detail::invalidateMeasureAndPaint(*this);
    syncVisual();
}

void TitleBar::writeShowMinimize(bool value) {
    if (showMinimize_ == value) {
        return;
    }
    showMinimize_ = value;
    if (!showMinimize_ && hovered_ == style::TitleBarButton::Minimize) {
        hovered_ = style::TitleBarButton::None;
    }
    if (!showMinimize_ && pressed_ == style::TitleBarButton::Minimize) {
        pressed_ = style::TitleBarButton::None;
    }
    detail::invalidateMeasureAndPaint(*this);
    syncVisual();
}

void TitleBar::writeShowMaximize(bool value) {
    if (showMaximize_ == value) {
        return;
    }
    showMaximize_ = value;
    if (!showMaximize_ && hovered_ == style::TitleBarButton::Maximize) {
        hovered_ = style::TitleBarButton::None;
    }
    if (!showMaximize_ && pressed_ == style::TitleBarButton::Maximize) {
        pressed_ = style::TitleBarButton::None;
    }
    detail::invalidateMeasureAndPaint(*this);
    syncVisual();
}

void TitleBar::writeShowClose(bool value) {
    if (showClose_ == value) {
        return;
    }
    showClose_ = value;
    if (!showClose_ && hovered_ == style::TitleBarButton::Close) {
        hovered_ = style::TitleBarButton::None;
    }
    if (!showClose_ && pressed_ == style::TitleBarButton::Close) {
        pressed_ = style::TitleBarButton::None;
    }
    detail::invalidateMeasureAndPaint(*this);
    syncVisual();
}

style::TitleBarView TitleBar::view() const {
    const Window* window = rootWindow();
    const std::string_view displayTitle =
        !title_.empty() ? std::string_view(title_)
                        : (window != nullptr ? std::string_view(window->title())
                                             : std::string_view{});
    return style::TitleBarView{
        .theme = theme(),
        .title = displayTitle,
        .bounds = localBounds(),
        .dpiScale = dpiScale(),
        .maximized = window != nullptr && window->isMaximized(),
        .showMinimize = showMinimize_,
        .showMaximize = showMaximize_,
        .showClose = showClose_,
        .enabled = isEnabled(),
        .hovered = hovered_,
        .pressed = pressed_,
        .icon = icon_,
    };
}

style::TitleBarButton TitleBar::targetAt(Point point) const {
    return visual_->buttonAt(view(), point);
}

void TitleBar::setHovered(style::TitleBarButton target) {
    if (hovered_ == target) {
        return;
    }
    hovered_ = target;
    invalidatePaint();
    syncVisual();
}

void TitleBar::syncVisual() { visual_->stateChanged(view()); }

void TitleBar::activate(style::TitleBarButton target) {
    if (target == style::TitleBarButton::None) {
        return;
    }
    Window* window = rootWindow();
    if (window == nullptr || window->isClosed()) {
        return;
    }
    switch (target) {
    case style::TitleBarButton::Minimize:
        window->minimize();
        invalidatePaint();
        break;
    case style::TitleBarButton::Maximize:
        window->toggleMaximize();
        invalidatePaint();
        break;
    case style::TitleBarButton::Close:
        // 关闭可能把本控件随窗口内容一起卸下：调用之后不再碰任何成员。
        window->close();
        break;
    case style::TitleBarButton::None:
        break;
    }
}

void TitleBar::handleCaptionLeftDown(PointerEventArgs& args) {
    Window* window = rootWindow();
    if (window == nullptr || window->isClosed()) {
        return;
    }
    const FrameTimePoint now = FrameClock::now();
    if (lastClickValid_) {
        const auto elapsed =
            std::chrono::duration_cast<std::chrono::milliseconds>(now - lastClickTime_);
        const float dx = args.position.x - lastClickPosition_.x;
        const float dy = args.position.y - lastClickPosition_.y;
        if (elapsed >= std::chrono::milliseconds::zero() && elapsed <= kDoubleClickTime &&
            dx * dx + dy * dy <= kDoubleClickSlop * kDoubleClickSlop) {
            lastClickValid_ = false;
            window->toggleMaximize();
            invalidatePaint();
            return;
        }
    }
    const Point beforePosition = window->position();
    const Size beforeSize{window->width(), window->height()};
    const WindowState beforeState = window->state();
    // 拖动由系统接管到鼠标松开；调用会阻塞到拖动结束，因此只能在结束后判断这次
    // 按下是否只是一次没有移动的点击。
    window->drag();
    const bool moved = !(window->position() == beforePosition) ||
                       window->width() != beforeSize.width ||
                       window->height() != beforeSize.height ||
                       window->state() != beforeState;
    if (!moved) {
        // 记拖动结束后的时间：下一次按下必须很快到来才算双击。
        lastClickValid_ = true;
        lastClickTime_ = FrameClock::now();
        lastClickPosition_ = args.position;
    } else {
        lastClickValid_ = false;
    }
}

void TitleBar::handleCaptionRightDown(PointerEventArgs& args) {
    Window* window = rootWindow();
    if (window == nullptr || window->isClosed()) {
        return;
    }
    const Point origin = window->position();
    window->showSystemMenu(Point{origin.x + args.windowPosition.x,
                                 origin.y + args.windowPosition.y});
}

Size TitleBar::measure(Size availableSize) {
    return visual_->measure(view(), contentConstraint(availableSize));
}

void TitleBar::paint(PaintContext& context) { visual_->paint(context, view()); }

void TitleBar::onPointerEvent(PointerEventArgs& args) {
    if (!isEnabled() || args.phase != RoutingPhase::Target) {
        return;
    }
    if (args.action == PointerAction::Enter || args.action == PointerAction::Move) {
        if (pressed_ == style::TitleBarButton::None) {
            setHovered(targetAt(args.position));
        }
        return;
    }
    if (args.action == PointerAction::Leave) {
        setHovered(style::TitleBarButton::None);
        return;
    }
    if (args.action == PointerAction::Cancel) {
        const bool hadPress = pressed_ != style::TitleBarButton::None;
        pressed_ = style::TitleBarButton::None;
        if (hadPress) {
            visual_->released(view());
            syncVisual();
        }
        setHovered(style::TitleBarButton::None);
        args.handled = true;
        return;
    }
    if (args.action == PointerAction::Down) {
        if (args.button == PointerButton::Left) {
            const style::TitleBarButton target = targetAt(args.position);
            if (target != style::TitleBarButton::None) {
                args.handled = true;
                // 按系统按钮是另一段交互，不应与之前的标题区单击拼成双击。
                lastClickValid_ = false;
                pressed_ = target;
                hovered_ = target;
                invalidatePaint();
                visual_->pressed(view(), args.position);
                syncVisual();
                return;
            }
            if (localBounds().contains(args.position)) {
                args.handled = true;
                handleCaptionLeftDown(args);
            }
            return;
        }
        if (args.button == PointerButton::Right && localBounds().contains(args.position)) {
            args.handled = true;
            handleCaptionRightDown(args);
        }
        return;
    }
    if (args.action == PointerAction::Up && args.button == PointerButton::Left) {
        if (pressed_ != style::TitleBarButton::None) {
            args.handled = true;
            const style::TitleBarButton pressedTarget = pressed_;
            pressed_ = style::TitleBarButton::None;
            visual_->released(view());
            syncVisual();
            if (targetAt(args.position) == pressedTarget) {
                activate(pressedTarget);
                return;
            }
            setHovered(targetAt(args.position));
            return;
        }
        if (localBounds().contains(args.position)) {
            args.handled = true;
        }
    }
}

void TitleBar::onEnabledChanged(bool enabled) {
    if (enabled) {
        return;
    }
    const bool hadPress = pressed_ != style::TitleBarButton::None;
    pressed_ = style::TitleBarButton::None;
    hovered_ = style::TitleBarButton::None;
    if (hadPress) {
        visual_->released(view());
    }
    syncVisual();
}

void TitleBar::collectProperties(std::vector<PropertyEntry>& properties) const {
    Control::collectProperties(properties);
    detail::snapshotProperties(*this, properties, TitleProperty, IconProperty,
                               ShowMinimizeProperty, ShowMaximizeProperty, ShowCloseProperty);
}

} // namespace jewel
