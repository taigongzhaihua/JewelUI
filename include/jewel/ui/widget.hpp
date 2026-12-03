#pragma once

// MSVC reports 199711L for __cplusplus unless /Zc:__cplusplus is passed.
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/binding.hpp>
#include <jewel/core/dispatcher_object.hpp>
#include <jewel/core/export.hpp>
#include <jewel/core/ref.hpp>
#include <jewel/core/subscription.hpp>
#include <jewel/graphics/geometry.hpp>
#include <jewel/graphics/shape.hpp>
#include <jewel/graphics/transform.hpp>
#include <jewel/style/theme.hpp>
#include <jewel/ui/command.hpp>
#include <jewel/ui/element.hpp>
#include <jewel/ui/input.hpp>
#include <jewel/ui/paint_context.hpp>
#include <jewel/ui/property_key.hpp>

#include <any>
#include <cstdint>
#include <functional>
#include <initializer_list>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace jewel {

class Widget;

namespace detail {
class WidgetAccess;
class InputAccess;
class HitTestAccess;
struct ElementPayload;

/// One property's observers (design 05 §3.4). Owned by the widget and created on
/// first use, so a property nobody observes costs nothing.
///
/// Derives from `SubscriptionSource` so the handle that `observeProperty` returns
/// removes its entry when it goes away.
class PropertyObserverList : public SubscriptionSource {
public:
    PropertyObserverList() = default;

    /// Registers `observer` for `key` and returns its id.
    std::uint64_t add(const PropertyKeyBase& key, std::function<void(const Widget&)> observer);

    /// Runs every observer of `key` with the widget's current value.
    void notify(const PropertyKeyBase& key, const Widget& widget) const;

    void removeSubscription(std::uint64_t id) noexcept override;

private:
    struct Entry {
        std::uint64_t id = 0;
        const PropertyKeyBase* key = nullptr;
        std::function<void(const Widget&)> observer;
    };

    std::vector<Entry> entries_;
    std::uint64_t nextId_ = 1;
};

/// Framework layout/paint entry points. Widgets keep `measure`/`arrange`/`paint`
/// protected, so only the layout pass, the renderer and the tests call these.
Size measureWidget(Widget& widget, Size availableSize);
void arrangeWidget(Widget& widget, Rect slot);
void paintWidget(Widget& widget, PaintContext& context);
} // namespace detail
enum class HorizontalAlignment { Left, Center, Right, Stretch };
enum class VerticalAlignment { Top, Center, Bottom, Stretch };

/// Knobs for hit testing; the defaults describe a normal pointer query.
struct HitTestOptions {
    /// Also hit widgets whose `visible()` is false. Debug tools use it; the input
    /// system never does.
    bool includeInvisible = false;
};

/// Result of a hit test. `target` is empty when nothing was hit.
struct HitTestResult;

/// Retained object of the UI tree: visual properties, the two pass layout
/// protocol, hit testing and invalidation.
///
/// Widgets belong to the UI thread (they are `DispatcherObject`s). Visual setters
/// only record values and mark the matching invalidation channel; no theme, font,
/// texture or layout work happens until the widget is mounted and a layout pass
/// runs, which is what keeps declarative building cheap.
///
/// Every setter is a no-op when the value does not change, so rebuilding a view
/// with the same properties never schedules work.
class JEWEL_API Widget : public DispatcherObject {
public:
    explicit Widget(Dispatcher& dispatcher);
    ~Widget() override;

    Widget(const Widget&) = delete;
    Widget& operator=(const Widget&) = delete;

    // Appearance and compositing. These mark the visual channel only: the layout
    // does not change, so the compositor can animate them without a new layout.
    /// Invisible widgets are skipped by layout, paint and hit testing.
    Widget& visible(bool value);
    /// Clamped to 0..1; 0 also skips painting.
    Widget& opacity(float value);
    /// Render transform: does not affect the size the parent allocated.
    Widget& transform(Transform2D value);
    /// Centre for the render transform, relative to the bounds (default 0.5, 0.5).
    Widget& transformOrigin(TransformOrigin value);
    /// Clips the subtree to this widget's bounds in addition to `clip`.
    Widget& clipToBounds(bool value);
    /// Analytic clip shape in local coordinates; an empty shape removes it.
    Widget& clip(Shape value);

    // Hit testing.
    /// Custom hit geometry in local coordinates; empty means "the layout bounds".
    Widget& hitTestShape(Shape value);
    /// False makes this widget and its subtree transparent to the pointer.
    Widget& hitTestVisible(bool value);

    // Layout inputs.
    /// Space reserved around the widget; affects the layout.
    Widget& margin(Thickness value);
    /// Space between the bounds and the content; affects the widget's own size.
    Widget& padding(Thickness value);
    Widget& horizontalAlignment(HorizontalAlignment value);
    Widget& verticalAlignment(VerticalAlignment value);
    Widget& minWidth(float value);
    Widget& maxWidth(float value);
    Widget& minHeight(float value);
    Widget& maxHeight(float value);

    // Declarative children (design 05 §2.2).
    /// Replaces the declared children. Each entry is a control converted to an
    /// element, so the list is heterogeneous; only builders use this. A mounted
    /// widget's children come from the reconciler, not from here.
    Widget& children(std::initializer_list<Element> value);
    /// Children declared on this builder; empty for a mounted widget.
    std::span<const Element> declaredChildren() const noexcept { return declaredChildren_; }

    // Theme (design 05 §8.2).
    /// Theme this widget paints with: its own override, the nearest ancestor's, or
    /// the default snapshot before the tree is mounted. Controls read every colour,
    /// font and radius from here.
    const Theme& theme() const noexcept;
    /// Overrides the theme for this widget and its subtree. A new snapshot can change
    /// fonts and brushes, so measure and paint invalidate downwards.
    Widget& theme(Theme value);
    /// True when this widget itself carries an override (ancestors may still).
    bool hasThemeOverride() const noexcept { return themeOverride_; }

    // Properties (design 05 §3.4). Setters, `Element` values and bindings all write
    // through a key, which owns the invalidation channel; nothing writes a property
    // behind the key's back.
    /// Writes one property through its key and notifies observers when it changed.
    template <class T>
    Widget& setProperty(const PropertyKey<T>& key, T value) {
        if (key.write(*this, value)) {
            notifyPropertyChanged(key);
        }
        return *this;
    }

    /// Reads one property through its key.
    template <class T>
    T getProperty(const PropertyKey<T>& key) const {
        return key.read(*this);
    }

    /// Observes one property. The handler runs once per actual change, whichever path
    /// wrote it; TwoWay bindings and `TemplateBinding` are built on this.
    template <class T, class Handler>
    Subscription observeProperty(const PropertyKey<T>& key, Handler&& handler) {
        const PropertyKey<T>* keyPointer = &key;
        std::function<void(const T&)> callback = std::forward<Handler>(handler);
        return addPropertyObserver(
            key, [keyPointer, callback = std::move(callback)](const Widget& widget) {
                callback(keyPointer->read(widget));
            });
    }

    /// Keeps `subscriptions` alive for `key`, replacing every binding that was there.
    /// The reconciler applies `Element` bindings through this, so a rebuild reuses the
    /// subscriptions instead of stacking new ones per frame; a writable binding keeps
    /// two (source → widget and widget → source).
    void trackBinding(const PropertyKeyBase& key, std::vector<Subscription> subscriptions);

    /// Non-owning handle for callbacks that must not keep this widget alive. Only
    /// meaningful for a widget the tree already owns.
    WeakRef<Widget> weakSelf() noexcept;

    /// Runs the observers of one property; called by every write path that went
    /// through a key. Public because the reconciler applies type-erased values and
    /// cannot call the typed `setProperty`.
    void notifyPropertyChanged(const PropertyKeyBase& key);

    // Attached layout properties (design 05 §5.2).
    /// Value of an attached property set by a container, or `fallback` when unset.
    /// The tag identifies the property; containers expose typed accessors on top.
    template <class T>
    T attachedOr(TypeId property, const T& fallback = T{}) const {
        return fromAttached(property, fallback);
    }

    /// Stores an attached property and schedules a layout pass. Invalidation walks
    /// up the tree, so the container that reads it remeasures. Setting the value a
    /// second time is a no-op.
    template <class T>
    Widget& attached(TypeId property, T value) {
        storeAttachedValue(property, toAttached(value));
        return *this;
    }

    // Identity and bookkeeping.
    /// Stable identity among siblings, used by the reconciler (M3-S3.2).
    Widget& key(std::string_view value);
    /// Arbitrary user data; not used by the framework.
    Widget& tag(std::any value);
    /// Paint order inside the parent; higher paints later.
    Widget& zIndex(int value);

    // Queries.
    bool isLoaded() const noexcept { return loaded_; }

    bool isVisible() const noexcept { return visible_; }

    float opacity() const noexcept { return opacity_; }

    Transform2D transform() const noexcept { return transform_; }

    TransformOrigin transformOrigin() const noexcept { return transformOrigin_; }

    bool clipToBounds() const noexcept { return clipToBounds_; }

    const Shape& clip() const noexcept { return clip_; }

    const Shape& hitTestShape() const noexcept { return hitTestShape_; }

    bool hitTestVisible() const noexcept { return hitTestVisible_; }

    Thickness margin() const noexcept { return margin_; }

    Thickness padding() const noexcept { return padding_; }

    HorizontalAlignment horizontalAlignment() const noexcept { return horizontalAlignment_; }

    VerticalAlignment verticalAlignment() const noexcept { return verticalAlignment_; }

    float minWidth() const noexcept { return minWidth_; }

    float maxWidth() const noexcept { return maxWidth_; }

    float minHeight() const noexcept { return minHeight_; }

    float maxHeight() const noexcept { return maxHeight_; }

    std::string_view key() const noexcept { return key_; }

    const std::any& tag() const noexcept { return tag_; }

    int zIndex() const noexcept { return zIndex_; }

    /// Size the last measure pass produced, margins excluded.
    Size desiredSize() const noexcept { return desiredSize_; }

    /// Arranged rectangle in the parent's coordinates.
    Rect layoutBounds() const noexcept { return layoutBounds_; }

    /// The same rectangle in this widget's own coordinates, i.e. at the origin.
    Rect localBounds() const noexcept {
        return Rect{0.0f, 0.0f, layoutBounds_.width, layoutBounds_.height};
    }

    /// DPI scale of the window this widget is mounted in; 1.0 before mounting.
    float dpiScale() const noexcept { return dpiScale_; }

    /// Bumped by the matching invalidation; the layout and paint passes compare
    /// them against the values they cached.
    std::uint64_t measureVersion() const noexcept { return measureVersion_; }

    std::uint64_t arrangeVersion() const noexcept { return arrangeVersion_; }

    std::uint64_t paintVersion() const noexcept { return paintVersion_; }

    /// Compositor-only version: bumped by opacity/transform/clip changes.
    std::uint64_t visualVersion() const noexcept { return visualVersion_; }

    /// Bumped by every invalidation, so `Element::version()` can see all of them.
    std::uint64_t propertyVersion() const noexcept { return propertyVersion_; }

    bool isMeasureDirty() const noexcept { return measureDirty_; }

    bool isArrangeDirty() const noexcept { return arrangeDirty_; }

    bool isPaintDirty() const noexcept { return paintDirty_; }

    /// How many times this widget's own `measure()` ran. The layout cache keeps
    /// this flat across passes when the inputs do not change.
    std::uint64_t measureCount() const noexcept { return measureCount_; }

    /// Constraint the cached `desiredSize()` was computed with.
    Size measuredAvailableSize() const noexcept { return measuredAvailableSize_; }

    /// Drawing this widget recorded for itself, children excluded (design 05 §6.2).
    /// Empty until the first paint pass; re-recorded only when the display list key
    /// changes, so opacity/transform/clip edits reuse the recording.
    const DisplayList& ownDisplayList() const noexcept { return ownDisplayList_; }

    /// Parent in the tree, or null for a root. Not owning.
    Widget* parent() const noexcept;

    std::span<const Ref<Widget>> children() const noexcept { return children_; }

    /// Hits this widget's subtree. `localPoint` is in this widget's coordinates;
    /// children are tested back to front, then the widget itself.
    HitTestResult hitTest(Point localPoint, const HitTestOptions& options = {}) const;

    // Input. Widgets opt in by overriding the matching handler; the router
    // (M3-S3.5) walks the tree and converts coordinates before calling them.
    /// Pointer capture: while captured, moves and releases go to this widget even
    /// when the pointer leaves it. `capturePointer` is a no-op outside a shown
    /// window.
    void capturePointer();
    void releasePointer();
    /// True while this widget holds the pointer capture of its window.
    bool hasPointerCapture() const;

    // Invalidation. Each channel has its own version, so a property change only
    // schedules the work it actually needs.
    void invalidateMeasure();
    void invalidateArrange();
    void invalidatePaint();
    void invalidateVisual();

    /// Snapshots this widget as a declarative element (design 05 §2.2).
    operator Element() const;

    /// Type tag used by `Element` and the reconciler.
    virtual TypeId typeId() const noexcept;

protected:
    /// Detached construction for declarative builders: there is no dispatcher, so
    /// setters only record values and the element snapshot reports version 0 (the
    /// reconciler then always applies the payload). A reconciled widget is created
    /// attached through the factory instead.
    Widget() noexcept = default;

    /// Computes the content size for `availableSize`. `measureWidget` has already
    /// removed this widget's margin; padding is still included, so a container
    /// subtracts it with `contentConstraint()` and the framework adds it back to
    /// the returned size. The default asks the children nothing and returns an
    /// empty size.
    virtual Size measure(Size availableSize);
    /// Places the children inside `finalRect`, which is this widget's bounds in the
    /// parent's coordinates. Children are arranged in this widget's own coordinates,
    /// i.e. `contentSlot()`. The default does nothing; containers override it and
    /// call `detail::arrangeWidget` for each child.
    virtual void arrange(Rect finalRect);
    /// Emits this widget's own drawing. Children are painted afterwards by the
    /// traversal, so they cover the parent.
    virtual void paint(PaintContext& context);

    /// Installs the command the element carried (design 05 §7.5). Controls that can
    /// act on one override it; the default ignores it.
    virtual void applyCommand(const Command& command) { (void)command; }

    /// False when the widget's own `paint()` must not run because something else
    /// draws it: a control with a template instance paints through that tree.
    virtual bool paintsOwnVisual() const { return true; }

    /// Extra hit geometry on top of the bounds and clip. The default accepts any
    /// point inside `hitTestShape()` (or the local bounds when it is empty).
    virtual bool
    hitTestCore(Point localPoint, const HitTestOptions& options, HitTestResult& result) const;

    /// Routed input handlers. The default does nothing; `args.target` is this
    /// widget, `args.phase` says which leg of the route is running. Set
    /// `args.handled` to stop the route.
    virtual void onPointerEvent(PointerEventArgs& args);
    virtual void onKeyEvent(KeyEventArgs& args);
    /// Text produced by the keyboard/IME, delivered to the focused widget only.
    virtual void onTextInput(TextInputEventArgs& args);
    /// Focus entering (`args.focused`) or leaving this widget.
    virtual void onFocusChanged(FocusEventArgs& args);

    /// Replaces the child list. The parent owns its children; the previous ones
    /// lose their parent link.
    void setChildren(std::vector<Ref<Widget>> children);

    /// `availableSize` minus this widget's padding: the box `measure()` sizes its
    /// content in. Every container uses this instead of subtracting padding by hand.
    Size contentConstraint(Size availableSize) const noexcept {
        return padding_.shrink(availableSize);
    }

    /// This widget's own box minus padding, in local coordinates: where `arrange()`
    /// places its children.
    Rect contentSlot() const noexcept { return padding_.deflate(localBounds()); }

    /// Called by the framework when the widget joins or leaves a mounted tree.
    void setLoaded(bool value);
    /// DPI of the hosting window; the framework sets it before layout.
    void setDpiScale(float value);
    /// Clears the dirty flags after a successful pass.
    void clearMeasureDirty();
    void clearArrangeDirty();
    void clearPaintDirty();

    /// Declares the type tag of a widget class: `typeIdOf<MyControl>()` yields a
    /// tag unique to `MyControl`.
    ///
    /// Uniqueness comes from the *address* of the static, never from its value: a
    /// function local static in a function template is one object per instantiation,
    /// so `typeIdOf<A>()` and `typeIdOf<B>()` point at different objects. `Self` is
    /// deliberately unused in the body — it exists only to force a distinct
    /// instantiation, so dropping the template parameter (or passing the same type
    /// from two classes, e.g. a shared base) makes every tag compare equal.
    /// Instantiations have vague linkage, so all translation units of one binary see
    /// the same address; across a DLL boundary they would not.
    template <class Self>
    static TypeId typeIdOf() noexcept {
        static const char tag = 0;
        return TypeId(&tag);
    }

    /// Property snapshot for the reconciler. Only behaviour travels here now: data
    /// properties are keys (design 05 §3.4) and a callback has no equality to compare.
    virtual std::shared_ptr<const detail::ElementPayload> snapshotPayload() const;
    /// Appends this widget's property table to the element the builder produces
    /// (design 05 §3.4). Called once per build with one vector, so a widget with many
    /// properties does not copy the element once per property.
    virtual void collectProperties(std::vector<PropertyEntry>& properties) const;
    /// Applies a declarative snapshot to this widget; the reconciler calls it when
    /// the element version changed since the last apply.
    virtual void applyElement(const detail::ElementPayload& payload);

private:
    friend Size detail::measureWidget(Widget& widget, Size availableSize);
    friend void detail::arrangeWidget(Widget& widget, Rect slot);
    friend void detail::paintWidget(Widget& widget, PaintContext& context);
    friend class detail::WidgetAccess;
    friend class detail::InputAccess;
    friend class detail::HitTestAccess;

    /// Bumps every version and flag; the reconciler's element identity.
    void bumpPropertyVersion();
    /// Writes an attached property; invalidates only when the value changed.
    void storeAttachedValue(TypeId property, AttachedValue value);
    /// Stored value of `property`, empty when unset.
    AttachedValue storedAttached(TypeId property) const noexcept;

    /// Maps a typed attached value onto the comparable storage form.
    template <class T>
    static AttachedValue toAttached(T value) noexcept {
        if constexpr (std::is_enum_v<T>) {
            return AttachedValue(
                static_cast<std::int64_t>(static_cast<std::underlying_type_t<T>>(value)));
        } else if constexpr (std::is_floating_point_v<T>) {
            return AttachedValue(static_cast<float>(value));
        } else {
            return AttachedValue(static_cast<std::int64_t>(value));
        }
    }

    /// Reads an attached value back as `T`, `fallback` when unset or of another kind.
    template <class T>
    T fromAttached(TypeId property, const T& fallback) const noexcept {
        const AttachedValue stored = storedAttached(property);
        if (stored.isEmpty()) {
            return fallback;
        }
        if constexpr (std::is_enum_v<T>) {
            using Underlying = std::underlying_type_t<T>;
            const auto fallbackValue = static_cast<std::int64_t>(static_cast<Underlying>(fallback));
            return static_cast<T>(static_cast<Underlying>(stored.asInteger(fallbackValue)));
        } else if constexpr (std::is_floating_point_v<T>) {
            return static_cast<T>(stored.asReal(static_cast<float>(fallback)));
        } else {
            return static_cast<T>(stored.asInteger(static_cast<std::int64_t>(fallback)));
        }
    }
    /// Records `paint()` into `ownDisplayList_` and stamps the cache key.
    void recordOwnDisplayList();
    /// Re-records only when the list's inputs moved.
    void ensureOwnDisplayList();
    /// Invalidates measure and paint for this widget and every descendant.
    void invalidateThemeTree();

    /// Registers one type-erased observer; the subscription removes it again.
    Subscription addPropertyObserver(const PropertyKeyBase& key,
                                     std::function<void(const Widget&)> observer);

    std::vector<Ref<Widget>> children_;
    /// Non-owning back pointer; cleared when the widget is detached or its parent
    /// is destroyed, so a widget that outlives the tree sees null.
    Widget* parent_ = nullptr;

    std::string key_;
    std::any tag_;
    /// Attached layout properties set by containers (grid cell, dock side, ...).
    std::vector<std::pair<TypeId, AttachedValue>> attached_;
    /// Children declared on a builder; a mounted widget fills `children_` instead.
    std::vector<Element> declaredChildren_;

    /// Theme of this subtree when `themeOverride_` is set.
    Theme theme_;
    bool themeOverride_ = false;

    /// Bindings the reconciler applied, one slot per property key.
    struct BindingSlot {
        const PropertyKeyBase* key = nullptr;
        std::vector<Subscription> subscriptions;
    };
    std::vector<BindingSlot> bindings_;

    /// Observers per property key; created only when something actually observes.
    std::shared_ptr<detail::PropertyObserverList> observers_;

    Thickness margin_;
    Thickness padding_;
    HorizontalAlignment horizontalAlignment_ = HorizontalAlignment::Stretch;
    VerticalAlignment verticalAlignment_ = VerticalAlignment::Stretch;
    float minWidth_ = 0.0f;
    float maxWidth_ = 0.0f; // 0 = unconstrained
    float minHeight_ = 0.0f;
    float maxHeight_ = 0.0f;

    Transform2D transform_;
    TransformOrigin transformOrigin_;
    Shape clip_;
    Shape hitTestShape_;
    float opacity_ = 1.0f;
    bool visible_ = true;
    bool clipToBounds_ = false;
    bool hitTestVisible_ = true;
    int zIndex_ = 0;

    Size desiredSize_;
    Rect layoutBounds_;
    float dpiScale_ = 1.0f;
    bool loaded_ = false;
    /// Element version the reconciler last applied; 0 means "never applied".
    std::uint64_t appliedVersion_ = 0;

    /// Router of the window this widget is mounted in; only the root carries one
    /// and children reach it through `parent()`.
    InputRouter* inputRouter_ = nullptr;

    /// Cached drawing of this widget alone.
    DisplayList ownDisplayList_;
    DisplayListKey ownDisplayListKey_;
    bool hasOwnDisplayList_ = false;

    /// Measurement cache: the inputs the cached desiredSize_ was produced from.
    Size measuredAvailableSize_;
    std::uint64_t measuredVersion_ = 0;
    float measuredDpiScale_ = 0.0f;
    std::uint64_t measureCount_ = 0;

    std::uint64_t measureVersion_ = 0;
    std::uint64_t arrangeVersion_ = 0;
    std::uint64_t paintVersion_ = 0;
    std::uint64_t visualVersion_ = 0;
    std::uint64_t propertyVersion_ = 0;
    bool measureDirty_ = true;
    bool arrangeDirty_ = true;
    bool paintDirty_ = true;

    // Raw writers behind the property keys below: the old setter bodies. Declared here
    // because a static member initializer may only name members already declared.
    void writeVisible(bool value);
    void writeOpacity(float value);
    void writeTransform(Transform2D value);
    void writeTransformOrigin(TransformOrigin value);
    void writeClipToBounds(bool value);
    void writeClip(Shape value);
    void writeHitTestShape(Shape value);
    void writeHitTestVisible(bool value);
    void writeMargin(Thickness value);
    void writePadding(Thickness value);
    void writeHorizontalAlignment(HorizontalAlignment value);
    void writeVerticalAlignment(VerticalAlignment value);
    void writeMinWidth(float value);
    void writeMaxWidth(float value);
    void writeMinHeight(float value);
    void writeMaxHeight(float value);
    void writeZIndex(int value);

public:
    // Property identities (design 05 §3.4). Every visual property of a widget is here:
    // a chained setter, an Element value and a binding all write the same slot.
    static inline const PropertyKey<bool> VisibleKey =
        detail::makeProperty<bool, Widget, &Widget::writeVisible, &Widget::isVisible>(
            "Widget.Visible", Invalidation::Measure);
    static inline const PropertyKey<float> OpacityKey =
        detail::makeProperty<float, Widget, &Widget::writeOpacity, &Widget::opacity>(
            "Widget.Opacity", Invalidation::Visual);
    static inline const PropertyKey<Transform2D> TransformKey =
        detail::makeProperty<Transform2D, Widget, &Widget::writeTransform, &Widget::transform>(
            "Widget.Transform", Invalidation::Visual);
    static inline const PropertyKey<TransformOrigin> TransformOriginKey =
        detail::makeProperty<TransformOrigin,
                             Widget,
                             &Widget::writeTransformOrigin,
                             &Widget::transformOrigin>("Widget.TransformOrigin",
                                                       Invalidation::Visual);
    static inline const PropertyKey<bool> ClipToBoundsKey =
        detail::makeProperty<bool, Widget, &Widget::writeClipToBounds, &Widget::clipToBounds>(
            "Widget.ClipToBounds", Invalidation::Visual);
    static inline const PropertyKey<bool> HitTestVisibleKey =
        detail::makeProperty<bool, Widget, &Widget::writeHitTestVisible, &Widget::hitTestVisible>(
            "Widget.HitTestVisible", Invalidation::None);
    static inline const PropertyKey<Thickness> MarginKey =
        detail::makeProperty<Thickness, Widget, &Widget::writeMargin, &Widget::margin>(
            "Widget.Margin", Invalidation::Measure);
    static inline const PropertyKey<Thickness> PaddingKey =
        detail::makeProperty<Thickness, Widget, &Widget::writePadding, &Widget::padding>(
            "Widget.Padding", Invalidation::Measure);
    static inline const PropertyKey<HorizontalAlignment> HorizontalAlignmentKey =
        detail::makeProperty<HorizontalAlignment,
                             Widget,
                             &Widget::writeHorizontalAlignment,
                             &Widget::horizontalAlignment>("Widget.HorizontalAlignment",
                                                           Invalidation::Measure);
    static inline const PropertyKey<VerticalAlignment> VerticalAlignmentKey =
        detail::makeProperty<VerticalAlignment,
                             Widget,
                             &Widget::writeVerticalAlignment,
                             &Widget::verticalAlignment>("Widget.VerticalAlignment",
                                                         Invalidation::Measure);
    static inline const PropertyKey<float> MinWidthKey =
        detail::makeProperty<float, Widget, &Widget::writeMinWidth, &Widget::minWidth>(
            "Widget.MinWidth", Invalidation::Measure);
    static inline const PropertyKey<float> MaxWidthKey =
        detail::makeProperty<float, Widget, &Widget::writeMaxWidth, &Widget::maxWidth>(
            "Widget.MaxWidth", Invalidation::Measure);
    static inline const PropertyKey<float> MinHeightKey =
        detail::makeProperty<float, Widget, &Widget::writeMinHeight, &Widget::minHeight>(
            "Widget.MinHeight", Invalidation::Measure);
    static inline const PropertyKey<float> MaxHeightKey =
        detail::makeProperty<float, Widget, &Widget::writeMaxHeight, &Widget::maxHeight>(
            "Widget.MaxHeight", Invalidation::Measure);
    static inline const PropertyKey<int> ZIndexKey =
        detail::makeProperty<int, Widget, &Widget::writeZIndex, &Widget::zIndex>(
            "Widget.ZIndex", Invalidation::Visual);

    /// Shapes have no equality, so their keys report a change when geometry is cleared
    /// or set; a different non-empty shape still repaints without notifying.
    static const PropertyKey<Shape> ClipKey;
    static const PropertyKey<Shape> HitTestShapeKey;

private:
    static bool applyClip(Widget& widget, const Shape& value);
    static Shape readClip(const Widget& widget);
    static bool applyHitTestShape(Widget& widget, const Shape& value);
    static Shape readHitTestShape(const Widget& widget);
};

/// Result of a hit test. `target` is empty when nothing was hit.
struct HitTestResult {
    Ref<Widget> target;
    /// Point in the target's local coordinates.
    Point localPoint;
    /// False when the point was outside the target's shape but still inside its
    /// subtree bounds, e.g. a clipped corner region.
    bool inside = false;

    explicit operator bool() const noexcept { return target != nullptr; }
};

namespace detail {

/// Applies `binding` to `key` on `widget` (design 05 §3.4).
///
/// Pushes the current value through the key's write path first, so the very first
/// frame is already bound, then subscribes for updates. Notifications may arrive on
/// any thread while control properties are UI-thread state, so a foreign thread is
/// marshalled through the widget's dispatcher. The handler holds a weak reference:
/// the widget owns the subscription, so a strong one here would be a cycle.
///
/// A writable binding (`TwoWay`/`OneWayToSource`) also listens to the widget: a value
/// the control fills in travels back to the source. `Property<T>` only notifies on a
/// real change, so the loop source → widget → source settles after one round.
template <class T>
void bindPropertyThrough(Widget& widget, const PropertyKey<T>& key, const Binding<T>& binding) {
    widget.setProperty(key, binding.value());

    std::vector<Subscription> subscriptions;
    const PropertyKey<T>* keyPointer = &key;
    const WeakRef<Widget> weak = widget.weakSelf();
    subscriptions.push_back(binding.subscribe([weak, keyPointer](const T& value) {
        if (Ref<Widget> target = weak.lock()) {
            if (target->checkAccess()) {
                target->setProperty(*keyPointer, value);
                return;
            }
            target->dispatcher().post([weak, keyPointer, value] {
                if (Ref<Widget> later = weak.lock()) {
                    later->setProperty(*keyPointer, value);
                }
            });
        }
    }));
    if (binding.canWrite()) {
        subscriptions.push_back(
            widget.observeProperty(key, [binding](const T& value) { binding.write(value); }));
    }
    widget.trackBinding(key, std::move(subscriptions));
}

} // namespace detail

} // namespace jewel
