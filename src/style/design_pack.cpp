// // token 表本身属于设计语言包（见 src/style/md3）。这里保留模式承诺的行为：
// // 把形状步骤解析为半径、把状态解析为透明度。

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
