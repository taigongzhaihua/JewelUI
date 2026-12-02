#pragma once

// MSVC reports 199711L for __cplusplus unless /Zc:__cplusplus is passed.
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/ui/element.hpp>
#include <jewel/ui/widget.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace jewel {

class Control;

/// Visual tree a control instantiates to render itself (design 05 §7.3).
///
/// A template is an ordinary `Element`; the design language supplies the default
/// one and `Control::templateOverride` replaces it. Expanding templates is the
/// reconciler's job (M3-S3.2), so the value only carries the element and its key.
class JEWEL_API ControlTemplate {
public:
    ControlTemplate() noexcept = default;

    explicit ControlTemplate(Element content) noexcept : content_(std::move(content)) {}

    bool isValid() const noexcept { return content_.isValid(); }

    const Element& content() const noexcept { return content_; }

private:
    Element content_;
};

/// A reusable piece of control behavior: input handling, gestures, state
/// machines. Behaviors are attached to a control and receive its lifetime.
class JEWEL_API Behavior {
public:
    virtual ~Behavior();

    Behavior(const Behavior&) = delete;
    Behavior& operator=(const Behavior&) = delete;

    /// Called once the behavior is attached to `control`.
    virtual void onAttached(Control& control) { (void)control; }

    /// Called when the behavior is detached or the control is destroyed.
    virtual void onDetached(Control& control) { (void)control; }

protected:
    Behavior() = default;
};

/// Handle returned by `Control::attach`; detaching consumes it.
class JEWEL_API BehaviorHandle {
public:
    constexpr BehaviorHandle() noexcept = default;

    bool isValid() const noexcept { return id_ != 0; }

    explicit operator bool() const noexcept { return isValid(); }

    friend bool operator==(BehaviorHandle lhs, BehaviorHandle rhs) noexcept {
        return lhs.id_ == rhs.id_;
    }

private:
    friend class Control;

    explicit constexpr BehaviorHandle(std::uint64_t id) noexcept : id_(id) {}

    std::uint64_t id_ = 0;
};

/// Widget with the state a real control needs: enablement, tab order, focus and
/// template/behavior overrides.
///
/// Input routing, focus management and template expansion arrive with their own
/// milestones; this class owns the properties and keeps them invalidation-clean.
class JEWEL_API Control : public Widget {
public:
    ~Control() override;

    Control(const Control&) = delete;
    Control& operator=(const Control&) = delete;

    /// Disabled controls are skipped by hit testing and will not take focus.
    Control& enabled(bool value);
    /// Order inside the parent's tab scope; lower comes first.
    Control& tabIndex(int value);
    /// Whether keyboard focus can land here.
    Control& focusable(bool value);
    /// Element shown as a tooltip; null means none.
    Control& toolTip(Element value);
    /// Template key looked up in the design language's template registry.
    Control& templateKey(std::string_view value);
    /// Replaces the template the control would otherwise use.
    Control& templateOverride(ControlTemplate value);

    bool isEnabled() const noexcept { return enabled_; }

    int tabIndex() const noexcept { return tabIndex_; }

    bool isFocusable() const noexcept { return focusable_; }

    /// True while this control has keyboard focus in its window.
    bool isFocused() const noexcept { return focused_; }

    const Element& toolTip() const noexcept { return toolTip_; }

    std::string_view templateKey() const noexcept { return templateKey_; }

    const ControlTemplate& templateOverride() const noexcept { return templateOverride_; }

    /// Attaches a behavior of type `B`, constructed with `args`. The control owns
    /// it and destroys it on detach or when the control dies.
    template <class B, class... Args>
    BehaviorHandle attach(Args&&... args) {
        static_assert(std::is_base_of_v<Behavior, B>, "attach<T> requires a Behavior type");
        auto behavior = std::make_shared<B>(std::forward<Args>(args)...);
        const BehaviorHandle handle = adoptBehavior(behavior);
        behavior->onAttached(*this);
        return handle;
    }

    /// Detaches a behavior and calls its onDetached.
    void detach(BehaviorHandle handle);

    /// Number of attached behaviors; diagnostics and tests use it.
    std::size_t behaviorCount() const noexcept { return behaviors_.size(); }

protected:
    explicit Control(Dispatcher& dispatcher);
    /// Detached construction for declarative builders.
    Control() noexcept = default;

    /// Called after a new template has been applied; the reconciler sequences this
    /// with template expansion.
    virtual void onApplyTemplate() {}

private:
    friend class detail::InputAccess;

    struct AttachedBehavior {
        BehaviorHandle handle;
        std::shared_ptr<Behavior> behavior;
    };

    BehaviorHandle adoptBehavior(std::shared_ptr<Behavior> behavior);

    std::string templateKey_;
    Element toolTip_;
    ControlTemplate templateOverride_;
    std::vector<AttachedBehavior> behaviors_;
    std::uint64_t nextBehaviorId_ = 1;
    int tabIndex_ = 0;
    bool enabled_ = true;
    bool focusable_ = true;
    bool focused_ = false;
};

} // namespace jewel
