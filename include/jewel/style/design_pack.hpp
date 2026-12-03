#pragma once

/// @file
/// @brief 设计包契约 `DesignPack` 与 token 表 `DesignTokens`。

// MSVC 在未传入 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/graphics/color.hpp>
#include <jewel/style/color_role.hpp>
#include <jewel/style/elevation.hpp>
#include <jewel/style/material.hpp>
#include <jewel/style/motion_spec.hpp>
#include <jewel/style/shape_scale.hpp>
#include <jewel/style/type_style.hpp>

#include <array>
#include <concepts>
#include <cstdint>
#include <string_view>

namespace jewel::style {

/// @brief 窗口内容背后的展示方式（设计 08 §5.8）。
enum class WindowBackdrop : std::uint8_t {
    Auto,        ///< 由设计包决定。
    None,        ///< 不绘制背景。
    Mica,        ///< Mica 材质。
    Acrylic,     ///< 亚克力材质。
    Tabbed,      ///< 标签页式背景。
    Transparent  ///< 完全透明。
};

/// @brief 一套配色方案：设计包对每个语义角色给出的颜色。
struct ColorScheme {
    std::array<Color, kColorRoleCount> roles{}; ///< 按角色索引的颜色表。

    /// @brief 读取角色的颜色。
    /// @param[in] role 颜色角色。
    /// @return 颜色引用。
    const Color& operator[](ColorRole role) const noexcept {
        return roles[static_cast<std::size_t>(role)];
    }

    /// @brief 修改角色的颜色。
    /// @param[in] role 颜色角色。
    /// @return 颜色引用。
    Color& operator[](ColorRole role) noexcept { return roles[static_cast<std::size_t>(role)]; }

    /// @brief 比较两套配色方案。
    /// @param[in] other 待比较的方案。
    /// @return 全部角色颜色相等时为 `true`。
    friend bool operator==(const ColorScheme&, const ColorScheme&) = default;
};

/// @brief 状态层透明度（设计 08 §5.5）。
///
/// 控件把这些值乘到覆盖色上；具体数值不应出现在控件代码中。
struct StateLayerTokens {
    float hover = 0.08f;   ///< 悬停层透明度。
    float focus = 0.12f;   ///< 焦点层透明度。
    float pressed = 0.12f; ///< 按下层透明度。
    float dragged = 0.16f; ///< 拖动层透明度。

    /// @brief 读取指定状态层的透明度。
    /// @param[in] layer 状态层。
    /// @return 透明度，范围 0–1。
    float opacity(StateLayer layer) const noexcept;

    /// @brief 比较两组状态层 token。
    /// @param[in] other 待比较的 token。
    /// @return 四个透明度都相等时为 `true`。
    friend bool operator==(const StateLayerTokens&, const StateLayerTokens&) = default;
};

/// @brief 设计语言包贡献的全部 token（设计 08 §4.2）。
///
/// 约定为不可变：设计包填充一个实例，运行时只读取。`Theme` 在其上叠加
/// 明暗模式、强调色与无障碍设置。
struct DesignTokens {
    /// @brief 设计包名称，例如 `"baseline"` 或 `"md3"`。
    std::string_view name;
    ColorScheme light;          ///< 浅色配色方案。
    ColorScheme dark;           ///< 深色配色方案。
    ColorScheme highContrast;   ///< 高对比度配色方案。
    std::array<TypeStyle, kTypeScaleCount> typography{}; ///< 字号梯度。
    ShapeTokens shape;          ///< 圆角梯度。
    std::array<ElevationStyle, kElevationCount> elevation{}; ///< 高度梯度。
    std::array<MotionSpec, kMotionTokenCount> motion{};     ///< 动效 token。
    /// @brief 每个角色绘制表面时使用的材质。
    ///
    /// 所有条目默认为实心，设计包只填写需要半透明的角色（Fluent 2 在此为
    /// `Surface*` 角色填入 Mica/亚克力）。
    SurfaceMaterials surfaceMaterials;
    StateLayerTokens stateLayers; ///< 状态层透明度。
    /// @brief 间距缩放；1.0 为标准，紧凑设计包使用小于 1 的值。
    float densityScale = 1.0f;
    /// @brief 应用请求 `WindowBackdrop::Auto` 时设计包偏好的背景。
    WindowBackdrop defaultBackdrop = WindowBackdrop::None;
    /// @brief 设计包自带的强调色。
    Color accent;
};

/// @brief 设计语言类型必须满足的契约（设计 08 §4.2）。
///
/// 设计包是编译期类型：应用通过 CMake 选择，生成的
/// `jewel/style/active_design.hpp` 将其命名为 `style::ActiveDesign`，因此
/// 没有运行时查找，未选中的设计包不会被链接。
///
/// @tparam T 设计包类型。
template <class T>
concept DesignPack = requires {
    { T::name() } -> std::convertible_to<std::string_view>;
    { T::tokens() } -> std::convertible_to<const DesignTokens&>;
};

} // namespace jewel::style
