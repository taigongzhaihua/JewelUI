#pragma once

/// @file
/// @brief 语义颜色角色、字号/形状/高度/状态层/动效 token 的枚举。

// MSVC 在未传入 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>

#include <cstddef>
#include <cstdint>

namespace jewel::style {

/// @brief 语义颜色角色（设计 08 §4.1）。
///
/// 角色表达含义而不是组件：不存在 `ButtonHoverBackground`，悬停由
/// `OnSurface`/`Primary` 之上的状态层表达。
enum class ColorRole : std::uint8_t {
    Primary,                  ///< 主色。
    OnPrimary,                ///< 主色之上的内容。
    PrimaryContainer,         ///< 主色容器。
    OnPrimaryContainer,       ///< 主色容器之上的内容。
    Secondary,                ///< 次色。
    OnSecondary,              ///< 次色之上的内容。
    SecondaryContainer,       ///< 次色容器。
    OnSecondaryContainer,     ///< 次色容器之上的内容。
    Tertiary,                 ///< 第三色。
    OnTertiary,               ///< 第三色之上的内容。
    TertiaryContainer,        ///< 第三色容器。
    OnTertiaryContainer,      ///< 第三色容器之上的内容。
    Surface,                  ///< 基础表面。
    OnSurface,                ///< 表面之上的内容。
    SurfaceVariant,           ///< 表面变体。
    OnSurfaceVariant,         ///< 表面变体之上的内容。
    SurfaceDim,               ///< 变暗的表面。
    SurfaceBright,            ///< 变亮的表面。
    SurfaceContainerLowest,   ///< 最低层容器表面。
    SurfaceContainerLow,      ///< 低层容器表面。
    SurfaceContainer,         ///< 标准容器表面。
    SurfaceContainerHigh,     ///< 高层容器表面。
    SurfaceContainerHighest,  ///< 最高层容器表面。
    Outline,                  ///< 轮廓线。
    OutlineVariant,           ///< 弱化轮廓线。
    Error,                    ///< 错误色。
    OnError,                  ///< 错误色之上的内容。
    ErrorContainer,           ///< 错误容器。
    OnErrorContainer,         ///< 错误容器之上的内容。
    Shadow,                   ///< 阴影。
    Scrim,                    ///< 模态遮罩。
    InverseSurface,           ///< 反色表面。
    InverseOnSurface,         ///< 反色表面之上的内容。
    InversePrimary            ///< 反色主色。
};

inline constexpr std::size_t kColorRoleCount = 34;
static_assert(static_cast<std::size_t>(ColorRole::InversePrimary) == kColorRoleCount - 1);

/// @brief 字号梯度（设计 08 §5.2）。
enum class TypeScale : std::uint8_t {
    DisplayLarge,   ///< 超大展示标题。
    DisplayMedium,  ///< 展示标题。
    DisplaySmall,   ///< 小展示标题。
    HeadlineLarge,  ///< 大标题。
    HeadlineMedium, ///< 中标题。
    HeadlineSmall,  ///< 小标题。
    TitleLarge,     ///< 大标题文本。
    TitleMedium,    ///< 中标题文本。
    TitleSmall,     ///< 小标题文本。
    BodyLarge,      ///< 大正文。
    BodyMedium,     ///< 正文。
    BodySmall,      ///< 小正文。
    LabelLarge,     ///< 大标签。
    LabelMedium,    ///< 标签。
    LabelSmall      ///< 小标签。
};

inline constexpr std::size_t kTypeScaleCount = 15;
static_assert(static_cast<std::size_t>(TypeScale::LabelSmall) == kTypeScaleCount - 1);

/// @brief 圆角梯度（设计 08 §5.3）。
///
/// `Full` 按控件尺寸成比例，不是固定长度。
enum class ShapeScale : std::uint8_t {
    None,       ///< 无圆角。
    ExtraSmall, ///< 特小圆角。
    Small,      ///< 小圆角。
    Medium,     ///< 中圆角。
    Large,      ///< 大圆角。
    ExtraLarge, ///< 特大圆角。
    Full        ///< 完全圆角，取较短边的一半。
};

/// @brief 圆角梯度数量。
inline constexpr std::size_t kShapeScaleCount = 7;
static_assert(static_cast<std::size_t>(ShapeScale::Full) == kShapeScaleCount - 1);

/// @brief 高度层级。
enum class ElevationLevel : std::uint8_t {
    Level0, ///< 无高度。
    Level1, ///< 高度 1。
    Level2, ///< 高度 2。
    Level3, ///< 高度 3。
    Level4, ///< 高度 4。
    Level5  ///< 高度 5。
};

/// @brief 高度层级数量。
inline constexpr std::size_t kElevationCount = 6;
static_assert(static_cast<std::size_t>(ElevationLevel::Level5) == kElevationCount - 1);

/// @brief 交互状态层（设计 08 §5.5）。
enum class StateLayer : std::uint8_t {
    Hover,   ///< 指针悬停。
    Focus,   ///< 键盘焦点。
    Pressed, ///< 按下。
    Dragged  ///< 拖动。
};

/// @brief 状态层数量。
inline constexpr std::size_t kStateLayerCount = 4;
static_assert(static_cast<std::size_t>(StateLayer::Dragged) == kStateLayerCount - 1);

/// @brief 动效 token（设计 08 §5.6）。
enum class MotionToken : std::uint8_t {
    Emphasized,           ///< 强调动效。
    EmphasizedDecelerate, ///< 强调减速。
    EmphasizedAccelerate, ///< 强调加速。
    Standard,             ///< 标准动效。
    StandardDecelerate,   ///< 标准减速。
    StandardAccelerate,   ///< 标准加速。
    Linear                ///< 线性动效。
};

inline constexpr std::size_t kMotionTokenCount = 7;
static_assert(static_cast<std::size_t>(MotionToken::Linear) == kMotionTokenCount - 1);

/// @brief 主题相对设计包标准对比度方案的偏移程度。
enum class ContrastLevel : std::uint8_t {
    Standard, ///< 标准对比度。
    Medium,   ///< 中等对比度。
    High      ///< 高对比度。
};

} // namespace jewel::style
