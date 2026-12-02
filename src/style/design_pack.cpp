// The token table itself belongs to a design language pack (see src/style/md3). What
// stays here is the behaviour the schema promises regardless of the pack: resolving a
// shape step to a radius and a state to an alpha.

#include <jewel/style/design_pack.hpp>

#include <algorithm>

namespace jewel::style {

float ShapeTokens::radius(ShapeScale scale) const noexcept {
    switch (scale) {
    case ShapeScale::None:
        return none;
    case ShapeScale::ExtraSmall:
        return extraSmall;
    case ShapeScale::Small:
        return small;
    case ShapeScale::Medium:
        return medium;
    case ShapeScale::Large:
        return large;
    case ShapeScale::ExtraLarge:
        return extraLarge;
    case ShapeScale::Full:
        break;
    }
    return 0.0f;
}

float ShapeTokens::radius(ShapeScale scale, float shorterSide) const noexcept {
    if (scale == ShapeScale::Full) {
        return (std::max)(shorterSide, 0.0f) * fullFactor;
    }
    return radius(scale);
}

float StateLayerTokens::opacity(StateLayer layer) const noexcept {
    switch (layer) {
    case StateLayer::Hover:
        return hover;
    case StateLayer::Focus:
        return focus;
    case StateLayer::Pressed:
        return pressed;
    case StateLayer::Dragged:
        return dragged;
    }
    return 0.0f;
}

} // namespace jewel::style