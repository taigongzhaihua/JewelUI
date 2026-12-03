#pragma once

/// @file
/// @brief 运行时主题快照 `Theme`。

// MSVC 在未传入 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/graphics/brush.hpp>
#include <jewel/graphics/color.hpp>
#include <jewel/style/color_role.hpp>
#include <jewel/style/design_pack.hpp>
#include <jewel/style/elevation.hpp>
#include <jewel/style/motion_spec.hpp>
#include <jewel/style/shape_scale.hpp>
#include <jewel/style/type_style.hpp>

#include <cstdint>
#include <memory>
#include <string_view>

namespace jewel {

/// @brief 主题的明暗模式。
enum class ThemeMode : std::uint8_t {
    Light, ///< 浅色。
    Dark,  ///< 深色。
    System ///< 跟随系统。
};

/// @brief 运行时主题：应用当前模式、强调色与无障碍设置后的不可变 token 快照
/// （设计 05 §8.2）。
///
/// 副本共享同一份载荷，传递主题开销低，控件持有主题也无需复制表。每个
/// `with*` 返回新快照且不修改接收者，因此主题切换是原子的：窗口只换一个
/// 指针。
///
/// @par 线程安全
/// 不可变，可跨线程共享。
/// @par 生命周期
/// 复制共享载荷；最后一个句柄销毁时释放。
class JEWEL_API Theme {
public:
    /// @brief 当前设计包的浅色方案。
    /// @return 浅色主题快照。
    static Theme light();

    /// @brief 当前设计包的深色方案。
    /// @return 深色主题快照。
    static Theme dark();

    /// @brief 当前设计包的高对比度方案。
    /// @return 高对比度主题快照。
    static Theme highContrast();

    /// @brief 由 token 表构造快照。
    /// @param[in] tokens 设计包 token。
    /// @param[in] mode 明暗模式。
    /// @return 主题快照；设计包与测试使用该入口。
    static Theme fromTokens(const style::DesignTokens& tokens, ThemeMode mode = ThemeMode::Light);

    /// @brief 构造空主题。
    Theme();

    /// @brief 读取语义角色颜色。
    /// @param[in] role 颜色角色。
    /// @return 解析后的颜色。
    Color color(style::ColorRole role) const;

    /// @brief 角色的纯色画刷。
    /// @param[in] role 颜色角色。
    /// @return 角色颜色本身构成的画刷，用于文本、图标与色调。
    Brush brush(style::ColorRole role) const;

    /// @brief 表面角色的填充材质配方（设计 08 §5.8）。
    /// @param[in] role 颜色角色。
    /// @return 材质配方引用。
    const style::SurfaceMaterial& surfaceMaterial(style::ColorRole role) const;

    /// @brief 表面角色的填充画刷。
    ///
    /// 普通角色返回纯色；其他角色返回设计包要求的模糊或亚克力材质，并以
    /// 角色颜色着色。
    /// @param[in] role 颜色角色。
    /// @return 填充画刷。
    Brush surfaceBrush(style::ColorRole role) const;

    /// @brief 字号梯度中的一步。
    /// @param[in] scale 字号梯度。
    /// @return 排版样式引用。
    const style::TypeStyle& typography(style::TypeScale scale) const;

    /// @brief 固定圆角半径。
    ///
    /// `Full` 在此返回 0，请使用双参数重载。
    /// @param[in] scale 形状梯度。
    /// @return 圆角半径，单位 DIP。
    float cornerRadius(style::ShapeScale scale) const;

    /// @brief 任意梯度的圆角半径。
    /// @param[in] scale 形状梯度。
    /// @param[in] shorterSide 控件较短边，单位 DIP；仅 `Full` 使用。
    /// @return 圆角半径，单位 DIP。
    float cornerRadius(style::ShapeScale scale, float shorterSide) const;

    /// @brief 高度层级的表面样式。
    /// @param[in] level 高度层级。
    /// @return 高度样式引用。
    const style::ElevationStyle& elevation(style::ElevationLevel level) const;

    /// @brief 动效规格。
    /// @param[in] token 动效 token。
    /// @return 已应用 `motionScale()` 的动效规格。
    style::MotionSpec motion(style::MotionToken token) const;

    /// @brief 状态层透明度。
    /// @param[in] layer 状态层。
    /// @return 透明度，范围 0–1。
    float stateLayerOpacity(style::StateLayer layer) const;

    /// @brief 设计包的间距缩放。
    /// @return 缩放系数；1.0 为标准。
    float density() const;

    /// @brief 窗口应使用的背景。
    /// @return 背景类型；`Auto` 已解析为设计包的选择。
    style::WindowBackdrop windowBackdrop() const;

    /// @brief 当前明暗模式。
    /// @return 主题模式。
    ThemeMode mode() const;

    /// @brief 当前对比度级别。
    /// @return 对比度级别。
    style::ContrastLevel contrast() const;

    /// @brief 动效缩放。
    /// @return 0 表示禁用动效，1 表示设计包原始时长。
    float motionScale() const;

    /// @brief token 来源的设计包名称。
    /// @return 设计包名称。
    std::string_view packName() const;

    /// @brief 完整 token 表。
    /// @return token 表引用；供需要多次查询的控件使用。
    const style::DesignTokens& tokens() const;

    /// @brief 替换强调色派生出的角色，其他角色不变。
    /// @param[in] accent 新强调色。
    /// @return 新主题快照。
    Theme withAccent(Color accent) const;

    /// @brief 切换明暗模式。
    ///
    /// token、强调色与无障碍设置保持不变；对比度与动效设置随模式延续。
    /// @param[in] mode 新模式。
    /// @return 新主题快照。
    Theme withMode(ThemeMode mode) const;

    /// @brief 设置对比度级别。
    ///
    /// `Medium` 在设计包标准方案与高对比度方案之间取一半，`High` 直接使用
    /// 高对比度方案。
    /// @param[in] level 对比度级别。
    /// @return 新主题快照。
    Theme withContrast(style::ContrastLevel level) const;

    /// @brief 设置动效缩放。
    /// @param[in] scale 0 使全部动效瞬时完成；大于 1 会放慢动效。
    /// @return 新主题快照。
    Theme withMotionScale(float scale) const;

    /// @brief 覆盖设计包的间距缩放。
    /// @param[in] scale 新缩放系数。
    /// @return 新主题快照。
    Theme withDensity(float scale) const;

private:
    struct Data;

    explicit Theme(std::shared_ptr<const Data> data) noexcept;

    /// @brief 构建一次快照：一次性解析配色、高度表面与动效时长，使查询保持为数组读取。
    static std::shared_ptr<const Data> create(const style::DesignTokens& tokens,
                                              ThemeMode mode,
                                              style::ContrastLevel contrast,
                                              float motionScale,
                                              float densityScale,
                                              bool hasAccent,
                                              Color accent);

    std::shared_ptr<const Data> data_;

    /// @brief 比较两个主题是否为同一快照。
    ///
    /// 模式或强调色变化会构建新载荷，因此指针比较正是主题切换需要的身份判断。
    friend bool operator==(const Theme& lhs, const Theme& rhs) noexcept {
        return lhs.data_ == rhs.data_;
    }

    friend bool operator!=(const Theme& lhs, const Theme& rhs) noexcept { return !(lhs == rhs); }
};

} // namespace jewel
