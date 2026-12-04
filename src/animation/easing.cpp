#include <jewel/animation/easing.hpp>

#include <cmath>

namespace jewel::anim {

namespace {

// 二分求解的迭代次数：32 次把区间压到 2.3e-10，远超 8 位输出的需要，且步数固定，
// 因此同一进度在任何机器上得到同一个值。
constexpr int kSolveSteps = 32;

// 三次贝塞尔在一个轴上的分量，端点固定为 0 与 1。
float bezierComponent(float first, float second, float u) noexcept {
    const float v = 1.0f - u;
    return 3.0f * v * v * u * first + 3.0f * v * u * u * second + u * u * u;
}

// 单位质量的阻尼弹簧响应，未归一化。
float springResponse(float t, float stiffness, float damping) noexcept {
    const float omega = std::sqrt(stiffness);
    const float zeta = damping / (2.0f * omega);
    if (zeta < 1.0f) {
        const float damped = omega * std::sqrt(1.0f - zeta * zeta);
        // 阻尼比逼近 1 时 damped 会趋近 0，正弦项除以它会把误差放大，此处退化为临界曲线。
        if (damped > 1.0e-3f) {
            const float decay = std::exp(-zeta * omega * t);
            return 1.0f - decay * (std::cos(damped * t) +
                                   (zeta * omega / damped) * std::sin(damped * t));
        }
    }
    // 临界与过阻尼：用临界阻尼的极限形式，避免除零，曲线单调逼近 1。
    const float decay = std::exp(-omega * t);
    return 1.0f - decay * (1.0f + omega * t);
}

} // namespace

float Easing::operator()(float progress) const noexcept {
    // 用 `!(progress > 0)` 同时挡住 NaN 与负数。
    if (!(progress > 0.0f)) {
        return 0.0f;
    }
    if (progress >= 1.0f) {
        return 1.0f;
    }
    if (isLinear()) {
        return progress;
    }
    if (kind_ == Kind::Spring) {
        // 按落点归一化：曲线在 t = 1 正好到达目标值，超出部分只是中途的回弹。
        const float end = springResponse(1.0f, stiffness_, damping_);
        if (!(std::fabs(end) > 1.0e-4f)) {
            return progress;
        }
        return springResponse(progress, stiffness_, damping_) / end;
    }
    // x(u) 在控制点 x 落在 0..1 时单调递增，二分即可反解；比牛顿法多几次迭代但不会发散。
    float low = 0.0f;
    float high = 1.0f;
    float u = progress;
    for (int step = 0; step < kSolveSteps; ++step) {
        u = 0.5f * (low + high);
        if (bezierComponent(x1_, x2_, u) < progress) {
            low = u;
        } else {
            high = u;
        }
    }
    return bezierComponent(y1_, y2_, u);
}

} // namespace jewel::anim
