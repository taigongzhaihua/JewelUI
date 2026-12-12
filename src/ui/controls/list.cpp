#include <jewel/ui/controls/list.hpp>

#include <jewel/ui/input.hpp>

#include <algorithm>
#include <limits>
#include <utility>

#include "ui/controls/panel_support.hpp"
#include "ui/input_internal.hpp"

namespace jewel {

namespace {

constexpr float kUnbounded = std::numeric_limits<float>::infinity();

} // namespace

List::List(Dispatcher& dispatcher) : Panel(dispatcher) {}

List::~List() = default;

List& List::spacing(float value) {
    // 夹取在写键之前：否则越界的值会被写入撑掉，键却报告"变了"。
    return static_cast<List&>(setProperty(SpacingKey, (std::max)(value, 0.0f)));
}

void List::writeSpacing(float value) {
    if (spacing_ == value) {
        return;
    }
    spacing_ = value;
    invalidateMeasure();
}

List& List::separators(bool value) {
    return static_cast<List&>(setProperty(SeparatorsKey, value));
}

void List::writeSeparators(bool value) {
    if (separators_ == value) {
        return;
    }
    separators_ = value;
    // 分隔线占高度，开关它既改测量也改绘制。
    invalidateMeasure();
}

style::ListView List::view() const {
    return style::ListView{
        .theme = theme(),
        .bounds = localBounds(),
        .dpiScale = dpiScale(),
    };
}

float List::separatorThickness() const {
    if (!separators_) {
        return 0.0f;
    }
    return (std::max)(visual_->separatorThickness(view()), 0.0f);
}

Size List::measure(Size availableSize) {
    const Size inner = contentConstraint(availableSize);
    // 主轴不设上限：容器不挤压子控件，放不下就交给外层的滚动视口。
    const Size childConstraint{inner.width, kUnbounded};
    float total = 0.0f;
    float cross = 0.0f;
    std::size_t visible = 0;
    for (const Ref<Widget>& child : children()) {
        if (!child->participatesInLayout()) {
            continue;
        }
        detail::measureWidget(*child, childConstraint);
        const Size outer = detail::outerSize(*child);
        total += detail::finiteExtent(outer.height);
        cross = detail::finiteMax(detail::finiteExtent(outer.width), cross);
        ++visible;
    }
    if (visible > 1) {
        const float between = spacing_ + separatorThickness();
        total += between * static_cast<float>(visible - 1);
    }
    return Size{cross, total};
}

void List::arrange(Rect finalRect) {
    (void)finalRect;
    const Rect content = contentSlot();
    const float thickness = separatorThickness();
    std::vector<Rect> gaps;
    float offset = 0.0f;
    std::size_t placed = 0;
    for (const Ref<Widget>& child : children()) {
        if (!child->participatesInLayout()) {
            continue;
        }
        const Size outer = detail::outerSize(*child);
        if (placed > 0) {
            // 分隔带夹在间距之内：先走间距，再走带子，下一条从带子下方开始。
            const Rect gap{content.x, content.y + offset + spacing_, content.width, thickness};
            offset += spacing_ + thickness;
            if (thickness > 0.0f) {
                gaps.push_back(gap);
            }
        }
        // 横轴给整条内容盒，子控件自己的对齐与拉伸决定它怎么填。
        detail::arrangeWidget(*child,
                              Rect{content.x, content.y + offset, content.width,
                                   detail::finiteExtent(outer.height)});
        offset += detail::finiteExtent(outer.height);
        ++placed;
    }
    // 分隔线的位置来自排列结果，因此带子一变就得重录显示列表：控件自身的尺寸与
    // 排列版本都可能没变（例如子控件变高、列表本身没变高）。
    if (gaps != gaps_) {
        gaps_ = std::move(gaps);
        invalidatePaint();
    }
}

void List::paint(PaintContext& context) {
    for (const Rect& gap : gaps_) {
        visual_->paintSeparator(context, view(), gap);
    }
}

bool List::contains(const Widget& candidate) const {
    for (const Widget* node = &candidate; node != nullptr; node = node->parent()) {
        if (node == this) {
            return true;
        }
    }
    return false;
}

void List::collectFocusOrder(Widget& parent, std::vector<Ref<Widget>>& order) const {
    for (const Ref<Widget>& child : parent.children()) {
        if (child == nullptr || !child->isVisible()) {
            continue;
        }
        // 可聚焦本身就意味着"可见、启用、在 Tab 序列里"，因此这里只认 `Control`。
        if (auto* control = dynamic_cast<Control*>(child.get());
            control != nullptr && control->isFocusable() && control->isEnabled()) {
            order.push_back(child);
        }
        collectFocusOrder(*child, order);
    }
}

void List::onKeyEvent(KeyEventArgs& args) {
    if (args.action != KeyAction::Down || args.handled) {
        return;
    }
    // Capture 阶段只是路过；真正决定"这一下归谁"的是 Target/Bubble。
    if (args.phase != RoutingPhase::Target && args.phase != RoutingPhase::Bubble) {
        return;
    }
    // 焦点只有一个主人：问到这一棵树的输入路由器，再让它移焦点。
    InputRouter* router = detail::InputAccess::router(*this);
    if (router == nullptr) {
        return;
    }
    FocusManager& focus = router->focus();
    Widget* current = focus.focused();
    // 焦点不在列表里就不动手：这一下可能属于页面别处。
    if (current == nullptr || !contains(*current)) {
        return;
    }
    std::vector<Ref<Widget>> order;
    collectFocusOrder(*this, order);
    if (order.empty()) {
        return;
    }
    const auto found = std::find_if(order.begin(), order.end(), [current](const Ref<Widget>& entry) {
        return entry.get() == current;
    });
    const std::size_t index =
        found == order.end() ? 0 : static_cast<std::size_t>(found - order.begin());
    std::size_t target = index;
    switch (args.code) {
    case KeyCode::Up:
        // 已经在第一项：不处理，事件继续往上冒（外层滚动视口还能滚）。
        if (index == 0) {
            return;
        }
        target = index - 1;
        break;
    case KeyCode::Down:
        if (index + 1 >= order.size()) {
            return;
        }
        target = index + 1;
        break;
    case KeyCode::Home:
        target = 0;
        break;
    case KeyCode::End:
        target = order.size() - 1;
        break;
    default:
        return;
    }
    if (order[target].get() == current) {
        return;
    }
    args.handled = focus.focus(*order[target]);
}

void List::collectProperties(std::vector<PropertyEntry>& properties) const {
    Widget::collectProperties(properties);
    addProperty(properties, SpacingKey, spacing_);
    addProperty(properties, SeparatorsKey, separators_);
}

} // namespace jewel
