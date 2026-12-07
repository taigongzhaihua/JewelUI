#pragma once

/// @file
/// @brief 窗口外观与平台能力：窗口模式、圆角、系统背景材质。
///
/// 这些类型只描述"想要什么"，能不能兑现由平台决定：`Window::capabilities()` 报告
/// 当前系统支持哪些项，不支持的设置会被静默忽略（并在日志里留一条调试记录）。

// MSVC 未启用 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

namespace jewel {

/// @brief 窗口的边框与装饰样式
enum class WindowMode {
    Normal,       ///< 系统标题栏加标准边框。
    TitleBarless, ///< 去掉标题栏，保留可缩放边框：适合自绘标题栏。
    Borderless,   ///< 无边框无阴影，也不能用边框缩放。
    Popup,        ///< 弹出式窗口，不进入任务栏。
    ToolWindow    ///< 工具窗口，标题栏更矮、不进入任务栏。
};

/// @brief 窗口圆角偏好
///
/// 与 DWM 的 `DWMWCP_*` 一一对应：系统只提供"默认 / 直角 / 圆角 / 小圆角"四档，没有
/// 更大的档位（桌面级的圆角半径由系统决定）。
enum class WindowCornerPreference {
    Default, ///< 跟随系统。
    Square,  ///< 直角。
    Round,   ///< 系统默认圆角。
    Small    ///< 比默认更小的圆角。
};

/// @brief 系统背景材质
///
/// 材质由系统画在客户区下方，窗口内容必须是透明的才能看到它。
enum class WindowBackdrop {
    None,    ///< 不画材质，内容自己负责背景。
    Mica,    ///< 桌面壁纸的模糊采样，随主题明暗。
    Acrylic, ///< 噪声加背景模糊，适合浮层。
    Tabbed   ///< 标签页式材质（Win11 22H2 的 Tabbed）。
};

/// @brief 窗口能用到的一项平台外观能力
enum class WindowFeature {
    CornerPreference, ///< 圆角偏好。
    Backdrop,         ///< 系统背景材质。
    BorderColor,      ///< 系统边框颜色。
    DarkTitleBar      ///< 深色标题栏。
};

/// @brief 当前系统支持哪些窗口外观能力
struct WindowCapabilities {
    bool cornerPreference = false; ///< 支持圆角偏好（Win11）。
    bool backdrop = false;         ///< 支持系统背景材质（Win11 22H2）。
    bool borderColor = false;      ///< 支持系统边框颜色（Win11）。
    bool darkTitleBar = false;     ///< 支持深色标题栏（Win10 1809+）。

    /// @brief 查询某一项能力
    /// @param[in] feature 能力项。
    /// @return 支持时为 `true`。
    bool supports(WindowFeature feature) const noexcept {
        switch (feature) {
        case WindowFeature::CornerPreference:
            return cornerPreference;
        case WindowFeature::Backdrop:
            return backdrop;
        case WindowFeature::BorderColor:
            return borderColor;
        case WindowFeature::DarkTitleBar:
            return darkTitleBar;
        }
        return false;
    }
};

} // namespace jewel
