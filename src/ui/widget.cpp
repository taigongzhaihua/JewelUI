#include <jewel/ui/widget.hpp>

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

#include "ui/element_internal.hpp"
#include "ui/paint_internal.hpp"

namespace jewel {

namespace {

/// Grows with the inset; used to add margins or padding to a size.
Size grow(Size size, Thickness inset) {
    return Size{size.width + inset.left + inset.right, size.height + inset.top + inset.bottom};
}

/// Shrinks by the inset and never goes negative, which keeps a too small slot from
/// producing negative extents.
Size shrink(Size size, Thickness inset) {
    return Size{std::max(size.width - (inset.left + inset.right), 0.0f),
                std::max(size.height - (inset.top + inset.bottom), 0.0f)};
}

Rect deflate(Rect rect, Thickness inset) {
    const Size size = shrink(Size{rect.width, rect.height}, inset);
    return Rect{rect.x + inset.left, rect.y + inset.top, size.width, size.height};
}

/// Applies the min/max constraints; a non-positive maximum means unconstrained.
float clampExtent(float value, float minimum, float maximum) {
    float result = std::isfinite(value) ? value : 0.0f;
    result = std::max(result, minimum);
    if (maximum > 0.0f) {
        result = std::min(result, maximum);
    }
    return std::max(result, 0.0f);
}

/// Half-open containment, matching the renderer's scissor convention.
bool insideRect(Rect rect, Point point) {
    return point.x >= rect.x && point.x < rect.right() && point.y >= rect.y &&
           point.y < rect.bottom();
}

/// Children in paint order: by z index, ties keep declaration order. Hit testing
/// walks the reverse, because the last painted child is the topmost one.
std::vector<Widget*> paintOrder(std::span<const Ref<Widget>> children) {
    std::vector<Widget*> ordered;
    ordered.reserve(children.size());
    for (const Ref<Widget>& child : children) {
        ordered.push_back(child.get());
    }
    std::stable_sort(ordered.begin(), ordered.end(), [](const Widget* lhs, const Widget* rhs) {
        return lhs->zIndex() < rhs->zIndex();
    });
    return ordered;
}

/// Adopts a reference to `widget`; `Ref(T*)` takes ownership of one reference, so
/// the count is bumped first.
Ref<Widget> acquire(Widget* widget) {
    if (widget == nullptr) {
        return {};
    }
    widget->addRef();
    return Ref<Widget>(widget);
}

} // namespace

Widget::Widget(Dispatcher& dispatcher) : DispatcherObject(dispatcher) {}

Widget::~Widget() {
    // Children may outlive the parent when someone else holds a reference; their
    // back pointer has to be cleared before this object goes away.
    for (const Ref<Widget>& child : children_) {
        child->parent_ = nullptr;
    }
}

Widget& Widget::visible(bool value) {
    if (visible_ == value) {
        return *this;
    }
    visible_ = value;
    invalidateMeasure();
    invalidateVisual();
    return *this;
}

Widget& Widget::opacity(float value) {
    const float clamped = std::clamp(value, 0.0f, 1.0f);
    if (opacity_ == clamped) {
        return *this;
    }
    opacity_ = clamped;
    invalidateVisual();
    return *this;
}

Widget& Widget::transform(Transform2D value) {
    if (transform_ == value) {
        return *this;
    }
    transform_ = value;
    invalidateVisual();
    return *this;
}

Widget& Widget::transformOrigin(TransformOrigin value) {
    if (transformOrigin_ == value) {
        return *this;
    }
    transformOrigin_ = value;
    invalidateVisual();
    return *this;
}

Widget& Widget::clipToBounds(bool value) {
    if (clipToBounds_ == value) {
        return *this;
    }
    clipToBounds_ = value;
    invalidateVisual();
    return *this;
}

Widget& Widget::clip(Shape value) {
    clip_ = std::move(value);
    invalidateVisual();
    return *this;
}

Widget& Widget::hitTestShape(Shape value) {
    hitTestShape_ = std::move(value);
    bumpPropertyVersion();
    return *this;
}

Widget& Widget::hitTestVisible(bool value) {
    if (hitTestVisible_ == value) {
        return *this;
    }
    hitTestVisible_ = value;
    bumpPropertyVersion();
    return *this;
}

Widget& Widget::margin(Thickness value) {
    if (margin_ == value) {
        return *this;
    }
    margin_ = value;
    invalidateMeasure();
    return *this;
}

Widget& Widget::padding(Thickness value) {
    if (padding_ == value) {
        return *this;
    }
    padding_ = value;
    invalidateMeasure();
    return *this;
}

Widget& Widget::horizontalAlignment(HorizontalAlignment value) {
    if (horizontalAlignment_ == value) {
        return *this;
    }
    horizontalAlignment_ = value;
    invalidateMeasure();
    return *this;
}

Widget& Widget::verticalAlignment(VerticalAlignment value) {
    if (verticalAlignment_ == value) {
        return *this;
    }
    verticalAlignment_ = value;
    invalidateMeasure();
    return *this;
}

Widget& Widget::minWidth(float value) {
    const float clamped = std::max(value, 0.0f);
    if (minWidth_ == clamped) {
        return *this;
    }
    minWidth_ = clamped;
    invalidateMeasure();
    return *this;
}

Widget& Widget::maxWidth(float value) {
    const float clamped = std::max(value, 0.0f);
    if (maxWidth_ == clamped) {
        return *this;
    }
    maxWidth_ = clamped;
    invalidateMeasure();
    return *this;
}

Widget& Widget::minHeight(float value) {
    const float clamped = std::max(value, 0.0f);
    if (minHeight_ == clamped) {
        return *this;
    }
    minHeight_ = clamped;
    invalidateMeasure();
    return *this;
}

Widget& Widget::maxHeight(float value) {
    const float clamped = std::max(value, 0.0f);
    if (maxHeight_ == clamped) {
        return *this;
    }
    maxHeight_ = clamped;
    invalidateMeasure();
    return *this;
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
    if (zIndex_ == value) {
        return *this;
    }
    zIndex_ = value;
    // Reordering changes where a widget sits, not what it draws: its cached
    // display list stays valid, so this only moves the compositor channel.
    invalidateVisual();
    return *this;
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

void Widget::bumpPropertyVersion() {
    ++propertyVersion_;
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

void Widget::setLoaded(bool value) {
    loaded_ = value;
}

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

bool Widget::hitTestCore(Point localPoint,
                         const HitTestOptions& options,
                         HitTestResult& result) const {
    (void)options;
    const bool hit = !hitTestShape_.isEmpty() ? hitTestShape_.contains(localPoint)
                                              : insideRect(localBounds(), localPoint);
    if (hit) {
        result.inside = true;
        result.localPoint = localPoint;
    }
    return hit;
}

HitTestResult Widget::hitTest(Point localPoint, const HitTestOptions& options) const {
    HitTestResult result;
    if ((!visible_ && !options.includeInvisible) || !hitTestVisible_) {
        return result;
    }

    Point point = localPoint;
    if (!(transform_ == Transform2D::identity())) {
        const Transform2D effective =
            Transform2D::around(transformOrigin_.resolve(localBounds()), transform_);
        const std::optional<Transform2D> inverse = effective.inverse();
        if (!inverse.has_value()) {
            return result;
        }
        point = inverse->transformPoint(point);
    }

    // Anything outside the clip cannot be hit, children included.
    if (clipToBounds_ && !insideRect(localBounds(), point)) {
        return result;
    }
    if (!clip_.isEmpty() && !clip_.contains(point)) {
        return result;
    }

    const std::vector<Widget*> ordered = paintOrder(children_);
    for (auto child = ordered.rbegin(); child != ordered.rend(); ++child) {
        const Rect bounds = (*child)->layoutBounds();
        const Point childPoint{point.x - bounds.x, point.y - bounds.y};
        HitTestResult childHit = (*child)->hitTest(childPoint, options);
        if (childHit) {
            return childHit;
        }
    }

    HitTestResult self;
    if (hitTestCore(point, options, self)) {
        self.target = acquire(const_cast<Widget*>(this));
        self.localPoint = point;
        return self;
    }
    return result;
}

TypeId Widget::typeId() const noexcept {
    return typeIdOf<Widget>();
}

Widget::operator Element() const {
    std::vector<Element> elements;
    elements.reserve(children_.size());
    for (const Ref<Widget>& child : children_) {
        elements.push_back(static_cast<Element>(*child));
    }
    return detail::ElementAccess::make(
        typeId(), key_, propertyVersion_, std::move(elements), snapshotPayload());
}

std::shared_ptr<const detail::ElementPayload> Widget::snapshotPayload() const {
    return nullptr;
}

void Widget::applyElement(const detail::ElementPayload& payload) {
    // The base widget carries no declarative properties; controls override this.
    (void)payload;
}

namespace detail {

Size measureWidget(Widget& widget, Size availableSize) {
    if (!widget.visible_) {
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
        return grow(widget.desiredSize_, widget.margin_);
    }

    const Size content = widget.measure(shrink(availableSize, widget.margin_));
    ++widget.measureCount_;
    Size desired = grow(content, widget.padding_);
    desired.width = clampExtent(desired.width, widget.minWidth_, widget.maxWidth_);
    desired.height = clampExtent(desired.height, widget.minHeight_, widget.maxHeight_);
    widget.desiredSize_ = desired;
    widget.measuredAvailableSize_ = availableSize;
    widget.measuredVersion_ = widget.measureVersion_;
    widget.measuredDpiScale_ = widget.dpiScale_;
    widget.measureDirty_ = false;
    return grow(desired, widget.margin_);
}

void arrangeWidget(Widget& widget, Rect slot) {
    const Rect slotWithoutMargin = deflate(slot, widget.margin_);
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

    widget.layoutBounds_ = Rect{x, y, width, height};
    widget.arrangeDirty_ = false;
    widget.arrange(widget.layoutBounds_);
}

void paintWidget(Widget& widget, PaintContext& context) {
    if (!widget.visible_ || !(widget.opacity_ > 0.0f)) {
        return;
    }
    widget.ensureOwnDisplayList();

    // The recording is in the widget's local space; the slot offset, the render
    // transform (about its origin) and the group opacity go on top of it here, so
    // a compositor-only change never re-records anything.
    const Rect local = widget.localBounds();
    const Point origin = widget.transformOrigin_.resolve(local);
    const Transform2D localToParent =
        Transform2D::around(origin, widget.transform_)
            .then(Transform2D::translation(Point{widget.layoutBounds_.x, widget.layoutBounds_.y}));
    const float opacity = std::clamp(widget.opacity_, 0.0f, 1.0f);
    const bool layered = opacity < 1.0f;
    const bool clipped = widget.clipToBounds_ && local.width > 0.0f && local.height > 0.0f;
    const bool clipShape = !widget.clip_.isEmpty();

    detail::PaintAccess::pushTransform(context, localToParent);
    if (layered) {
        context.pushLayer(opacity);
    }
    if (clipped) {
        context.pushClip(detail::rectShape(local));
    }
    if (clipShape) {
        context.pushClip(widget.clip_);
    }
    detail::PaintAccess::play(context, widget.ownDisplayList_, Transform2D::identity());
    for (Widget* child : paintOrder(widget.children_)) {
        paintWidget(*child, context);
    }
    if (clipShape) {
        context.popClip();
    }
    if (clipped) {
        context.popClip();
    }
    if (layered) {
        context.popLayer();
    }
    detail::PaintAccess::popTransform(context);
    widget.paintDirty_ = false;
}

} // namespace detail

void Widget::recordOwnDisplayList() {
    const Rect local = localBounds();
    const DisplayListKey key{paintVersion_, arrangeVersion_, dpiScale_, local.width, local.height};
    PaintContext context(Size{local.width, local.height}, dpiScale_, key);
    paint(context);
    ownDisplayList_ = context.finish();
    ownDisplayListKey_ = key;
    hasOwnDisplayList_ = true;
}

void Widget::ensureOwnDisplayList() {
    const Rect local = localBounds();
    const DisplayListKey key{paintVersion_, arrangeVersion_, dpiScale_, local.width, local.height};
    if (hasOwnDisplayList_ && ownDisplayListKey_ == key) {
        return;
    }
    recordOwnDisplayList();
}

} // namespace jewel
