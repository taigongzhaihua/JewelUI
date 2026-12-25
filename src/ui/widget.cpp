#include <jewel/graphics/box_shape.hpp>
#include <jewel/ui/properties.hpp>
#include <jewel/ui/property_descriptor.hpp>
#include <jewel/ui/widget.hpp>
#include <jewel/ui/control.hpp>
#include <jewel/ui/window.hpp>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <limits>
#include <utility>

#include "ui/element_internal.hpp"
#include "ui/layout_data.hpp"
#include "ui/paint_internal.hpp"
#include "ui/property_snapshot.hpp"
#include "ui/templates/template_instantiation.hpp"
#include "ui/widget_internal.hpp"

namespace jewel {

namespace detail {

class PropertyObserverList final : public SubscriptionSource {
public:
    std::uint64_t add(const PropertyDescriptorBase& key, std::function<void(const Widget&)> observer);
    void notify(const PropertyDescriptorBase& key, const Widget& widget) const;
    void removeSubscription(std::uint64_t id) noexcept override;

private:
    struct Entry {
        std::uint64_t id;
        const PropertyDescriptorBase* key;
        std::function<void(const Widget&)> observer;
    };
    std::vector<Entry> entries_;
    std::uint64_t nextId_ = 1;
};

} // namespace detail

struct Widget::BindingRevision {
    const void* declaration = nullptr;
    std::atomic<std::uint64_t> version{0};
    bool refreshing = false;
};

namespace {

// 应用最小/最大约束；最大值为非正表示不限制。
float clampExtent(float value, float minimum, float maximum) {
    float result = std::isfinite(value) ? value : 0.0f;
    result = std::max(result, minimum);
    if (maximum > 0.0f) {
        result = std::min(result, maximum);
    }
    return std::max(result, 0.0f);
}

// 控件的进程内唯一标识：场景缓存用它排除"控件销毁后地址被复用"造成的误命中。
std::uint64_t nextUniqueId() {
    static std::atomic<std::uint64_t> counter{1};
    return counter.fetch_add(1, std::memory_order_relaxed);
}

} // namespace

Widget::Widget(Dispatcher& dispatcher) : DispatcherObject(dispatcher), uniqueId_(nextUniqueId()) {}

Widget::~Widget() {
    // Children may outlive the parent when someone else holds a reference; their
    // back pointer has to be cleared before this object goes away.
    for (const Ref<Widget>& child : children_) {
        child->parent_ = nullptr;
    }
}

Widget& Widget::visibility(Visibility value) {
    return setProperty(VisibilityProperty, value);
}

Widget& Widget::visible(bool value) {
    return visibility(value ? Visibility::Visible : Visibility::Collapsed);
}

void Widget::writeVisibility(Visibility value) {
    if (visibility_ == value) {
        return;
    }
    const bool laidOutBefore = participatesInLayout();
    visibility_ = value;
    if (laidOutBefore != participatesInLayout()) {
        // 只有 Collapsed 的进出会改变父控件分配的空间。
        invalidateMeasure();
    } else {
        // Visible 与 Hidden 之间：位置照旧，只是画不画。
        invalidateVisual();
    }
}

Widget& Widget::opacity(float value) {
    // Clamping happens before the key compares, otherwise an out-of-range value would
    // report a change the writer then discards.
    return setProperty(OpacityProperty, std::clamp(value, 0.0f, 1.0f));
}

void Widget::writeOpacity(float value) {
    const float clamped = std::clamp(value, 0.0f, 1.0f);
    if (opacity_ == clamped) {
        return;
    }
    opacity_ = clamped;
    invalidateVisual();
}

Widget& Widget::blur(float value) {
    return setProperty(BlurProperty, value);
}

void Widget::writeBlur(float value) {
    const float clamped = std::max(value, 0.0f);
    if (blurRadius_ == clamped) {
        return;
    }
    blurRadius_ = clamped;
    invalidateVisual();
}

Widget& Widget::transform(Transform2D value) {
    return setProperty(TransformProperty, value);
}

void Widget::writeTransform(Transform2D value) {
    if (transform_ == value) {
        return;
    }
    transform_ = value;
    invalidateVisual();
}

Widget& Widget::transformOrigin(TransformOrigin value) {
    return setProperty(TransformOriginProperty, value);
}

void Widget::writeTransformOrigin(TransformOrigin value) {
    if (transformOrigin_ == value) {
        return;
    }
    transformOrigin_ = value;
    invalidateVisual();
}

Widget& Widget::clipToBounds(bool value) {
    return setProperty(ClipToBoundsProperty, value);
}

void Widget::writeClipToBounds(bool value) {
    if (clipToBounds_ == value) {
        return;
    }
    clipToBounds_ = value;
    invalidateVisual();
}

Widget& Widget::clip(Shape value) {
    return setProperty(ClipProperty, std::move(value));
}

void Widget::writeClip(Shape value) {
    clip_ = std::move(value);
    invalidateVisual();
}

Widget& Widget::hitTestShape(Shape value) {
    return setProperty(HitTestShapeProperty, std::move(value));
}

void Widget::writeHitTestShape(Shape value) {
    hitTestShape_ = std::move(value);
    ++propertyVersion_;
}

Widget& Widget::hitTestVisible(bool value) {
    return setProperty(HitTestVisibleProperty, value);
}

void Widget::writeHitTestVisible(bool value) {
    if (hitTestVisible_ == value) {
        return;
    }
    hitTestVisible_ = value;
    ++propertyVersion_;
}

Widget& Widget::cursor(CursorShape value) { return setProperty(CursorProperty, value); }

void Widget::writeCursor(CursorShape value) {
    if (cursor_ == value) {
        return;
    }
    cursor_ = value;
    ++propertyVersion_;
}

CursorShape Widget::effectiveCursor() const noexcept {
    for (const Widget* node = this; node != nullptr; node = node->parent_) {
        if (node->cursor_ != CursorShape::Default) {
            return node->cursor_;
        }
    }
    return CursorShape::Arrow;
}

Widget& Widget::margin(Thickness value) {
    return setProperty(MarginProperty, value);
}

void Widget::writeMargin(Thickness value) {
    if (margin_ == value) {
        return;
    }
    margin_ = value;
    invalidateMeasure();
}

Widget& Widget::padding(Thickness value) {
    return setProperty(PaddingProperty, value);
}

void Widget::writePadding(Thickness value) {
    if (padding_ == value) {
        return;
    }
    padding_ = value;
    invalidateMeasure();
}

Widget& Widget::horizontalAlignment(HorizontalAlignment value) {
    return setProperty(HorizontalAlignmentProperty, value);
}

void Widget::writeHorizontalAlignment(HorizontalAlignment value) {
    if (horizontalAlignment_ == value) {
        return;
    }
    horizontalAlignment_ = value;
    invalidateMeasure();
}

Widget& Widget::verticalAlignment(VerticalAlignment value) {
    return setProperty(VerticalAlignmentProperty, value);
}

void Widget::writeVerticalAlignment(VerticalAlignment value) {
    if (verticalAlignment_ == value) {
        return;
    }
    verticalAlignment_ = value;
    invalidateMeasure();
}

Widget& Widget::minWidth(float value) {
    return setProperty(MinWidthProperty, std::max(value, 0.0f));
}

void Widget::writeMinWidth(float value) {
    const float clamped = std::max(value, 0.0f);
    if (minWidth_ == clamped) {
        return;
    }
    minWidth_ = clamped;
    invalidateMeasure();
}

Widget& Widget::maxWidth(float value) {
    return setProperty(MaxWidthProperty, std::max(value, 0.0f));
}

void Widget::writeMaxWidth(float value) {
    const float clamped = std::max(value, 0.0f);
    if (maxWidth_ == clamped) {
        return;
    }
    maxWidth_ = clamped;
    invalidateMeasure();
}

Widget& Widget::minHeight(float value) {
    return setProperty(MinHeightProperty, std::max(value, 0.0f));
}

void Widget::writeMinHeight(float value) {
    const float clamped = std::max(value, 0.0f);
    if (minHeight_ == clamped) {
        return;
    }
    minHeight_ = clamped;
    invalidateMeasure();
}

Widget& Widget::maxHeight(float value) {
    return setProperty(MaxHeightProperty, std::max(value, 0.0f));
}

void Widget::writeMaxHeight(float value) {
    const float clamped = std::max(value, 0.0f);
    if (maxHeight_ == clamped) {
        return;
    }
    maxHeight_ = clamped;
    invalidateMeasure();
}

Widget& Widget::key(std::string_view value) {
    if (key_ == value) {
        return *this;
    }
    key_.assign(value);
    ++propertyVersion_;
    return *this;
}

Widget& Widget::tag(std::any value) {
    tag_ = std::move(value);
    ++propertyVersion_;
    return *this;
}

Widget& Widget::zIndex(int value) {
    return setProperty(ZIndexProperty, value);
}

Widget& Widget::tooltip(std::string value) {
    return setProperty(TooltipProperty, std::move(value));
}

void Widget::writeTooltip(std::string value) {
    // 提示条在自己的窗口里画，因此这里不失效任何通道：下一次悬停自然读到新文字。
    tooltip_ = std::move(value);
}

Widget& Widget::flyout(Ref<Widget> content) {
    return setProperty(FlyoutProperty, std::move(content));
}

Widget& Widget::flyoutPlacement(PopupPlacement value) {
    return setProperty(FlyoutPlacementProperty, value);
}

Widget& Widget::contextMenu(Ref<Widget> content) {
    return setProperty(ContextMenuProperty, std::move(content));
}

void Widget::writeFlyout(Ref<Widget> value) { flyout_ = std::move(value); }

void Widget::writeFlyoutPlacement(PopupPlacement value) { flyoutPlacement_ = value; }

void Widget::writeContextMenu(Ref<Widget> value) { contextMenu_ = std::move(value); }

void Widget::onActivated() {
    if (flyoutForOpening() != nullptr) {
        showFlyout();
    }
}

Ref<Widget> Widget::flyoutForOpening() { return flyout_; }

void Widget::onFlyoutChanged(bool open) { (void)open; }

Ref<Widget> Widget::contextMenuForOpening() { return contextMenu_; }

void Widget::showFlyout() {
    if (Window* window = rootWindow(); window != nullptr) {
        window->showFlyout(*this);
    }
}

void Widget::showContextMenu() {
    if (Window* window = rootWindow(); window != nullptr) {
        window->showContextMenu(*this);
    }
}

void Widget::hideFlyout() {
    if (Window* window = rootWindow(); window != nullptr) {
        window->hideFlyout();
    }
}

void Widget::writeZIndex(int value) {
    if (zIndex_ == value) {
        return;
    }
    zIndex_ = value;
    // Reordering changes where a widget sits, not what it draws: its cached
    // display list stays valid, so this only moves the compositor channel.
    invalidateVisual();
}

Widget* Widget::parent() const noexcept {
    return parent_;
}

void Widget::markMeasureDirty() {
    ++measureVersion_;
    measureDirty_ = true;
    // A new size means the arrange and paint passes have to rerun as well; only the
    // measure version moves, so a layout pass can still tell the channels apart.
    arrangeDirty_ = true;
    paintDirty_ = true;
}

void Widget::invalidateMeasure() {
    markMeasureDirty();
    propagateInvalidation(LayoutChange::Measure);
}

void Widget::invalidateArrange() {
    ++arrangeVersion_;
    arrangeDirty_ = true;
    paintDirty_ = true;
    propagateInvalidation(LayoutChange::Arrange);
}

void Widget::invalidatePaint() {
    ++paintVersion_;
    paintDirty_ = true;
    propagateInvalidation(LayoutChange::None);
}

void Widget::invalidateVisual() {
    ++visualVersion_;
    propagateInvalidation(LayoutChange::None);
}

namespace {

// 分离或未配置控件报告的主题：当前设计包的浅色方案。整个进程共用一份快照，
// 因此 `theme()` 可以返回引用。
const Theme& defaultTheme() {
    static const Theme theme = Theme::light();
    return theme;
}

} // namespace

const Theme& Widget::theme() const noexcept {
    for (const Widget* node = this; node != nullptr; node = node->parent_) {
        if (node->theme_) {
            return *node->theme_;
        }
    }
    return defaultTheme();
}

Widget& Widget::theme(Theme value) {
    if (theme_ && *theme_ == value) {
        return *this;
    }
    theme_ = std::move(value);
    invalidateThemeTree();
    propagateInvalidation(LayoutChange::Measure);
    return *this;
}

void Widget::invalidateThemeTree() {
    // 主题可同时改变字体和颜色；即使布局尺寸不变，也必须重新录制显示列表。
    markMeasureDirty();
    ++paintVersion_;
    for (const Ref<Widget>& child : children_) {
        if (child->theme_) {
            continue;
        }
        ++child->propertyVersion_;
        ++child->subtreeStamp_;
        for (Widget* node = child.get(); node != nullptr; node = node->parent_) {
            ++node->contentStamp_;
        }
        child->invalidateThemeTree();
    }
}

void Widget::propagateInvalidation(LayoutChange layout) {
    ++propertyVersion_;
    ++subtreeStamp_;
    ++contentStamp_;
    // 祖先只更新子树标记和对应的布局脏位，不改变自身属性版本。
    Widget* node = this;
    while (node->parent_ != nullptr) {
        node = node->parent_;
        ++node->subtreeStamp_;
        ++node->contentStamp_;
        if (layout == LayoutChange::Measure) {
            node->measureDirty_ = true;
        } else if (layout == LayoutChange::Arrange) {
            node->arrangeDirty_ = true;
        }
    }
    node->frameRequested_ = true;
}

const void* Widget::attachedValue(const PropertyDescriptorBase& key) const noexcept {
    const auto found = std::ranges::find(attached_, &key, &PropertyEntry::key);
    return found == attached_.end() ? nullptr : found->value.get();
}

bool Widget::hasAttached(const PropertyDescriptorBase& property) const noexcept {
    return attachedValue(property) != nullptr;
}

void Widget::invalidateAttached(const PropertyDescriptorBase& key) {
    switch (key.invalidation()) {
    case Invalidation::None: ++propertyVersion_; break;
    case Invalidation::Visual: invalidateVisual(); break;
    case Invalidation::Paint: invalidatePaint(); break;
    case Invalidation::Measure: invalidateMeasure(); break;
    }
}

bool Widget::storeAttached(const PropertyDescriptorBase& key, std::shared_ptr<const void> value) {
    const auto found = std::ranges::find(attached_, &key, &PropertyEntry::key);
    if (found == attached_.end()) {
        attached_.push_back({&key, std::move(value), {}});
    } else {
        found->value = std::move(value);
    }
    invalidateAttached(key);
    return true;
}

Widget& Widget::clearAttached(const PropertyDescriptorBase& property) {
    const auto found = std::ranges::find(attached_, &property, &PropertyEntry::key);
    if (found != attached_.end()) {
        attached_.erase(found);
        invalidateAttached(property);
        notifyPropertyChanged(property);
    }
    return *this;
}

void Widget::setChildren(std::vector<Ref<Widget>> children) {
    setChildrenQuiet(std::move(children));
    invalidateMeasure();
}

void Widget::setChildrenQuiet(std::vector<Ref<Widget>> children) {
    std::vector<bool> newlyAttached(children.size(), false);
    for (std::size_t index = 0; index < children.size(); ++index) {
        const Ref<Widget>& child = children[index];
        newlyAttached[index] = child != nullptr && child->parent_ != this;
    }
    auto previous = std::move(children_);
    for (const Ref<Widget>& child : previous) {
        if (child->parent_ == this) {
            child->parent_ = nullptr;
        }
    }
    children_ = std::move(children);
    for (std::size_t index = 0; index < children_.size(); ++index) {
        const Ref<Widget>& child = children_[index];
        if (child == nullptr) {
            continue;
        }
        child->parent_ = this;
        if (newlyAttached[index] && !child->theme_) {
            // 脱离控件树的条目收不到主题切换：重新挂回时可能已换了继承主题，旧的
            // 显示列表和场景缓存片段都必须失效，否则颜色要等一次交互重绘才更新。
            ++child->propertyVersion_;
            ++child->subtreeStamp_;
            ++child->contentStamp_;
            child->invalidateThemeTree();
        }
    }
    // 先安装完整的父子链，再通知真正离开的节点。重排保留的节点仍指向本控件。
    for (const auto& child : previous) {
        if (!child->parent_) {
            child->setLoaded(false);
        }
    }
    // 回调可以修改子列表，不跨回调保存向量的引用或迭代器。
    for (std::size_t i = 0; loaded_ && i < children_.size(); ++i) {
        if (!children_[i]->loaded_) {
            const auto child = children_[i];
            child->setLoaded(true);
        }
    }
}

void Widget::setLoaded(bool value) {
    if (value && loaded_) {
        return;
    }
    const bool changed = loaded_ != value;
    loaded_ = value;
    auto* component = changed ? dynamic_cast<Component*>(this) : nullptr;
    if (!value) {
        if (component) {
            detail::ComponentAccess::notifyUnmounted(*component);
        }
        if (loaded_) {
            return;
        }
        restoreDeclaredBindings_ |= std::ranges::any_of(bindings_, [](const auto& slot) {
            return slot.revision != nullptr;
        });
        bindings_.clear();
    } else if (std::exchange(restoreDeclaredBindings_, false) && declaredProperties_) {
        // 保留的子树可能直接接回而没有重新协调。只恢复声明绑定，不回写普通属性。
        const auto properties = declaredProperties_;
        for (const auto& entry : properties->entries) {
            if (!loaded_ || declaredProperties_ != properties) {
                break;
            }
            if (entry.key && entry.isBinding() &&
                std::ranges::none_of(bindings_, [&](const auto& slot) { return slot.key == entry.key; })) {
                entry.key->applyBinding(*this, entry.binding.get());
            }
        }
    }
    const auto children = children_;
    for (const auto& child : children) {
        if (loaded_ == value && child->parent_ == this) {
            child->setLoaded(value);
        }
    }
    if (value && loaded_ && component) {
        detail::ComponentAccess::notifyMounted(*component);
    }
}

void Widget::trackBinding(const PropertyDescriptorBase& key, std::vector<Subscription> subscriptions) {
    beginBinding(key, nullptr, std::move(subscriptions));
}

void detail::WidgetAccess::prepareDeclaredBindings(Widget& widget,
                                                    std::span<const PropertyEntry> declared,
                                                    bool sameTable) {
    std::erase_if(widget.bindings_, [&](const auto& slot) {
        const auto& revision = slot.revision;
        if (!revision) {
            return false;
        }
        if (revision->refreshing || slot.subscriptions->empty()) {
            return true;
        }
        if (!sameTable && std::none_of(declared.begin(), declared.end(), [&](const auto& entry) {
                return entry.key == slot.key && entry.binding.get() == revision->declaration;
            })) {
            return true;
        }
        revision->refreshing = true;
        ++revision->version;
        return false;
    });
}

Widget::BindingLink Widget::beginBinding(const PropertyDescriptorBase& key, const void* declaration,
                                         std::vector<Subscription> subscriptions) {
    const auto found = std::ranges::find(bindings_, &key, &BindingSlot::key);
    if (found != bindings_.end() && declaration && found->revision &&
        found->revision->refreshing && found->revision->declaration == declaration) {
        return {found->subscriptions, found->revision};
    }

    BindingSlot slot{&key, std::make_shared<std::vector<Subscription>>(std::move(subscriptions)), nullptr};
    if (declaration) {
        slot.revision = std::make_shared<BindingRevision>();
        slot.revision->declaration = declaration;
    }
    BindingLink link{slot.subscriptions, slot.revision};
    if (found == bindings_.end()) {
        bindings_.push_back(std::move(slot));
    } else {
        *found = std::move(slot);
    }
    return link;
}

// 刷新只恢复原订阅；首次读取且期间未被替换时才需要安装新订阅。
bool Widget::finishBindingRead(const BindingLink& link) {
    if (link.revision && std::exchange(link.revision->refreshing, false)) {
        return false;
    }
    return !link.subscriptions.expired();
}

bool Widget::acceptsBinding(const BindingLink& link) {
    return !link.subscriptions.expired() && (!link.revision || !link.revision->refreshing);
}

std::uint64_t Widget::bindingVersion(const BindingLink& link) {
    return link.revision ? link.revision->version.load() : 0;
}

WeakRef<Widget> Widget::weakSelf() noexcept {
    // acquireWidget takes its own reference; the temporary drops it again, which
    // leaves the weak handle observing the block the tree already owns.
    const Ref<Widget> keepAlive = detail::acquireWidget(this);
    return WeakRef<Widget>(keepAlive);
}

void Widget::notifyPropertyChanged(const PropertyDescriptorBase& key) {
    if (observers_ != nullptr) {
        observers_->notify(key, *this);
    }
}

Subscription Widget::addPropertyObserver(const PropertyDescriptorBase& key,
                                         std::function<void(const Widget&)> observer) {
    if (observers_ == nullptr) {
        observers_ = std::make_shared<detail::PropertyObserverList>();
    }
    const std::uint64_t id = observers_->add(key, std::move(observer));
    return detail::subscribeTo(observers_, id);
}

namespace detail {

std::uint64_t PropertyObserverList::add(const PropertyDescriptorBase& key,
                                        std::function<void(const Widget&)> observer) {
    const std::uint64_t id = nextId_++;
    entries_.push_back(Entry{id, &key, std::move(observer)});
    return id;
}

void PropertyObserverList::notify(const PropertyDescriptorBase& key, const Widget& widget) const {
    // Observers may subscribe or unsubscribe while they run, so the matching handlers
    // are collected before any of them is called.
    std::vector<std::function<void(const Widget&)>> handlers;
    for (const Entry& entry : entries_) {
        if (entry.key == &key && entry.observer) {
            handlers.push_back(entry.observer);
        }
    }
    for (const auto& handler : handlers) {
        handler(widget);
    }
}

void PropertyObserverList::removeSubscription(std::uint64_t id) noexcept {
    const auto found = std::find_if(
        entries_.begin(), entries_.end(), [id](const Entry& entry) { return entry.id == id; });
    if (found != entries_.end()) {
        entries_.erase(found);
    }
}

} // namespace detail

void Widget::setDpiScale(float value) {
    const float scale = value > 0.0f ? value : 1.0f;
    if (dpiScale_ == scale) {
        return;
    }
    dpiScale_ = scale;
    invalidateMeasure();
}

void Widget::clearMeasureDirty() {
    measureDirty_ = false;
}

void Widget::clearArrangeDirty() {
    arrangeDirty_ = false;
}

void Widget::clearPaintDirty() {
    paintDirty_ = false;
}

Size Widget::measure(Size availableSize) {
    (void)availableSize;
    return Size{};
}

void Widget::arrange(Rect finalRect) {
    (void)finalRect;
}

void Widget::paint(PaintContext& context) {
    (void)context;
}

void Widget::onPointerEvent(PointerEventArgs& args) {
    (void)args;
}

void Widget::onKeyEvent(KeyEventArgs& args) {
    (void)args;
}

void Widget::onTextInput(TextInputEventArgs& args) {
    (void)args;
}

void Widget::onFocusChanged(FocusEventArgs& args) {
    (void)args;
}

void Widget::onViewportChanged() {}

anim::AnimationScheduler* Widget::animationScheduler() {
    // 只有根控件（窗口）知道调度器；控件沿父链问，不缓存父指针之外的东西，
    // 因此子树换宿主后答案自动跟着变。
    Widget* owner = parent();
    return owner != nullptr ? owner->animationScheduler() : nullptr;
}

void Widget::reportImeCaret(Rect rect) {
    // 本控件坐标 → 父控件坐标，再由父控件继续上移；根控件把结果交给平台。
    // 只累加平移：候选窗不需要跟随旋转/缩放，那类容器里也不会放文本输入。
    rect.x += layoutBounds_.x;
    rect.y += layoutBounds_.y;
    if (Widget* owner = parent(); owner != nullptr) {
        owner->reportImeCaret(rect);
    }
}

TypeId Widget::typeId() const noexcept {
    return typeIdOf<Widget>();
}

Window* Widget::rootWindow() {
    return const_cast<Window*>(static_cast<const Widget*>(this)->rootWindow());
}

const Window* Widget::rootWindow() const {
    const Widget* node = this;
    while (node->parent_ != nullptr) {
        node = node->parent_;
    }
    return dynamic_cast<const Window*>(node);
}

Rect Widget::boundsInRoot() const {
    Rect bounds = layoutBounds_;
    // `layoutBounds()` 是父坐标：一路累加平移就到了根坐标系。根自己的位置不算——窗口的
    // 布局边界永远是客户区原点，把它加上只会让结果随窗口尺寸漂移。
    for (const Widget* node = parent_; node != nullptr && node->parent_ != nullptr;
         node = node->parent_) {
        bounds.x += node->layoutBounds_.x;
        bounds.y += node->layoutBounds_.y;
    }
    return bounds;
}

std::shared_ptr<detail::ElementData> Widget::snapshot(std::vector<PropertyEntry>& properties) const {
    std::vector<Element> elements;
    if (!ownsChildTree_ && !declaredChildren_.empty()) {
        elements = declaredChildren_;
    } else if (!ownsChildTree_ && !children_.empty()) {
        // 只读已挂载的内容，不为快照创建模板，也不把模板骨架当成内容。
        std::span<const Ref<Widget>> content = children_;
        if (const auto* control = dynamic_cast<const Control*>(this);
            control != nullptr && detail::TemplateAccess::hasInstance(*control)) {
            const Widget* host = detail::TemplateAccess::childHost(*control);
            content = host != nullptr ? host->children() : std::span<const Ref<Widget>>{};
        }
        elements.reserve(content.size());
        for (const Ref<Widget>& child : content) {
            elements.push_back(static_cast<Element>(*child));
        }
    }
    // 属性版本只在当前实例内有意义，行为快照不参与该计数。
    const std::uint64_t version = isAttached() ? propertyVersion_ : 0u;
    if (!attached_.empty()) {
        // 这是冻结前的最后一次追加，避免把按比例扩容留下的空槽带进长期共享的快照。
        properties.reserve(properties.size() + attached_.size());
        properties.insert(properties.end(), attached_.begin(), attached_.end());
    }
    // 工厂只在它造的类型与元素自己一致时才带上：子类会继承基类的 override，
    // 那样造出来的是基类（测试替身、需要构造参数的子类都会踩到），退回注册表更安全。
    Widget::InstanceFactory factory = instanceFactory();
    if (factory.create == nullptr || factory.type != typeId()) {
        factory = Widget::InstanceFactory{};
    }
    auto data = detail::ElementAccess::makeData(typeId(), key_, version, std::move(elements),
                                                snapshotPayload(), factory);
    data->ownsChildTree = ownsChildTree_;
    return data;
}

Widget::operator Element() const {
    std::vector<PropertyEntry> properties;
    collectProperties(properties);
    auto data = snapshot(properties);
    data->properties = detail::ElementAccess::freezeProperties(std::move(properties));
    return detail::ElementAccess::adopt(std::move(data));
}

void detail::PropertyPipe::checkDetached(const Widget& widget) {
    if (widget.isAttached()) {
        throw LogicError("A property pipe requires a detached widget builder");
    }
}

void detail::PropertyPipe::collectFull(const Widget& widget) {
    widget.collectProperties(entries_);
    data_ = widget.snapshot(entries_);
}

std::shared_ptr<const detail::PropertyDefaults>
detail::PropertyPipe::makeDefaults(Element prototype, TypeId type) {
    auto result = std::make_shared<PropertyDefaults>();
    const auto entries = ElementAccess::properties(prototype);
    const auto& data = *ElementAccess::get(prototype);
    if (!data.factory.create || data.type != type) {
        throw LogicError("Invalid control default declaration");
    }
    // 自管子树和超出覆盖掩码的属性表仍走完整采集，不保留原型中的业务对象。
    if (entries.empty() || entries.size() > 64 || data.ownsChildTree || !data.children.empty() ||
        !data.key.empty() || data.command) {
        return result;
    }
    for (std::size_t i = 0; i < entries.size(); ++i) {
        const auto& entry = entries[i];
        if (entry.isBinding()) {
            return result;
        }
        result->positions.slot(entries, entry.key) = static_cast<std::uint8_t>(i + 1);
        if (!entry.key->equals(entry.value.get(), entry.value.get())) {
            result->replay |= std::uint64_t{1} << i;
        }
    }
    result->prototype = std::move(prototype);
    result->table = ElementAccess::freezeProperties({}, {}, result.get());
    return result;
}

bool detail::PropertyPipe::beginSparse(const Control& widget, const PropertyDefaults& defaults) {
    if (!defaults.table) {
        return false;
    }
    WidgetAccess::collectControlProperties(widget, entries_, &defaults);
    return true;
}

void detail::PropertyPipe::endSparse(const Widget& widget, const PropertyDefaults& defaults) {
    data_ = widget.snapshot(entries_);
    data_->properties = defaults.table;
}

detail::PropertyPipe::PropertyPipe(const Widget& widget) {
    checkDetached(widget);
    collectFull(widget);
}

detail::PropertyPipe::PropertyPipe(const Element& element) : empty_(!element.isValid()) {
    if (const auto* original = ElementAccess::get(element)) {
        data_ = std::make_shared<ElementData>(*original);
    }
}

void detail::PropertyPipe::checkType(TypeId expected) const {
    if (!data_ || data_->type != expected) {
        throw LogicError("Cannot restore the requested control type from an empty or mismatched element");
    }
}

void detail::PropertyPipe::prepareEntries() {
    auto& data = edit();
    if (data.properties && entries_.empty()) {
        entries_ = data.properties->entries;
    }
}

detail::ElementData& detail::PropertyPipe::edit() {
    if (!data_) {
        throw LogicError("A consumed declaration cannot be reused");
    }
    if (data_.use_count() != 1) {
        data_ = std::make_shared<ElementData>(*data_);
    }
    return *data_;
}

void detail::PropertyPipe::name(NameAssignment assignment) {
    if (empty_) {
        return;
    }
    auto& data = edit();
    auto& target = assignment.field == ElementName::Key ? data.key : data.part;
    target = std::move(assignment.value);
}

void detail::PropertyPipe::command(Command command) {
    if (!empty_) {
        edit().command = std::make_shared<const Command>(std::move(command));
    }
}

std::shared_ptr<const detail::ElementPayload>
detail::eventSnapshot(std::shared_ptr<const ElementPayload> base, std::function<void(Widget&)> restore) {
    if (const auto* events = dynamic_cast<const EventPayload*>(base.get())) {
        auto next = std::make_shared<EventPayload>(*events);
        next->handlers.emplace_back(TypeId{}, std::move(restore));
        return next;
    }
    return std::make_shared<EventPayload>(std::move(base), TypeId{}, std::move(restore));
}

void detail::PropertyPipe::event(TypeId key, std::function<void(Widget&)> install) {
    auto& payload = edit().payload;
    if (const auto* previous = dynamic_cast<const EventPayload*>(payload.get())) {
        auto next = std::make_shared<EventPayload>(*previous);
        const auto found = std::ranges::find_if(next->handlers, [key](const auto& item) {
            return item.first == key;
        });
        if (found == next->handlers.end()) {
            next->handlers.emplace_back(key, std::move(install));
        } else {
            found->second = std::move(install);
        }
        payload = std::move(next);
    } else {
        payload = std::make_shared<EventPayload>(payload, key, std::move(install));
    }
}

void detail::PropertyPipe::children(Elements elements) {
    if (!empty_) {
        auto& data = edit();
        if (!data.ownsChildTree) {
            data.children = std::move(elements);
        }
    }
}

Element detail::PropertyPipe::finish(std::span<PropertyEntry> changes) && {
    if (empty_) {
        return {};
    }
    if (!data_) {
        throw LogicError("A consumed declaration cannot be reused");
    }
    if (!changes.empty() || !entries_.empty()) {
        prepareEntries();
        const auto* defaults = data_->properties ? data_->properties->defaults : nullptr;
        data_->properties = ElementAccess::freezeProperties(std::move(entries_), changes, defaults);
    }
    return ElementAccess::adopt(std::move(data_));
}

Widget& Widget::children(std::initializer_list<Element> value) {
    declaredChildren_.assign(value.begin(), value.end());
    invalidateMeasure();
    return *this;
}

Widget& Widget::children(std::vector<Element> value) {
    declaredChildren_ = std::move(value);
    invalidateMeasure();
    return *this;
}

namespace detail {

Size measureWidget(Widget& widget, Size availableSize) {
    if (!widget.participatesInLayout()) {
        widget.desiredSize_ = Size{};
        widget.measureDirty_ = false;
        return Size{};
    }

    // Measurement cache: the same constraint, version and DPI scale means the
    // control's own measure would produce the same size again.
    if (!widget.measureDirty_ && widget.measuredVersion_ == widget.measureVersion_ &&
        widget.measuredDpiScale_ == widget.dpiScale_ &&
        widget.measuredAvailableSize_.width == availableSize.width &&
        widget.measuredAvailableSize_.height == availableSize.height) {
        return widget.margin_.grow(widget.desiredSize_);
    }

    Size constraint = widget.margin_.shrink(availableSize);
    // 最大尺寸必须在下发约束前生效：折行文本/路径布局按这个宽度排版，若先按父给的
    // 更大宽度量高、排列时再夹到 maxWidth，自动换行后的行数就会和最终宽度对不上。
    if (widget.maxWidth_ > 0.0f) {
        constraint.width = (std::min)(constraint.width, widget.maxWidth_);
    }
    if (widget.maxHeight_ > 0.0f) {
        constraint.height = (std::min)(constraint.height, widget.maxHeight_);
    }
    const Size content = widget.measure(constraint);
    ++widget.measureCount_;
    if (LayoutAccess::activeMeasurements != nullptr) {
        ++*LayoutAccess::activeMeasurements;
    }
    Size desired = widget.padding_.grow(content);
    desired.width = clampExtent(desired.width, widget.minWidth_, widget.maxWidth_);
    desired.height = clampExtent(desired.height, widget.minHeight_, widget.maxHeight_);
    widget.desiredSize_ = desired;
    widget.measuredAvailableSize_ = availableSize;
    widget.measuredVersion_ = widget.measureVersion_;
    widget.measuredDpiScale_ = widget.dpiScale_;
    widget.measureDirty_ = false;
    return widget.margin_.grow(desired);
}

void arrangeWidget(Widget& widget, Rect slot) {
    const Rect slotWithoutMargin = widget.margin_.deflate(slot);
    const Size wanted = widget.desiredSize_;
    float x = slotWithoutMargin.x;
    float y = slotWithoutMargin.y;
    float width = slotWithoutMargin.width;
    float height = slotWithoutMargin.height;

    if (widget.horizontalAlignment_ != HorizontalAlignment::Stretch) {
        width = std::min(wanted.width, slotWithoutMargin.width);
        if (widget.horizontalAlignment_ == HorizontalAlignment::Center) {
            x += (slotWithoutMargin.width - width) * 0.5f;
        } else if (widget.horizontalAlignment_ == HorizontalAlignment::Right) {
            x += slotWithoutMargin.width - width;
        }
    } else {
        width = clampExtent(slotWithoutMargin.width, widget.minWidth_, widget.maxWidth_);
    }
    if (widget.verticalAlignment_ != VerticalAlignment::Stretch) {
        height = std::min(wanted.height, slotWithoutMargin.height);
        if (widget.verticalAlignment_ == VerticalAlignment::Center) {
            y += (slotWithoutMargin.height - height) * 0.5f;
        } else if (widget.verticalAlignment_ == VerticalAlignment::Bottom) {
            y += slotWithoutMargin.height - height;
        }
    } else {
        height = clampExtent(slotWithoutMargin.height, widget.minHeight_, widget.maxHeight_);
    }

    const Rect bounds{x, y, width, height};
    if (!(widget.layoutBounds_ == bounds)) {
        const bool sizeChanged = widget.layoutBounds_.width != bounds.width ||
                                 widget.layoutBounds_.height != bounds.height;
        // 新槽位会改变本子树在屏幕上的位置：场景缓存里这一段必须重建。
        widget.layoutBounds_ = bounds;
        for (Widget* node = &widget; node != nullptr; node = node->parent_) {
            ++node->subtreeStamp_;
            // 只挪位置时控件自身内容没变，可整段平移复用；父控件的子项相对位置变了，
            // 必须重新拼接。
            if (node != &widget || sizeChanged) {
                ++node->contentStamp_;
            }
        }
    }
    widget.arrangeDirty_ = false;
    widget.arrange(widget.layoutBounds_);
}

void WidgetAccess::visitPaint(Widget& widget, PaintVisitor& visitor) {
    if (!widget.isVisible() || !(widget.opacity_ > 0.0f)) {
        return;
    }
    // 整棵子树的绘制内容都还能用时，场景构建器会直接把上一帧的条目并进来，不必先
    // 为这一帧准备显示列表。
    if (visitor.reuseSubtree(widget)) {
        return;
    }
    widget.ensureOwnDisplayList();
    visitor.beginSubtree(widget);

    // The recording is in the widget's local space; the slot offset, the render
    // transform (about its origin) and the group opacity go on top of it here, so
    // a compositor-only change never re-records anything.
    const Rect local = widget.localBounds();
    const float opacity = std::clamp(widget.opacity_, 0.0f, 1.0f);
    const float blurRadius = std::max(widget.blurRadius_, 0.0f);
    const bool layered = opacity < 1.0f || blurRadius > 0.0f;
    const bool clipped = widget.clipToBounds_ && local.width > 0.0f && local.height > 0.0f;
    const bool clipShape = !widget.clip_.isEmpty();

    visitor.pushTransform(paintTransform(widget));
    // 裁剪在图层之前打开：离屏组因此拿到这一层的裁剪与圆角，模糊不会溢出控件。
    if (clipped) {
        // 只收紧剪刀矩形：矩形裁剪不需要为每条指令做几何求交。
        visitor.pushClip(rectShape(local), true);
    }
    if (clipShape) {
        visitor.pushClip(widget.clip_, false);
    }
    if (layered) {
        visitor.pushLayer(opacity, blurRadius);
    }
    visitor.play(widget.ownDisplayList_);
    for (Widget* child : paintOrder(widget.children_)) {
        visitPaint(*child, visitor);
    }
    if (!widget.overlayDisplayList_.empty()) {
        visitor.play(widget.overlayDisplayList_);
    }
    if (layered) {
        visitor.popLayer();
    }
    if (clipShape) {
        visitor.popClip();
    }
    if (clipped) {
        visitor.popClip();
    }
    visitor.popTransform();
    visitor.endSubtree(widget);
    widget.paintDirty_ = false;
}

void paintWidget(Widget& widget, PaintContext& context) {
    PaintContextVisitor visitor(context);
    WidgetAccess::visitPaint(widget, visitor);
}

std::size_t paintCommandEstimate(Widget& widget) {
    if (!widget.isVisible() || !(widget.opacity_ > 0.0f)) {
        return 0;
    }
    widget.ensureOwnDisplayList();
    // 每个控件最多附带两个裁剪与一个图层的标记指令，这份余量覆盖它们。
    std::size_t total = widget.ownDisplayList_.size() + 5;
    if (!widget.overlayDisplayList_.empty()) {
        total += widget.overlayDisplayList_.size();
    }
    for (const Ref<Widget>& child : widget.children_) {
        total += paintCommandEstimate(*child);
    }
    return total;
}

} // namespace detail

void Widget::recordOwnDisplayList(bool ownOverlay) {
    const Rect local = localBounds();
    const DisplayListKey key{paintVersion_, arrangeVersion_, dpiScale_, local.width, local.height};
    displayListKey_ = key;
    if (paintsOwnVisual()) {
        PaintContext context(Size{local.width, local.height}, dpiScale_, key);
        paint(context);
        ownDisplayList_ = context.finish();
    } else {
        ownDisplayList_ = DisplayList{};
    }
    hasOwnDisplayList_ = true;
    recordedOwnOverlay_ = ownOverlay;
    // 只在重录时解析装饰。回调可能修改附加表，先保留本次录制的配置快照。
    std::vector<std::pair<const detail::Decoration*, std::shared_ptr<const void>>> decorations;
    for (const auto& entry : attached_) {
        if (entry.value && entry.key->invalidation() == Invalidation::Paint) {
            if (const auto* decoration = dynamic_cast<const detail::Decoration*>(entry.key)) {
                decorations.emplace_back(decoration, entry.value);
            }
        }
    }
    if (!ownOverlay && decorations.empty()) {
        overlayDisplayList_ = DisplayList{};
        return;
    }
    PaintContext overlay(Size{local.width, local.height}, dpiScale_, key);
    if (ownOverlay) {
        paintOverChildren(overlay);
    }
    for (const auto& [decoration, value] : decorations) {
        detail::PaintAccess::closeBlocks(overlay);
        decoration->paintDecoration(overlay, *this, value.get());
    }
    overlayDisplayList_ = overlay.finish();
}

void Widget::ensureOwnDisplayList() {
    const Rect local = localBounds();
    const DisplayListKey key{paintVersion_, arrangeVersion_, dpiScale_, local.width, local.height};
    const bool wantsOverlay = paintsOverChildren();
    // 主体与前景同时录制，共用主体列表中保存的输入键。
    if (hasOwnDisplayList_ && displayListKey_ == key &&
        wantsOverlay == recordedOwnOverlay_) {
        return;
    }
    recordOwnDisplayList(wantsOverlay);
}

} // namespace jewel

namespace jewel {

// Shape has no equality, so its keys report a change only when geometry is cleared or
// set; the adapters call the raw writers directly (the public setter would recurse
// through setProperty into the adapter).
bool Widget::applyClip(Widget& widget, const Shape& value) {
    if (widget.clip_.isEmpty() && value.isEmpty()) {
        return false;
    }
    const bool changed = widget.clip_.isEmpty() != value.isEmpty();
    widget.writeClip(value);
    return changed;
}

Shape Widget::readClip(const Widget& widget) {
    return widget.clip();
}

bool Widget::applyHitTestShape(Widget& widget, const Shape& value) {
    if (widget.hitTestShape_.isEmpty() && value.isEmpty()) {
        return false;
    }
    const bool changed = widget.hitTestShape_.isEmpty() != value.isEmpty();
    widget.writeHitTestShape(value);
    return changed;
}

Shape Widget::readHitTestShape(const Widget& widget) {
    return widget.hitTestShape();
}

const PropertyDescriptor<Shape> Widget::ClipProperty{"Widget.Clip",
                                         &Widget::applyClip,
                                         &Widget::readClip,
                                         &detail::bindPropertyThrough<Shape>,
                                         Invalidation::Visual};
const PropertyDescriptor<Shape> Widget::HitTestShapeProperty{"Widget.HitTestShape",
                                                 &Widget::applyHitTestShape,
                                                 &Widget::readHitTestShape,
                                                 &detail::bindPropertyThrough<Shape>,
                                                 Invalidation::None};

void Widget::collectProperties(std::vector<PropertyEntry>& properties) const {
    detail::WidgetAccess::collectWidgetProperties(*this, properties, nullptr);
}

void detail::WidgetAccess::collectWidgetProperties(const Widget& widget,
                                                    std::vector<PropertyEntry>& properties,
                                                    const PropertyDefaults* sparse) {
    if (!sparse) {
        properties.reserve(properties.size() + 23);
    }
    const auto defaults = [](bool passive, auto read) {
        Widget base;
        base.hitTestVisible_ = !passive;
        return read(base);
    };
    snapshotBaseProperties(
        widget, properties, sparse, !widget.hitTestVisible_, defaults, Widget::VisibilityProperty,
        Widget::OpacityProperty, Widget::BlurProperty, Widget::TransformProperty, Widget::TransformOriginProperty,
        Widget::ClipToBoundsProperty, Widget::ClipProperty, Widget::HitTestShapeProperty,
        Widget::HitTestVisibleProperty, Widget::CursorProperty, Widget::MarginProperty, Widget::PaddingProperty,
        Widget::HorizontalAlignmentProperty, Widget::VerticalAlignmentProperty, Widget::MinWidthProperty,
        Widget::MaxWidthProperty, Widget::MinHeightProperty, Widget::MaxHeightProperty, Widget::TooltipProperty,
        Widget::FlyoutPlacementProperty);
    // 浮层的强引用不能与其余属性共用存储；空引用则可共享同一份不可变值。
    static const auto emptyView = std::make_shared<const Ref<Widget>>();
    for (const auto* key : {&Widget::FlyoutProperty, &Widget::ContextMenuProperty}) {
        auto view = key->read(widget);
        if (view) {
            addProperty(properties, *key, std::move(view));
        } else if (!sparse) {
            properties.push_back({key, emptyView, nullptr});
        }
    }
    static const auto zero = std::make_shared<const int>(0);
    if (widget.zIndex_ != 0) {
        addProperty(properties, Widget::ZIndexProperty, Widget::ZIndexProperty.read(widget));
    } else if (!sparse) {
        properties.push_back({&Widget::ZIndexProperty, zero, nullptr});
    }
}

std::shared_ptr<const detail::ElementPayload> Widget::snapshotPayload() const {
    // Data properties are keys now; only behaviour rides in a payload (design 05 §3.4).
    return nullptr;
}

void Widget::applyElement(const detail::ElementPayload& payload) {
    (void)payload;
}

} // namespace jewel
