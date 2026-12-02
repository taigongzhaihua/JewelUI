// MD3 shape scale (design 08 §5.3). `Full` is a ratio, not a length: a pill button is
// resolved against the control's shorter side by `ShapeTokens::radius(scale, side)`.

#include "md3_tokens.hpp"

namespace jewel::style::md3::detail {

ShapeTokens shape() {
    return ShapeTokens{0.0f, 4.0f, 8.0f, 12.0f, 16.0f, 28.0f, 0.5f};
}

} // namespace jewel::style::md3::detail
