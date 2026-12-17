#include <jewel/graphics/box_shape.hpp>
#include <jewel/ui/property_key.hpp>
#include <jewel/ui/widget.hpp>
#include <jewel/ui/window.hpp>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <limits>
#include <utility>

#include "ui/element_internal.hpp"
#include "ui/paint_internal.hpp"
#include "ui/widget_internal.hpp"

namespace jewel {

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
    return setProperty(VisibilityKey, value);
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
    return setProperty(OpacityKey, std::clamp(value, 0.0f, 1.0f));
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
    return setProperty(BlurKey, value);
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
    return setProperty(TransformKey, value);
}

void Widget::writeTransform(Transform2D value) {
    if (transform_ == value) {
        return;
    }
    transform_ = value;
    invalidateVisual();
}

Widget& Widget::transformOrigin(TransformOrigin value) {
    return setProperty(TransformOriginKey, value);
}

void Widget::writeTransformOrigin(TransformOrigin value) {
    if (transformOrigin_ == value) {
        return;
    }
    transformOrigin_ = value;
    invalidateVisual();
}

Widget& Widget::clipToBounds(bool value) {
    return setProperty(ClipToBoundsKey, value);
}

void Widget::writeClipToBounds(bool value) {
    if (clipToBounds_ == value) {
        return;
    }
    clipToBounds_ = value;
    invalidateVisual();
}

Widget& Widget::clip(Shape value) {
    return setProperty(ClipKey, std::move(value));
}

void Widget::writeClip(Shape value) {
    clip_ = std::move(value);
    invalidateVisual();
}

Widget& Widget::hitTestShape(Shape value) {
    return setProperty(HitTestShapeKey, std::move(value));
}

void Widget::writeHitTestShape(Shape value) {
    hitTestShape_ = std::move(value);
    bumpPropertyVersion();
}

Widget& Widget::hitTestVisible(bool value) {
    return setProperty(HitTestVisibleKey, value);
}

void Widget::writeHitTestVisible(bool value) {
    if (hitTestVisible_ == value) {
        return;
    }
    hitTestVisible_ = value;
    bumpPropertyVersion();
}

Widget& Widget::cursor(CursorShape value) { return setProperty(CursorKey, value); }

void Widget::writeCursor(CursorShape value) {
    if (cursor_ == value) {
        return;
    }
    cursor_ = value;
    bumpPropertyVersion();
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
    return setProperty(MarginKey, value);
}

void Widget::writeMargin(Thickness value) {
    if (margin_ == value) {
        return;
    }
    margin_ = value;
    invalidateMeasure();
}

Widget& Widget::padding(Thickness value) {
    return setProperty(PaddingKey, value);
}

void Widget::writePadding(Thickness value) {
    if (padding_ == value) {
        return;
    }
    padding_ = value;
    invalidateMeasure();
}

Widget& Widget::horizontalAlignment(HorizontalAlignment value) {
    return setProperty(HorizontalAlignmentKey, value);
}

void Widget::writeHorizontalAlignment(HorizontalAlignment value) {
    if (horizontalAlignment_ == value) {
        return;
    }
    horizontalAlignment_ = value;
    invalidateMeasure();
}

Widget& Widget::verticalAlignment(VerticalAlignment value) {
    return setProperty(VerticalAlignmentKey, value);
}

void Widget::writeVerticalAlignment(VerticalAlignment value) {
    if (verticalAlignment_ == value) {
        return;
    }
    verticalAlignment_ = value;
    invalidateMeasure();
}

Widget& Widget::minWidth(float value) {
    return setProperty(MinWidthKey, std::max(value, 0.0f));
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
    return setProperty(MaxWidthKey, std::max(value, 0.0f));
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
    return setProperty(MinHeightKey, std::max(value, 0.0f));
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
    return setProperty(MaxHeightKey, std::max(value, 0.0f));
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
    bumpPropertyVersion();
    return *this;
}

Widget& Widget::tag(std::any value) {
    tag_ = std::move(value);
    bumpPropertyVersion();
    return *this;
}

Widget& Widget::zIndex(int value) {
    return setProperty(ZIndexKey, value);
}

Widget& Widget::tooltip(std::string value) {
    return setProperty(TooltipKey, std::move(value));
}

void Widget::writeTooltip(std::string value) {
    // 提示条在自己的窗口里画，因此这里不失效任何通道：下一次悬停自然读到新文字。
    tooltip_ = std::move(value);
}

Widget& Widget::flyout(Ref<Widget> content) {
    return setProperty(FlyoutKey, std::move(content));
}

Widget& Widget::contextMenu(Ref<Widget> content) {
    return setProperty(ContextMenuKey, std::move(content));
}

void Widget::writeFlyout(Ref<Widget> value) { flyout_ = std::move(value); }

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

void Widget::invalidateMeasure() {
    ++measureVersion_;
    measureDirty_ = true;
    // A new size means the arrange and paint passes have to rerun as well; only the
    // measure version moves, so a layout pass can still tell the channels apart.
    arrangeDirty_ = true;
    paintDirty_ = true;
    bumpPropertyVersion();
    // Ancestors have to remeasure as well, otherwise they would hit their own
    // measurement cache and never ask this widget again.
    for (Widget* ancestor = parent_; ancestor != nullptr; ancestor = ancestor->parent_) {
        ancestor->measureDirty_ = true;
    }
}

void Widget::invalidateArrange() {
    ++arrangeVersion_;
    arrangeDirty_ = true;
    paintDirty_ = true;
    bumpPropertyVersion();
    // 排列变了不等于尺寸变了，所以不能借用 `measureDirty_`；但窗口只在根部看到脏
    // 标记才会跑布局，因此这里同样要把标记送到根，否则子树里的偏移变化（滚动的
    // 全部内容就是它）永远等不到重排。
    for (Widget* ancestor = parent_; ancestor != nullptr; ancestor = ancestor->parent_) {
        ancestor->arrangeDirty_ = true;
    }
}

void Widget::invalidatePaint() {
    ++paintVersion_;
    paintDirty_ = true;
    bumpPropertyVersion();
}

void Widget::invalidateVisual() {
    ++visualVersion_;
    bumpPropertyVersion();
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
        if (node->themeOverride_) {
            return node->theme_;
        }
    }
    return defaultTheme();
}

Widget& Widget::theme(Theme value) {
    if (themeOverride_ && theme_ == value) {
        return *this;
    }
    theme_ = std::move(value);
    themeOverride_ = true;
    invalidateThemeTree();
    return *this;
}

void Widget::invalidateThemeTree() {
    // Typography is part of the theme, so a new snapshot can change every size; the
    // upward remeasure invalidation of the last child reaches the root, and paint
    // follows the measure channel.
    invalidateMeasure();
    for (const Ref<Widget>& child : children_) {
        child->invalidateThemeTree();
    }
}

void Widget::bumpPropertyVersion() {
    ++propertyVersion_;
    // 树上任何可能影响画面的事情都从这里过，所以帧请求也在这里置位：窗口取走后
    // 才产出新的一帧，没有视觉变化的输入因此不会去抢动画的帧。
    Widget* root = this;
    while (root->parent_ != nullptr) {
        root = root->parent_;
    }
    root->frameRequested_ = true;
    // 场景缓存按子树判定能否复用：任何变更都要让本节点与所有祖先的"子树已变"计数
    // 前进，否则整段子树会被当成没动过而直接沿用上一帧的条目。
    for (Widget* node = this; node != nullptr; node = node->parent_) {
        ++node->subtreeStamp_;
    }
}

void Widget::storeAttachedValue(TypeId property, AttachedValue value) {
    if (!property.isValid()) {
        return;
    }
    for (auto& entry : attached_) {
        if (entry.first == property) {
            if (entry.second == value) {
                return;
            }
            entry.second = value;
            invalidateMeasure();
            invalidatePaint();
            return;
        }
    }
    attached_.emplace_back(property, value);
    invalidateMeasure();
    invalidatePaint();
}

AttachedValue Widget::storedAttached(TypeId property) const noexcept {
    for (const auto& entry : attached_) {
        if (entry.first == property) {
            return entry.second;
        }
    }
    return AttachedValue{};
}

Widget& Widget::clearAttached(TypeId property) {
    for (auto entry = attached_.begin(); entry != attached_.end(); ++entry) {
        if (entry->first == property) {
            attached_.erase(entry);
            invalidateMeasure();
            invalidatePaint();
            break;
        }
    }
    return *this;
}

void Widget::setChildren(std::vector<Ref<Widget>> children) {
    for (const Ref<Widget>& child : children_) {
        if (child->parent_ == this) {
            child->parent_ = nullptr;
        }
    }
    children_ = std::move(children);
    for (const Ref<Widget>& child : children_) {
        child->parent_ = this;
    }
    invalidateMeasure();
}

void Widget::setChildrenQuiet(std::vector<Ref<Widget>> children) {
    for (const Ref<Widget>& child : children_) {
        if (child->parent_ == this) {
            child->parent_ = nullptr;
        }
    }
    children_ = std::move(children);
    for (const Ref<Widget>& child : children_) {
        child->parent_ = this;
    }
}

void Widget::setLoaded(bool value) {
    loaded_ = value;
    if (!value) {
        // A binding belongs to the time the widget spends in a tree; on unmount the
        // subscriptions go away and the reconciler applies them again on the next mount.
        bindings_.clear();
    }
}

void Widget::trackBinding(const PropertyKeyBase& key, std::vector<Subscription> subscriptions) {
    const auto found = std::find_if(bindings_.begin(),
                                    bindings_.end(),
                                    [&key](const BindingSlot& slot) { return slot.key == &key; });
    if (found != bindings_.end()) {
        found->subscriptions = std::move(subscriptions);
        return;
    }
    bindings_.push_back(BindingSlot{&key, std::move(subscriptions)});
}

WeakRef<Widget> Widget::weakSelf() noexcept {
    // acquireWidget takes its own reference; the temporary drops it again, which
    // leaves the weak handle observing the block the tree already owns.
    const Ref<Widget> keepAlive = detail::acquireWidget(this);
    return WeakRef<Widget>(keepAlive);
}

void Widget::notifyPropertyChanged(const PropertyKeyBase& key) {
    if (observers_ != nullptr) {
        observers_->notify(key, *this);
    }
}

Subscription Widget::addPropertyObserver(const PropertyKeyBase& key,
                                         std::function<void(const Widget&)> observer) {
    if (observers_ == nullptr) {
        observers_ = std::make_shared<detail::PropertyObserverList>();
    }
    const std::uint64_t id = observers_->add(key, std::move(observer));
    return detail::subscribeTo(observers_, id);
}

namespace detail {

std::uint64_t PropertyObserverList::add(const PropertyKeyBase& key,
                                        std::function<void(const Widget&)> observer) {
    const std::uint64_t id = nextId_++;
    entries_.push_back(Entry{id, &key, std::move(observer)});
    return id;
}

void PropertyObserverList::notify(const PropertyKeyBase& key, const Widget& widget) const {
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

Widget::operator Element() const {
    // A builder declares its children; a mounted widget exposes the widgets it owns.
    std::vector<Element> elements;
    if (!declaredChildren_.empty()) {
        elements = declaredChildren_;
    } else {
        elements.reserve(children_.size());
        for (const Ref<Widget>& child : children_) {
            elements.push_back(static_cast<Element>(*child));
        }
    }
    // A detached builder has no meaningful property version: the reconciler must
    // apply its payload every time. An attached widget reports the version its
    // setters bump, so an unchanged rebuild is skipped.
    const std::uint64_t version = isAttached() ? propertyVersion_ : 0u;
    std::vector<PropertyEntry> properties;
    collectProperties(properties);
    // 工厂只在它造的类型与元素自己一致时才带上：子类会继承基类的 override，
    // 那样造出来的是基类（测试替身、需要构造参数的子类都会踩到），退回注册表更安全。
    Widget::InstanceFactory factory = instanceFactory();
    if (factory.create == nullptr || factory.type != typeId()) {
        factory = Widget::InstanceFactory{};
    }
    Element element = detail::ElementAccess::make(typeId(), key_, version, std::move(elements),
                                                  snapshotPayload(), std::move(properties),
                                                  factory);
    for (const auto& entry : attached_) {
        element = element.withAttached(entry.first, entry.second);
    }
    return element;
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

    const Size content = widget.measure(widget.margin_.shrink(availableSize));
    ++widget.measureCount_;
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
    }
    if (widget.verticalAlignment_ != VerticalAlignment::Stretch) {
        height = std::min(wanted.height, slotWithoutMargin.height);
        if (widget.verticalAlignment_ == VerticalAlignment::Center) {
            y += (slotWithoutMargin.height - height) * 0.5f;
        } else if (widget.verticalAlignment_ == VerticalAlignment::Bottom) {
            y += slotWithoutMargin.height - height;
        }
    }

    const Rect bounds{x, y, width, height};
    if (!(widget.layoutBounds_ == bounds)) {
        // 新槽位会改变本子树在屏幕上的位置：场景缓存里这一段必须重建。
        widget.layoutBounds_ = bounds;
        for (Widget* node = &widget; node != nullptr; node = node->parent_) {
            ++node->subtreeStamp_;
        }
    }
    widget.arrangeDirty_ = false;
    widget.arrange(widget.layoutBounds_);
}

void WidgetAccess::visitPaint(Widget& widget, PaintVisitor& visitor) {
    if (!widget.isVisible() || !(widget.opacity_ > 0.0f)) {
        return;
    }
    widget.ensureOwnDisplayList();
    // 整棵子树的绘制内容都还能用时，场景构建器会直接把上一帧的条目并进来。
    if (visitor.reuseSubtree(widget)) {
        return;
    }
    visitor.beginSubtree(widget);

    // The recording is in the widget's local space; the slot offset, the render
    // transform (about its origin) and the group opacity go on top of it here, so
    // a compositor-only change never re-records anything.
    const Rect local = widget.localBounds();
    const Point origin = widget.transformOrigin_.resolve(local);
    const Transform2D localToParent =
        Transform2D::around(origin, widget.transform_)
            .then(Transform2D::translation(Point{widget.layoutBounds_.x, widget.layoutBounds_.y}));
    const float opacity = std::clamp(widget.opacity_, 0.0f, 1.0f);
    const float blurRadius = std::max(widget.blurRadius_, 0.0f);
    const bool layered = opacity < 1.0f || blurRadius > 0.0f;
    const bool clipped = widget.clipToBounds_ && local.width > 0.0f && local.height > 0.0f;
    const bool clipShape = !widget.clip_.isEmpty();

    visitor.pushTransform(localToParent);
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
    if (widget.hasOverlayDisplayList_) {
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
    if (widget.hasOverlayDisplayList_) {
        total += widget.overlayDisplayList_.size();
    }
    for (const Ref<Widget>& child : widget.children_) {
        total += paintCommandEstimate(*child);
    }
    return total;
}

} // namespace detail

void Widget::recordOwnDisplayList() {
    const Rect local = localBounds();
    const DisplayListKey key{paintVersion_, arrangeVersion_, dpiScale_, local.width, local.height};
    PaintContext context(Size{local.width, local.height}, dpiScale_, key);
    if (paintsOwnVisual()) {
        paint(context);
    }
    ownDisplayList_ = context.finish();
    ownDisplayListKey_ = key;
    hasOwnDisplayList_ = true;
    if (paintsOverChildren()) {
        PaintContext overlay(Size{local.width, local.height}, dpiScale_, key);
        paintOverChildren(overlay);
        overlayDisplayList_ = overlay.finish();
        overlayDisplayListKey_ = key;
        hasOverlayDisplayList_ = true;
    } else {
        overlayDisplayList_ = DisplayList{};
        hasOverlayDisplayList_ = false;
    }
}

void Widget::ensureOwnDisplayList() {
    const Rect local = localBounds();
    const DisplayListKey key{paintVersion_, arrangeVersion_, dpiScale_, local.width, local.height};
    const bool wantsOverlay = paintsOverChildren();
    if (hasOwnDisplayList_ && ownDisplayListKey_ == key &&
        wantsOverlay == hasOverlayDisplayList_ &&
        (!wantsOverlay || overlayDisplayListKey_ == key)) {
        return;
    }
    recordOwnDisplayList();
}

} // namespace jewel

namespace jewel {

// Shape has no equality, so its keys report a change only when geometry is cleared or
// set; the adapters call the raw writers directly (the public setter would recurse
// through setProperty into the adapter).
bool Widget::applyClip(Widget& widget, const Shape& value) {
    const bool changed = widget.clip_.isEmpty() != value.isEmpty();
    widget.writeClip(value);
    return changed;
}

Shape Widget::readClip(const Widget& widget) {
    return widget.clip();
}

bool Widget::applyHitTestShape(Widget& widget, const Shape& value) {
    const bool changed = widget.hitTestShape_.isEmpty() != value.isEmpty();
    widget.writeHitTestShape(value);
    return changed;
}

Shape Widget::readHitTestShape(const Widget& widget) {
    return widget.hitTestShape();
}

const PropertyKey<Shape> Widget::ClipKey{"Widget.Clip",
                                         &Widget::applyClip,
                                         &Widget::readClip,
                                         &detail::bindPropertyThrough<Shape>,
                                         Invalidation::Visual};
const PropertyKey<Shape> Widget::HitTestShapeKey{"Widget.HitTestShape",
                                                 &Widget::applyHitTestShape,
                                                 &Widget::readHitTestShape,
                                                 &detail::bindPropertyThrough<Shape>,
                                                 Invalidation::None};

void Widget::collectProperties(std::vector<PropertyEntry>& properties) const {
    addProperty(properties, VisibilityKey, visibility_);
    addProperty(properties, OpacityKey, opacity_);
    addProperty(properties, TransformKey, transform_);
    addProperty(properties, TransformOriginKey, transformOrigin_);
    addProperty(properties, ClipToBoundsKey, clipToBounds_);
    addProperty(properties, ClipKey, clip_);
    addProperty(properties, HitTestShapeKey, hitTestShape_);
    addProperty(properties, HitTestVisibleKey, hitTestVisible_);
    addProperty(properties, CursorKey, cursor_);
    addProperty(properties, MarginKey, margin_);
    addProperty(properties, PaddingKey, padding_);
    addProperty(properties, HorizontalAlignmentKey, horizontalAlignment_);
    addProperty(properties, VerticalAlignmentKey, verticalAlignment_);
    addProperty(properties, MinWidthKey, minWidth_);
    addProperty(properties, MaxWidthKey, maxWidth_);
    addProperty(properties, MinHeightKey, minHeight_);
    addProperty(properties, MaxHeightKey, maxHeight_);
    // 声明式重建只带属性：提示文字与两种浮层内容都必须是属性，否则从控件快照出来的元素
    // 会悄悄丢掉它们，重建一次提示条与菜单就没了。
    addProperty(properties, TooltipKey, tooltip_);
    addProperty(properties, FlyoutKey, flyout_);
    addProperty(properties, ContextMenuKey, contextMenu_);
    addProperty(properties, ZIndexKey, zIndex_);
}

std::shared_ptr<const detail::ElementPayload> Widget::snapshotPayload() const {
    // Data properties are keys now; only behaviour rides in a payload (design 05 §3.4).
    return nullptr;
}

void Widget::applyElement(const detail::ElementPayload& payload) {
    (void)payload;
}

} // namespace jewel
