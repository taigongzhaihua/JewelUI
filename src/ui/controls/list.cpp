#include <jewel/ui/controls/list.hpp>

#include <jewel/ui/controls/list_item.hpp>
#include <jewel/ui/command.hpp>

#include <algorithm>
#include <utility>

#include "ui/input_internal.hpp"

namespace jewel {

namespace {

// 按视觉顺序收集可见、可用且可聚焦的后代：方向键漫游的候选。
void collectFocusOrder(Widget& parent, std::vector<Ref<Widget>>& order) {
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

// `candidate` 是不是 `root` 的后代（含自身）。
bool contains(const Widget& root, const Widget& candidate) {
    for (const Widget* node = &candidate; node != nullptr; node = node->parent()) {
        if (node == &root) {
            return true;
        }
    }
    return false;
}

} // namespace

List::List(Dispatcher& dispatcher) : Repeat(dispatcher) {}

List& List::selectionMode(SelectionMode value) {
    setProperty(SelectionModeProperty, value);
    return *this;
}

void List::writeSelectionMode(SelectionMode value) {
    if (selectionMode_ == value) {
        return;
    }
    selectionMode_ = value;
    // 换成 `None` 或 `Single` 可能要把多出来的选中项丢掉：交给写选中集合那条路统一处理。
    if (selectionMode_ == SelectionMode::None && !selectedIndices_.empty()) {
        writeSelectedIndices({});
        return;
    }
    if (selectionMode_ == SelectionMode::Single && selectedIndices_.size() > 1) {
        writeSelectedIndices({selectedIndices_.front()});
        return;
    }
    invalidate();
}

List& List::selectedIndex(int value) {
    if (value < 0) {
        return selectedIndices({});
    }
    return selectedIndices({static_cast<std::size_t>(value)});
}

List& List::selectedIndices(std::vector<std::size_t> value) {
    setProperty(SelectedIndicesProperty, std::move(value));
    return *this;
}

void List::writeSelectedIndices(std::vector<std::size_t> value) {
    // 集合语义：去重、升序。比较之前先规整，否则"同样的选中集合、不同顺序"会被当成变更。
    std::sort(value.begin(), value.end());
    value.erase(std::unique(value.begin(), value.end()), value.end());
    if (selectedIndices_ == value) {
        return;
    }
    selectedIndices_ = std::move(value);
    // 选中只改行内的绘制，不改几何；但行元素是由 `build()` 产出的，所以要重建一次。
    invalidate();
}

bool List::isSelected(std::size_t index) const {
    return std::binary_search(selectedIndices_.begin(), selectedIndices_.end(), index);
}

List& List::onActivated(ActivateHandler handler) {
    setProperty(ActivatedProperty, std::move(handler));
    return *this;
}

void List::writeActivated(ActivateHandler value) {
    // 身份比较：同一份处理器的副本不算变更（属性写入路径每趟协调都会走到这里）。
    if (activated_ == value) {
        return;
    }
    // 行上注入的是"调 `activate()`"而不是处理器本身，`activate()` 读的是当下的成员，
    // 因此换处理器不必重建行——只有"原来不需要命令、现在需要"才要补一次。
    const bool rowsHadCommand = selectionMode_ != SelectionMode::None || activated_;
    activated_ = std::move(value);
    if (selectionMode_ == SelectionMode::None && !rowsHadCommand) {
        invalidate();
    }
}

void List::activate(std::size_t index) {
    if (selectionMode_ != SelectionMode::None) {
        if (selectionMode_ == SelectionMode::Single) {
            selectedIndex(static_cast<int>(index));
        } else {
            std::vector<std::size_t> next = selectedIndices_;
            const auto found = std::lower_bound(next.begin(), next.end(), index);
            if (found != next.end() && *found == index) {
                next.erase(found);
            } else {
                next.insert(found, index);
            }
            selectedIndices(std::move(next));
        }
    }
    activated_(index);
}

List& List::source(ItemsSource value) {
    Repeat::source(std::move(value));
    return *this;
}

List& List::itemsLayout(ItemsLayout value) {
    Repeat::itemsLayout(value);
    return *this;
}

List& List::axis(StackAxis value) {
    Repeat::axis(value);
    return *this;
}

List& List::spacing(float value) {
    Repeat::spacing(value);
    return *this;
}

List& List::itemExtent(float value) {
    Repeat::itemExtent(value);
    return *this;
}

List& List::estimatedItemExtent(float value) {
    Repeat::estimatedItemExtent(value);
    return *this;
}

List& List::overscan(std::size_t value) {
    Repeat::overscan(value);
    return *this;
}

Element List::decorateRow(Element row, std::size_t index) {
    if (!row.isValid()) {
        return row;
    }
    if (row.type() != ListItem::typeTag()) {
        // 任意元素都能当列表行：套上整行自定义正文的列表项外壳，选中、激活、漫游与
        // 分隔线因此对所有行类型一视同仁。原行的键留给外壳，协调器仍能按 key 复用。
        const std::string key(row.key());
        ListItem wrapper;
        row = Element(wrapper.body(std::move(row)));
        if (!key.empty()) {
            row = row.withKey(key);
        }
    }
    const bool hasNext = index + 1 < source().count();
    row = row.withProperty(ListItem::ShowDividerProperty, hasNext)
              .withProperty(ListItem::SelectedProperty, isSelected(index));
    // 行的激活归列表：点击/空格/回车都回到 `activate(index)`。
    if (selectionMode_ != SelectionMode::None || activated_) {
        row = row.withCommand(Command([this, index] { activate(index); }));
    }
    return row;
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
    if (current == nullptr || !contains(*this, *current)) {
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
        // 已经在第一行：不处理，事件继续往上冒（外层滚动视口还能滚）。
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
    Repeat::collectProperties(properties);
    addProperty(properties, SelectionModeProperty, selectionMode_);
    addProperty(properties, SelectedIndicesProperty, selectedIndices_);
    addProperty(properties, ActivatedProperty, activated_);
}

} // namespace jewel
