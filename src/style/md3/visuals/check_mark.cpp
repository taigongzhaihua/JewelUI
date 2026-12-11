#include "check_mark.hpp"

namespace jewel::style::md3 {
namespace {

// 16 DIP 参考盒子里的三个点：起笔、折点、收笔。勾的中段略低、两端上扬，与复选框
// 同一个观感，只是盒子更大、线更粗。
constexpr float kStartX = 3.0f;
constexpr float kStartY = 8.5f;
constexpr float kWaistX = 6.5f;
constexpr float kWaistY = 12.0f;
constexpr float kEndX = 13.0f;
constexpr float kEndY = 4.5f;
constexpr float kReferenceSize = 16.0f;

} // namespace

PathShape checkMarkPath(Point origin, float size) {
    const float scale = size / kReferenceSize;
    // 先按参考尺寸归一再乘：16 DIP 时系数正好是 1，坐标与抽出前的常量逐位相同。
    const auto at = [origin, scale](float x, float y) {
        return Point{origin.x + x * scale, origin.y + y * scale};
    };
    return PathShape{.figures = {PathFigure{
                         .startPoint = at(kStartX, kStartY),
                         .segments = {LineSegment{at(kWaistX, kWaistY)},
                                      LineSegment{at(kEndX, kEndY)}},
                         .isClosed = false,
                     }}};
}

} // namespace jewel::style::md3
