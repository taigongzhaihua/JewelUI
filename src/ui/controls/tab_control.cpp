#include <jewel/ui/controls/tab_control.hpp>

#include <jewel/animation/animated_value.hpp>
#include <jewel/animation/tween.hpp>
#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/style/color_role.hpp>
#include <jewel/ui/control_paint.hpp>
#include <jewel/ui/controls/divider.hpp>
#include <jewel/ui/controls/grid.hpp>
#include <jewel/ui/controls/stack.hpp>
#include <jewel/ui/controls/tab_item.hpp>
#include <jewel/ui/templates/control_template.hpp>
#include <jewel/ui/templates/template_part.hpp>

#include <algorithm>
#include <optional>
#include <utility>
#include <vector>

#include "ui/input_internal.hpp"
#include "ui/page_host.hpp"
#include "ui/templates/template_instantiation.hpp"
#include "ui/widget_internal.hpp"

namespace jewel {
namespace {

constexpr std::string_view kIndicatorPart = "PART_TabIndicator";

// 标签条上的选中指示条：由 TabControl 单独持有，从当前标签的矩形平滑滑到新标签的
// 矩形（x 与宽度一起过渡），而不是每个 TabItem 自己画一条瞬间出现/消失的线。
class TabIndicatorLayer final : public Control {
public:
    TabIndicatorLayer() { init(); }
    explicit TabIndicatorLayer(Dispatcher& dispatcher) : Control(dispatcher) { init(); }

    static TypeId typeTag() noexcept { return typeIdOf<TabIndicatorLayer>(); }
    TypeId typeId() const noexcept override { return typeTag(); }
    JEWEL_INSTANCE_FACTORY(TabIndicatorLayer)

    void setTarget(float x, float width) {
        if (!(width > 0.0f)) {
            targetX_ = 0.0f;
            targetWidth_ = 0.0f;
            initialized_ = false;
            x_.set(0.0f);
            width_.set(0.0f);
            return;
        }
        if (!initialized_) {
            initialized_ = true;
            targetX_ = x;
            targetWidth_ = width;
            x_.set(x);
            width_.set(width);
            return;
        }
        if (x == targetX_ && width == targetWidth_) {
            return;
        }
        targetX_ = x;
        targetWidth_ = width;
        const detail::AnimMotion motion =
            detail::motionOf(theme(), style::MotionToken::EmphasizedDecelerate);
        visualHost().animateVisual(anim::tween(x_, x, motion.duration, motion.easing));
        visualHost().animateVisual(anim::tween(width_, width, motion.duration, motion.easing));
    }

protected:
    void paint(PaintContext& context) override {
        const float width = width_.get();
        if (!(width > 0.0f) || localBounds().height <= 0.0f) {
            return;
        }
        const Rect bounds = localBounds();
        const float height = (std::min)(kIndicatorHeight, bounds.height);
        const Rect bar{x_.get(), bounds.y + bounds.height - height, width, height};
        context.drawShape(
            rectShape(bar, CornerRadii::uniform(1.5f), CornerSmoothing{}),
            SolidBrush{theme().color(style::ColorRole::Primary)});
    }

private:
    static constexpr float kIndicatorHeight = 3.0f;

    void init() {
        focusable(false);
        hitTestVisible(false);
    }

    anim::AnimatedValue<float> x_ = visualHost().createAnimatedValue(0.0f);
    anim::AnimatedValue<float> width_ = visualHost().createAnimatedValue(0.0f);
    float targetX_ = 0.0f;
    float targetWidth_ = 0.0f;
    bool initialized_ = false;
};

} // namespace

class TabControl::Impl {
public:
    struct ItemSlot {
        TabItem* item = nullptr;
        std::size_t slot = PageHost::kNoSlot;
        Element page;
    };

    void ensureParts(TabControl& self) {
        if (pageHost != nullptr || !self.isAttached()) {
            return;
        }
        detail::TemplateAccess::applyTemplate(self);
    }

    int chooseEnabled(int requested) const {
        const int count = static_cast<int>(slots.size());
        if (count == 0) {
            return -1;
        }
        const int start = std::clamp(requested, 0, count - 1);
        for (int offset = 0; offset < count; ++offset) {
            const int forward = start + offset;
            if (forward < count && slots[static_cast<std::size_t>(forward)].item->isEnabled()) {
                return forward;
            }
            const int backward = start - offset;
            if (offset > 0 && backward >= 0 &&
                slots[static_cast<std::size_t>(backward)].item->isEnabled()) {
                return backward;
            }
        }
        return -1;
    }

    int indexOf(const TabItem* item) const {
        for (std::size_t index = 0; index < slots.size(); ++index) {
            if (slots[index].item == item) {
                return static_cast<int>(index);
            }
        }
        return -1;
    }

    void applySelection(TabControl& self) {
        for (std::size_t index = 0; index < slots.size(); ++index) {
            const bool selected = static_cast<int>(index) == self.selectedIndex_;
            slots[index].item->selected(selected);
            slots[index].item->focusable(selected);
        }
        if (pageHost == nullptr) {
            return;
        }
        if (self.selectedIndex_ >= 0 && self.selectedIndex_ < static_cast<int>(slots.size())) {
            pageHost->activate(slots[static_cast<std::size_t>(self.selectedIndex_)].slot);
        } else {
            pageHost->activate(PageHost::kNoSlot);
        }
    }

    void syncItems(TabControl& self) {
        ensureParts(self);
        std::vector<TabItem*> current;
        if (itemsHost != nullptr) {
            for (const Ref<Widget>& child : itemsHost->children()) {
                if (auto* item = dynamic_cast<TabItem*>(child.get()); item != nullptr) {
                    current.push_back(item);
                }
            }
        }

        std::vector<ItemSlot> next;
        next.reserve(current.size());
        for (TabItem* item : current) {
            const auto found = std::find_if(slots.begin(), slots.end(),
                                            [item](const ItemSlot& entry) {
                                                return entry.item == item;
                                            });
            if (found != slots.end()) {
                if (!(found->page == item->page())) {
                    found->page = item->page();
                    if (pageHost != nullptr && found->slot != PageHost::kNoSlot) {
                        pageHost->updateSlot(found->slot, found->page);
                    }
                }
                next.push_back(*found);
                found->item = nullptr;
            } else {
                ItemSlot entry;
                entry.item = item;
                entry.page = item->page();
                if (pageHost != nullptr) {
                    entry.slot = pageHost->createSlot(entry.page);
                }
                next.push_back(entry);
            }
        }
        for (const ItemSlot& stale : slots) {
            if (stale.item != nullptr && pageHost != nullptr &&
                stale.slot != PageHost::kNoSlot) {
                pageHost->releaseSlot(stale.slot);
            }
        }
        slots = std::move(next);

        if (pending.has_value()) {
            if (!slots.empty()) {
                self.selectedIndex_ = chooseEnabled(*pending);
                pending.reset();
            } else {
                self.selectedIndex_ = -1;
            }
        } else if (self.selectedIndex_ >= static_cast<int>(slots.size()) ||
                   self.selectedIndex_ < 0 ||
                   (self.selectedIndex_ >= 0 &&
                    !slots[static_cast<std::size_t>(self.selectedIndex_)].item->isEnabled())) {
            self.selectedIndex_ = chooseEnabled(self.selectedIndex_ < 0 ? 0 : self.selectedIndex_);
        }
        applySelection(self);
    }

    void focusItem(TabControl& self, int index) const {
        if (index < 0 || index >= static_cast<int>(slots.size())) {
            return;
        }
        if (InputRouter* router = detail::InputAccess::router(self); router != nullptr) {
            router->focus().focus(*slots[static_cast<std::size_t>(index)].item);
        }
    }

    void selectUser(TabControl& self, int index, bool moveFocus) {
        syncItems(self);
        if (index < 0 || index >= static_cast<int>(slots.size())) {
            return;
        }
        if (!slots[static_cast<std::size_t>(index)].item->isEnabled()) {
            return;
        }
        const bool changed = self.selectedIndex_ != index;
        if (changed) {
            self.selectedIndex_ = index;
            applySelection(self);
            self.invalidateMeasure();
            self.notifySelectedIndexChanged();
        }
        if (moveFocus) {
            focusItem(self, index);
        }
        if (changed) {
            // 回调可能重建整棵树，之后不再碰 `this`。
            SelectionHandler handler = self.selectionChanged_;
            if (handler) {
                handler(index);
            }
        }
    }

    int stepEnabled(int from, int step) const {
        const int count = static_cast<int>(slots.size());
        if (count == 0) {
            return -1;
        }
        int cursor = from;
        for (int guard = 0; guard < count; ++guard) {
            cursor = (cursor + step + count) % count;
            if (slots[static_cast<std::size_t>(cursor)].item->isEnabled()) {
                return cursor;
            }
        }
        return -1;
    }

    Widget* itemsHost = nullptr;
    PageHost* pageHost = nullptr;
    TabIndicatorLayer* indicator = nullptr;
    std::vector<ItemSlot> slots;
    std::optional<int> pending;
};

TabControl::TabControl() : impl_(std::make_unique<Impl>()) { focusable(false); }

TabControl::TabControl(Dispatcher& dispatcher)
    : Control(dispatcher), impl_(std::make_unique<Impl>()) {
    focusable(false);
}

TabControl::~TabControl() = default;

ControlTemplate TabControl::buildDefaultTemplate() const {
    // 标签条与指示条叠在同一个 Stack 里：Row 承载 TabItem 子项，指示条在上层平滑滑动。
    Element strip = Element(Row()).withPart(std::string(kItemsPart));
    Element indicator = Element(TabIndicatorLayer()).withPart(std::string(kIndicatorPart));
    Stack header;
    header.children({std::move(strip), std::move(indicator)});
    Element divider = Element(Divider());
    Element host = Element(PageHost()).withPart(std::string(kPageHostPart));

    Grid grid;
    grid.columns({GridLength::star()});
    grid.rows({GridLength::automatic(), GridLength::automatic(), GridLength::star()});
    grid.children({
        Grid::cell(Element(header), 0, 0),
        Grid::cell(std::move(divider), 1, 0),
        Grid::cell(std::move(host), 2, 0),
    });

    ControlTemplate tmpl{Element(grid)};
    tmpl.part(std::string(kItemsPart), Row::typeTag());
    tmpl.part(std::string(kIndicatorPart), TabIndicatorLayer::typeTag(), /*required=*/false);
    tmpl.part(std::string(kPageHostPart), PageHost::typeTag());
    return tmpl;
}

void TabControl::onApplyTemplate() {
    impl_->itemsHost = part<Widget>(kItemsPart);
    impl_->pageHost = part<PageHost>(kPageHostPart);
    impl_->indicator = part<TabIndicatorLayer>(kIndicatorPart);
    // 新模板带来新的部件：旧槽随旧页面承载件销毁，重新扫描标签项再建槽。
    impl_->slots.clear();
}

void TabControl::ensureSynced() {
    impl_->ensureParts(*this);
    impl_->syncItems(*this);
}

int TabControl::selectedIndex() const {
    const_cast<TabControl*>(this)->ensureSynced();
    return selectedIndex_;
}

TabControl& TabControl::selectedIndex(int value) {
    setProperty(SelectedIndexKey, value);
    return *this;
}

void TabControl::writeSelectedIndex(int value) {
    impl_->ensureParts(*this);
    impl_->syncItems(*this);
    if (impl_->slots.empty()) {
        // 标签还没挂上（声明式属性先于子项协调到达）：记下请求，等子项出现时再选。
        impl_->pending = value;
        return;
    }
    impl_->pending.reset();
    const int target = impl_->chooseEnabled(value);
    if (target == selectedIndex_) {
        return;
    }
    selectedIndex_ = target;
    impl_->applySelection(*this);
    invalidateMeasure();
}

TabItem* TabControl::selectedItem() const {
    const_cast<TabControl*>(this)->ensureSynced();
    if (selectedIndex_ < 0 || selectedIndex_ >= static_cast<int>(impl_->slots.size())) {
        return nullptr;
    }
    return impl_->slots[static_cast<std::size_t>(selectedIndex_)].item;
}

std::size_t TabControl::itemCount() const {
    const_cast<TabControl*>(this)->ensureSynced();
    return impl_->slots.size();
}

TabItem* TabControl::itemAt(std::size_t index) const {
    const_cast<TabControl*>(this)->ensureSynced();
    if (index >= impl_->slots.size()) {
        return nullptr;
    }
    return impl_->slots[index].item;
}

TabControl& TabControl::onSelectionChanged(SelectionHandler handler) {
    selectionChanged_ = std::move(handler);
    return *this;
}

void TabControl::notifySelectedIndexChanged() { notifyPropertyChanged(SelectedIndexKey); }

void TabControl::onKeyEvent(KeyEventArgs& args) {
    if (!isEnabled() || args.action != KeyAction::Down || args.handled) {
        return;
    }
    if (args.phase != RoutingPhase::Target && args.phase != RoutingPhase::Bubble) {
        return;
    }
    auto* source = dynamic_cast<TabItem*>(args.source);
    if (source == nullptr) {
        return;
    }
    ensureSynced();
    const int current = impl_->indexOf(source);
    if (current < 0) {
        return;
    }
    switch (args.code) {
    case KeyCode::Left:
    case KeyCode::Up: {
        const int target = impl_->stepEnabled(current, -1);
        if (target >= 0) {
            args.handled = true;
            impl_->selectUser(*this, target, true);
        }
        return;
    }
    case KeyCode::Right:
    case KeyCode::Down: {
        const int target = impl_->stepEnabled(current, 1);
        if (target >= 0) {
            args.handled = true;
            impl_->selectUser(*this, target, true);
        }
        return;
    }
    case KeyCode::Home:
        if (const int target = impl_->chooseEnabled(0); target >= 0) {
            args.handled = true;
            impl_->selectUser(*this, target, true);
        }
        return;
    case KeyCode::End:
        if (const int target = impl_->chooseEnabled(static_cast<int>(impl_->slots.size()) - 1);
            target >= 0) {
            args.handled = true;
            impl_->selectUser(*this, target, true);
        }
        return;
    case KeyCode::Enter:
    case KeyCode::Space:
        args.handled = true;
        impl_->selectUser(*this, current, true);
        return;
    default:
        return;
    }
}

void TabControl::onPointerEvent(PointerEventArgs& args) {
    if (!isEnabled() || args.handled || args.phase != RoutingPhase::Bubble) {
        return;
    }
    if (args.action != PointerAction::Down || args.button != PointerButton::Left) {
        return;
    }
    auto* source = dynamic_cast<TabItem*>(args.source);
    if (source == nullptr) {
        return;
    }
    ensureSynced();
    const int index = impl_->indexOf(source);
    if (index < 0) {
        return;
    }
    args.handled = true;
    // 指针切换只改选中，不把键盘焦点交给标签（键盘用 Tab 进来才有焦点环）。
    impl_->selectUser(*this, index, /*moveFocus=*/false);
}

Size TabControl::measure(Size availableSize) {
    ensureSynced();
    const Size inner = contentConstraint(availableSize);
    Size desired;
    for (const Ref<Widget>& child : children()) {
        const Size size = detail::measureWidget(*child, inner);
        desired.width = (std::max)(desired.width, size.width);
        desired.height = (std::max)(desired.height, size.height);
    }
    return desired;
}

void TabControl::arrange(Rect finalRect) {
    (void)finalRect;
    ensureSynced();
    const Rect content = contentSlot();
    for (const Ref<Widget>& child : children()) {
        detail::arrangeWidget(*child, content);
    }
    if (impl_->indicator != nullptr) {
        if (selectedIndex_ >= 0 && selectedIndex_ < static_cast<int>(impl_->slots.size())) {
            TabItem* item = impl_->slots[static_cast<std::size_t>(selectedIndex_)].item;
            const Rect itemRect = item->boundsInRoot();
            const Rect layerRect = impl_->indicator->boundsInRoot();
            impl_->indicator->setTarget(itemRect.x - layerRect.x, itemRect.width);
        } else {
            impl_->indicator->setTarget(0.0f, 0.0f);
        }
    }
}

void TabControl::collectProperties(std::vector<PropertyEntry>& properties) const {
    Control::collectProperties(properties);
    addProperty(properties, SelectedIndexKey, selectedIndex_);
}

void TabControl::applyCommand(const Command& command) {
    if (!command) {
        return;
    }
    onSelectionChanged([command](int) { command(); });
}

} // namespace jewel
