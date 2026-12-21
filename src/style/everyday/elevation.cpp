// Jewel Everyday 高度表（设计 10 §2.4）。阴影只用于浮层：Level1 轻浮起卡片/FAB、
// Level2 Tooltip、Level3 菜单/Snackbar、Level4 Dialog；Level5 与 Level4 同档，
// 表示最顶层的浮层。表面不做主色色调（tint = 0），保持内容优先的平涂表面。

#include "everyday_tokens.hpp"

namespace jewel::style::everyday::detail {

std::array<ElevationStyle, kElevationCount> elevation() {
    return {
        elevationStep(0.0f, 0.0f, 0.00f, 0.0f),  // Level0：常规控件、平面卡片
        elevationStep(8.0f, 2.0f, 0.10f, 0.0f),  // Level1：轻浮起卡片、FAB
        elevationStep(8.0f, 2.0f, 0.15f, 0.0f),  // Level2：Tooltip
        elevationStep(16.0f, 6.0f, 0.18f, 0.0f), // Level3：菜单、Snackbar
        elevationStep(24.0f, 8.0f, 0.22f, 0.0f), // Level4：Dialog
        elevationStep(24.0f, 8.0f, 0.22f, 0.0f), // Level5：最顶层浮层，与 Dialog 同档
    };
}

} // namespace jewel::style::everyday::detail
