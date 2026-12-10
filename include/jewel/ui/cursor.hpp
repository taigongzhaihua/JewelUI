#pragma once

/// @file
/// @brief 指针形状 `CursorShape`：控件声明"指针停在我上面时该显示什么"。

#include <cstdint>

namespace jewel {

/// @brief 指针形状。
///
/// 只选**形状**：颜色、大小与动画由系统的指针方案决定，平台取到的就是用户在辅助功能里
/// 设定的那一套，因此应用不需要也不应该自绘指针。
///
/// 形状沿控件树继承：子控件没有表态时用最近一个表态的祖先的形状，一路没有就是箭头。
enum class CursorShape : std::uint8_t {
    Default,          ///< 不表态：沿用祖先，最终是箭头。
    Arrow,            ///< 箭头（显式要求，用于在 I 型区域里清掉 I 型）。
    IBeam,            ///< I 型：文本可选择或可编辑。
    Hand,             ///< 手型：可点击的链接。
    Crosshair,        ///< 十字：绘图、取色。
    ResizeHorizontal, ///< 左右缩放。
    ResizeVertical,   ///< 上下缩放。
    NotAllowed,       ///< 禁止操作。
};

} // namespace jewel
