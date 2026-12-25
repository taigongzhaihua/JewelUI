// Jewel Everyday 高度表（设计 10 §2.4）。阴影只用于浮层：Level1 轻浮起卡片/FAB、
// Level2 Tooltip、Level3 菜单/Snackbar、Level4 Dialog；Level5 与 Level4 同档，
// 表示最顶层的浮层。更大的模糊半径配合更低的 alpha 得到柔和的中性冷墨阴影；
// surfaceTint 保持 0，不为表面或阴影混入强调色。

#include "everyday_tokens.hpp"

namespace jewel::style::everyday::detail {

std::array<ElevationStyle, kElevationCount> elevation() {
    return {
        elevationStep(0.0f, 0.0f, 0.00f, 0.0f),   // Level0：常规控件、平面卡片
        elevationStep(18.0f, 4.0f, 0.09f, 0.0f),  // Level1：轻浮起卡片、FAB
        elevationStep(22.0f, 5.0f, 0.12f, 0.0f),  // Level2：Tooltip
        elevationStep(32.0f, 10.0f, 0.15f, 0.0f), // Level3：菜单、Snackbar
        elevationStep(48.0f, 16.0f, 0.19f, 0.0f), // Level4：Dialog
        elevationStep(48.0f, 16.0f, 0.19f, 0.0f), // Level5：最顶层浮层，与 Dialog 同档
    };
}

} // namespace jewel::style::everyday::detail
