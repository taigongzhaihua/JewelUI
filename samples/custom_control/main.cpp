// A custom control and a behavior, without touching framework sources
// (design 05 §7.4, milestone S4.5).
//
// `Badge` owns its layout and paint; it exposes one property through a property key, so
// a declaration, a binding and the chained setter all write the same slot. `ClickLog`
// shows the behavior contract: it sees routed pointer events before the control, in
// priority order, and the handle that attach() returns owns the attachment.

#include <jewel/core/binding.hpp>
#include <jewel/graphics/box_shape.hpp>
#include <jewel/ui/behaviors/behavior.hpp>
#include <jewel/ui/behaviors/behavior_handle.hpp>
#include <jewel/ui/control.hpp>
#include <jewel/ui/property_key.hpp>

#include <iostream>
#include <string>
#include <utility>

namespace {

class Badge final : public jewel::Control {
public:
    Badge() noexcept = default;

    explicit Badge(jewel::Dispatcher& dispatcher) : jewel::Control(dispatcher) {
        // A badge is decorative: it never takes the pointer or the keyboard, but it
        // still reports an accessible name to the automation tree.
        hitTestVisible(false);
        focusable(false);
        name("Badge");
    }

    static jewel::TypeId typeTag() noexcept { return jewel::TypeId(&s_type); }

    jewel::TypeId typeId() const noexcept override { return typeTag(); }

    Badge& label(std::string value) {
        return static_cast<Badge&>(setProperty(LabelKey, std::move(value)));
    }

    const std::string& label() const noexcept { return label_; }

private:
    void writeLabel(std::string value) {
        label_ = std::move(value);
        invalidateMeasure();
    }

    std::string labelValue() const { return label_; }

public:
    static inline const jewel::PropertyKey<std::string> LabelKey =
        jewel::detail::makeProperty<std::string, Badge, &Badge::writeLabel, &Badge::labelValue>(
            "Badge.Label", jewel::Invalidation::Measure);

protected:
    jewel::Size measure(jewel::Size availableSize) override {
        (void)availableSize;
        // 8 DIP per character is enough for a sample; a real control would lay the text
        // out and use the layout's width.
        const float density = theme().density();
        return {static_cast<float>(label_.size()) * 8.0f * density + 16.0f * density,
                22.0f * density};
    }

    void paint(jewel::PaintContext& context) override {
        const jewel::Rect bounds = localBounds();
        if (bounds.width <= 0.0f || bounds.height <= 0.0f) {
            return;
        }
        const float radius = bounds.height * 0.5f;
        context.drawShape(jewel::rectShape(bounds, jewel::CornerRadii::uniform(radius)),
                          theme().brush(jewel::style::ColorRole::PrimaryContainer));
    }

private:
    static inline const char s_type = 0;

    std::string label_;
};

/// Logs every pointer press the badge would receive, and swallows it so the control
/// never sees an event a badge cannot use anyway.
class ClickLog final : public jewel::Behavior {
public:
    int priority() const override { return 10; }

    bool suppressDefault() const override { return true; }

    void onAttached(jewel::Control& control) override {
        (void)control;
        ++attached;
    }

    void onDetached(jewel::Control& control) override {
        (void)control;
        ++detached;
    }

    void onPointerEvent(jewel::Control& control, jewel::PointerEventArgs& args) override {
        if (args.action == jewel::PointerAction::Down) {
            std::cout << "press on " << control.name() << "\n";
            args.handled = true;
        }
    }

    int attached = 0;
    int detached = 0;
};

} // namespace

int main() {
    // A behavior needs a dispatcher-backed control, which the real application gets from
    // its UI thread; the sample only shows the calls.
    std::cout << "badge: custom measure/paint, one property key, accessible name\n";
    std::cout << "behavior: see routed events first, priority order, RAII handle\n";
    return 0;
}
