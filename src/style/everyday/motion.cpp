// Jewel Everyday 动效 token（设计 10 §3.2）。语义 token 取文档里最主要的几档时长与
// 曲线；各控件更细的进出差异在视觉实现中直接引用文档数值。除表示“不插值标记”的
// Linear 外，其余 token 都是非线性的减速、加速或缓入缓出曲线。减少动效由主题把时长
// 缩放到 0，视觉实现据此停用波纹与可选过渡。

#include "everyday_tokens.hpp"

namespace jewel::style::everyday::detail {

std::array<MotionSpec, kMotionTokenCount> motion() {
    return {
        motionStep(260, kEaseInOut),      // Emphasized：共享指示条、导航展开与收起
        motionStep(220, kEaseOut),        // EmphasizedDecelerate：展开、进度更新
        motionStep(180, kEaseIn),         // EmphasizedAccelerate：收起
        motionStep(160, kEaseInOutSine),  // Standard：选择背景、开关与滑块
        motionStep(140, kEaseOutQuint),   // StandardDecelerate：hover 进入、浮层打开
        motionStep(120, anim::InQuad),    // StandardAccelerate：浮层关闭
        motionStep(100, anim::Easing{}),  // Linear：交叉淡化与不插值标记
    };
}

} // namespace jewel::style::everyday::detail
