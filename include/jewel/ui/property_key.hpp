#pragma once

// MSVC reports 199711L for __cplusplus unless /Zc:__cplusplus is passed.
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/ui/type_id.hpp>

#include <cstdint>
#include <memory>
#include <string_view>
#include <utility>
#include <vector>

namespace jewel {

class Widget;
template <class T>
class Binding;

/// How a property change invalidates the UI pipeline (design 05 §3.4).
///
/// The key declares it once; every write path — a hand written setter, an `Element`
/// value, a `Binding<T>` push — invalidates exactly this channel and nothing else.
enum class Invalidation : std::uint8_t {
    /// The value is not visible (cached geometry inputs, diagnostics).
    None,
    /// Compositor only: opacity, transform, clip.
    Visual,
    /// The widget has to record a new display list.
    Paint,
    /// The value can change the measured size, so paint follows.
    Measure
};

namespace detail {

/// One tag object per value type, addressed for identity (the same trick `TypeId`
/// uses). `PropertyKey<T>` exposes it, so a key never decodes another type's value.
template <class T>
inline const char kPropertyValueTag = 0;

} // namespace detail

/// Type-erased identity and write path of one widget property.
///
/// The base is what `Element` stores and the reconciler applies; controls declare the
/// typed `PropertyKey<T>` form. A property has exactly one key: two keys with the same
/// name are two properties, and the value type is part of the identity.
class JEWEL_API PropertyKeyBase {
public:
    PropertyKeyBase(const PropertyKeyBase&) = delete;
    PropertyKeyBase& operator=(const PropertyKeyBase&) = delete;

    virtual ~PropertyKeyBase();

    std::string_view name() const noexcept { return name_; }

    Invalidation invalidation() const noexcept { return invalidation_; }

    /// Type of the value this key carries.
    TypeId valueType() const noexcept { return valueType_; }

    /// Writes `value`, which has to point at an object of `valueType()`. Returns
    /// true when the value changed.
    virtual bool apply(Widget& widget, const void* value) const = 0;

    /// Applies a `Binding<T>`: pushes its current value and subscribes for updates
    /// (design 05 §3.4). The widget owns the subscription and drops it when the
    /// binding is replaced or the widget is unmounted.
    virtual void applyBinding(Widget& widget, const void* binding) const = 0;

protected:
    PropertyKeyBase(std::string_view name, TypeId valueType, Invalidation invalidation) noexcept
        : name_(name), valueType_(valueType), invalidation_(invalidation) {}

private:
    std::string_view name_;
    TypeId valueType_;
    Invalidation invalidation_;
};

/// One property in an `Element`: an immediate value, or a binding to resolve at mount.
///
/// Both payloads are type-erased and shared, so copying an element stays cheap; `key`
/// knows the type and is the only code that decodes them.
struct PropertyEntry {
    const PropertyKeyBase* key = nullptr;
    /// Typed `T`; set for an immediate value.
    std::shared_ptr<const void> value;
    /// Typed `Binding<T>`; set when the property is bound.
    std::shared_ptr<const void> binding;

    bool isBinding() const noexcept { return binding != nullptr; }
};

/// Typed property key: the single place a property's write, read and bind paths live.
///
/// A control declares one per property and its setter simply calls
/// `widget.setProperty(kText, value)`, so a binding push and a chained setter can
/// never diverge. `binder` is the function that turns a `Binding<T>` into writes; it
/// is supplied as a function pointer so this header stays free of `Widget` and
/// `Binding` (a key is declarable from any header).
template <class T>
class PropertyKey final : public PropertyKeyBase {
public:
    using Applier = bool (*)(Widget& widget, const T& value);
    using Reader = T (*)(const Widget& widget);
    using Binder = void (*)(Widget& widget, const PropertyKey<T>& key, const Binding<T>& binding);

    constexpr PropertyKey(std::string_view name,
                          Applier apply,
                          Reader read,
                          Binder binder,
                          Invalidation invalidation) noexcept
        : PropertyKeyBase(name, TypeId(&detail::kPropertyValueTag<T>), invalidation), apply_(apply),
          read_(read), binder_(binder) {}

    /// True when the write changed the value, which is what gates the notification.
    bool apply(Widget& widget, const void* value) const override {
        return apply_(widget, *static_cast<const T*>(value));
    }

    void applyBinding(Widget& widget, const void* binding) const override {
        binder_(widget, *this, *static_cast<const Binding<T>*>(binding));
    }

    /// Writes `value` through the key's single write path. Setters, `Element`
    /// values and bindings all call this, so none of them can bypass invalidation.
    /// Returns true when the value actually changed.
    bool write(Widget& widget, const T& value) const { return apply_(widget, value); }

    /// Current value of this property on `widget`; the reconciler snapshots with it.
    T read(const Widget& widget) const { return read_(widget); }

private:
    Applier apply_;
    Reader read_;
    Binder binder_;
};

namespace detail {

/// Forward declaration of the binder every ordinary key uses (design 05 §3.4). It is
/// defined in `widget.hpp`, where `Widget` and `Binding` are complete; a key only needs
/// its address, so the declaration here is enough and keeps this header dependency-free.
template <class T>
void bindPropertyThrough(Widget& widget, const PropertyKey<T>& key, const Binding<T>& binding);

/// Builds a `PropertyKey<T>` from a control's raw writer/reader pair.
///
/// A control declares its raw accessors once and then writes one line per property:
///
/// ```cpp
/// static inline const PropertyKey<std::string> TextKey =
///     makeProperty<std::string, TextBlock, &TextBlock::writeText, &TextBlock::text>(
///         "TextBlock.Text", Invalidation::Measure);
/// ```
///
/// The adaptors are captureless lambdas, so they convert to the plain function
/// pointers `PropertyKey<T>` stores; `Write`/`Read` come in as template arguments
/// because a captureless lambda cannot use [locals]. That keeps the key declaration
/// free of per-property glue while still having exactly one write path.
///
/// `Read` has to return by value (`T () const`): a getter returning `const T&` needs a
/// by-value sibling (`textValue()`), which is why the controls keep one.
template <class T, class Self, void (Self::*Write)(T), T (Self::*Read)() const>
constexpr PropertyKey<T> makeProperty(std::string_view name, Invalidation invalidation) {
    constexpr auto applier = +[](Widget& widget, const T& value) -> bool {
        auto& self = static_cast<Self&>(widget);
        const bool changed = !((self.*Read)() == value);
        (self.*Write)(value);
        return changed;
    };
    constexpr auto reader =
        +[](const Widget& widget) -> T { return (static_cast<const Self&>(widget).*Read)(); };
    return PropertyKey<T>{name, applier, reader, &detail::bindPropertyThrough<T>, invalidation};
}

} // namespace detail

/// Appends one immediate value for `key` to a property table (design 05 §3.4). Builders
/// use it so a widget with many properties fills one vector instead of copying the
/// element once per property.
template <class T>
void addProperty(std::vector<PropertyEntry>& properties, const PropertyKey<T>& key, T value) {
    properties.push_back(PropertyEntry{&key, std::make_shared<const T>(std::move(value)), nullptr});
}

} // namespace jewel
