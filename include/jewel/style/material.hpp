#pragma once

/// @file
/// @brief 表面材质配方 `SurfaceMaterial` 与按颜色角色的材质表。

// MSVC 在未传入 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/graphics/brush.hpp>
#include <jewel/style/color_role.hpp>

#include <array>
#include <cstddef>
#include <cstdint>

namespace jewel::style {

/// @brief 表面角色的绘制方式（设计 08 §5.8）。
///
/// 文本与强调色角色忽略该设置，始终用纯色绘制。
enum class MaterialKind : std::uint8_t {
    /// @brief 用角色颜色平铺填充。
    Solid,
    /// @brief 模糊下方已绘制内容，不加色调。
    Blur,
    /// @brief 模糊并降低饱和度的背景，加半透明色调（可选噪点）。
    ///
    /// Mica 是 `noiseOpacity == 0` 时的同一配方。
    Acrylic
};

/// @brief 一个表面角色的材质配方。
///
/// 设计包描述材质而不是颜色：角色颜色提供色调，因此同一配方适用于浅色、
/// 深色与任意强调色。颜色仍保存在 `ColorScheme` 中，使主题派生（强调色、
/// 对比度、高度色调）按通道计算，而不是在不可变的 `Brush` 值上进行。
struct SurfaceMaterial {
    MaterialKind kind = MaterialKind::Solid; ///< 材质种类。
    /// @brief 背景模糊半径，单位 DIP；`Solid` 忽略。
    float blurRadius = 0.0f;
    /// @brief 覆盖在背景上的角色颜色 alpha；`Solid`/`Blur` 忽略。
    float tintOpacity = 0.0f;
    /// @brief 噪点层不透明度；0 使亚克力退化为类似 Mica 的材质。
    float noiseOpacity = 0.0f;
    /// @brief `Acrylic` 的背景亮度修正，范围 -1–1。
    float luminosity = 0.0f;
    /// @brief `Acrylic` 的背景饱和度修正，1 表示不变。
    float saturation = 1.0f;
    /// @brief 背景在边缘处的采样方式。
    EdgeMode edge = EdgeMode::Clamp;

    /// @brief 判断材质是否采样下方已绘制内容。
    /// @return 非 `Solid` 材质返回 `true`。
    bool isBackdrop() const noexcept { return kind != MaterialKind::Solid; }

    /// @brief 比较两个材质配方。
    /// @param[in] other 待比较的配方。
    /// @return 全部字段相等时为 `true`。
    friend bool operator==(const SurfaceMaterial&, const SurfaceMaterial&) = default;
};

/// @brief 每个语义角色对应一份材质，设计包只需写它改动的角色。
struct SurfaceMaterials {
    std::array<SurfaceMaterial, kColorRoleCount> roles{}; ///< 按角色索引的材质表。

    /// @brief 读取角色的材质。
    /// @param[in] role 颜色角色。
    /// @return 材质引用。
    const SurfaceMaterial& operator[](ColorRole role) const noexcept {
        return roles[static_cast<std::size_t>(role)];
    }

    /// @brief 修改角色的材质。
    /// @param[in] role 颜色角色。
    /// @return 材质引用。
    SurfaceMaterial& operator[](ColorRole role) noexcept {
        return roles[static_cast<std::size_t>(role)];
    }

    /// @brief 比较两张材质表。
    /// @param[in] other 待比较的表。
    /// @return 全部角色材质相等时为 `true`。
    friend bool operator==(const SurfaceMaterials&, const SurfaceMaterials&) = default;
};

} // namespace jewel::style
