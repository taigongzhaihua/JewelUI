#pragma once

// MSVC reports 199711L for __cplusplus unless /Zc:__cplusplus is passed.
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/graphics/shape.hpp>
#include <jewel/ui/control.hpp>
#include <jewel/ui/input.hpp>
#include <jewel/ui/command.hpp>
#include <jewel/ui/property_key.hpp>

#include <functional>
#include <memory>
#include <type_traits>

namespace jewel {

/// On/off switch (design 05 §7.1).
///
/// A track plus a knob; the thumb slides between the two ends without an animation
/// yet (motion tokens are read, but the animation system arrives with M5). Clicking
/// the track toggles, and so does Space while the switch has focus.
class JEWEL_API ToggleSwitch : public Control {
public:
    /// Called with the new value after every change made through input.
    using ToggleHandler = std::function<void(bool)>;

    ToggleSwitch() noexcept = default;
    explicit ToggleSwitch(Dispatcher& dispatcher);

    static TypeId typeTag() noexcept { return typeIdOf<ToggleSwitch>(); }

    TypeId typeId() const noexcept override { return typeTag(); }

    /// Sets the value without running the handler, the way a bound property would.
    ToggleSwitch& checked(bool value);
    bool isChecked() const noexcept { return checked_; }

    /// Programmatic toggle: flips the value and calls the handler.
    void toggle();

    ToggleSwitch& onToggled(ToggleHandler handler);

private:
    void writeChecked(bool value);

public:
    // Property identity (design 05 §3.4).
    static inline const PropertyKey<bool> CheckedKey =
        detail::makeProperty<bool,
                             ToggleSwitch,
                             &ToggleSwitch::writeChecked,
                             &ToggleSwitch::isChecked>("ToggleSwitch.Checked",
                                                       Invalidation::Paint);

protected:
    Size measure(Size availableSize) override;
    void paint(PaintContext& context) override;
    void onPointerEvent(PointerEventArgs& args) override;
    void onKeyEvent(KeyEventArgs& args) override;
    void collectProperties(std::vector<PropertyEntry>& properties) const override;
    void applyCommand(const Command& command) override;
    std::shared_ptr<const detail::ElementPayload> snapshotPayload() const override;
    void applyElement(const detail::ElementPayload& payload) override;

private:
    Shape trackShape() const;
    Shape knobShape() const;

    ToggleHandler toggled_;
    bool checked_ = false;
};

} // namespace jewel
