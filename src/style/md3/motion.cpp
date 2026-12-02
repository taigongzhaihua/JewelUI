// MD3 motion tokens (design 08 §5.6): durations plus the cubic-bezier control points
// the animation system evaluates. Reduced motion scales the durations, never the curves.

#include "md3_tokens.hpp"

namespace jewel::style::md3::detail {

std::array<MotionSpec, kMotionTokenCount> motion() {
    return {
        motionStep(500, Easing{0.2f, 0.0f, 0.0f, 1.0f}),  // Emphasized
        motionStep(400, Easing{0.05f, 0.7f, 0.1f, 1.0f}), // EmphasizedDecelerate
        motionStep(200, Easing{0.3f, 0.0f, 0.8f, 0.15f}), // EmphasizedAccelerate
        motionStep(300, Easing{0.2f, 0.0f, 0.0f, 1.0f}),  // Standard
        motionStep(250, Easing{0.0f, 0.0f, 0.0f, 1.0f}),  // StandardDecelerate
        motionStep(200, Easing{0.3f, 0.0f, 1.0f, 1.0f}),  // StandardAccelerate
        motionStep(200, Easing::linear()),                // Linear
    };
}

} // namespace jewel::style::md3::detail
