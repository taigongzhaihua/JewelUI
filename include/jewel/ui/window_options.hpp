#pragma once

/// @file
/// @brief 窗口配置 `WindowOptions`。

// MSVC 未启用 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <string>

#include <jewel/core/geometry.hpp>
#include <jewel/graphics/color.hpp>
#include <jewel/ui/element.hpp>
#include <jewel/ui/window_mode.hpp>

#include <optional>

namespace jewel {

/// @brief 顶层窗口，定义在 `ui/window.hpp`
///
/// 这里只用来表达"浮层的归属"，指针本身不参与所有权。
class Window;

/// @brief 窗口配置。
///
/// 外观项（模式、圆角、系统背景材质、边框颜色）只在系统支持时生效：
/// `Window::capabilities()` 报告当前系统能兑现哪些。
struct WindowOptions {
    std::string title = "JewelUI"; ///< 窗口标题。
    float width = 960.0f; ///< 客户区宽度，单位 DIP。
    float height = 640.0f; ///< 客户区高度，单位 DIP。
    float minWidth = 320.0f; ///< 客户区最小宽度，单位 DIP。
    float minHeight = 240.0f; ///< 客户区最小高度，单位 DIP。
    bool resizable = true; ///< 是否允许用户调整窗口大小。
    bool centered = true; ///< 首次显示时是否在屏幕上居中。
    /// @brief 是否按内容定尺寸
    ///
    /// 浮层用它：提示条和菜单的尺寸由内容决定，多一分是空白，少一分就被裁掉。上限是屏幕
    /// 工作区，因此长文本会在屏幕宽度处换行。普通窗口保持固定尺寸。
    bool sizeToContent = false;
    /// @brief 按内容定尺寸时允许的最大宽度
    ///
    /// 0 表示放到屏幕工作区那么宽。需要换行的浮层（提示条、菜单）应当给一个具体的上限，
    /// 否则一行长文本会把浮层撑满整块屏幕。
    float maxWidth = 0.0f;
    /// @brief 按内容定尺寸时允许的最大高度
    ///
    /// 0 表示放到屏幕工作区那么高。
    float maxHeight = 0.0f;
    WindowMode mode = WindowMode::Normal; ///< 边框与装饰样式。
    WindowCornerPreference corner = WindowCornerPreference::Default; ///< 圆角偏好。
    WindowBackdrop backdrop = WindowBackdrop::None; ///< 系统背景材质。
    bool darkTitleBar = false; ///< 系统标题栏是否用深色。
    /// @brief 系统边框颜色
    ///
    /// 为空表示跟随系统；只有 `Window::capabilities().borderColor` 为真时生效。
    std::optional<Color> borderColor;
    /// @brief 归属窗口
    ///
    /// 非空表示这个窗口是**浮层**：层级永远在归属窗口之上、随它一起结束，不进入任务栏，
    /// 也不参与"最后一个窗口关掉就退出"的计数。不拥有归属窗口，因此它必须活得比浮层久。
    const Window* owner = nullptr;
    /// @brief 窗口是否忽略指针输入
    ///
    /// 提示条用：它只是画在屏幕上的一块内容，鼠标事件应该继续送到它下面的窗口（否则
    /// 指针一"进入"提示条，下面的控件就收到离开事件，刚弹出来的提示条会立刻收起）。
    bool ignoresPointer = false;
    /// @brief 是否逐像素透明的浮层
    ///
    /// 为 `true` 时窗口用**分层窗口**呈现（32 位预乘 BGRA）：剪影与阴影完全由内容自己画，
    /// 系统不再提供圆角与投影。代价是每帧要把像素读回内存再交给系统合成，因此适合提示条、
    /// 菜单这类小面积、静态的浮层，不适合大面积动画。
    bool transparent = false;
    /// @brief 收到 Esc 时关闭窗口
    ///
    /// 浮层用它表达"Esc = 取消"。默认关闭：普通窗口的 Esc 该由内容自己决定怎么处理。
    bool dismissOnEscape = false;
    /// @brief 首次显示时客户区左上角的屏幕位置，单位 DIP
    ///
    /// 为空表示按 `centered` 摆放。非空时会被夹紧到落点所在显示器的工作区内。
    std::optional<Point> position;
    /// @brief 显示时是否激活并抢键盘焦点
    ///
    /// 提示条与挂在控件上的菜单设为 `false`：窗口照常出现，但用户正在打字的输入框不会
    /// 因为弹了个提示条就丢光标。菜单的键盘输入由宿主窗口转交（见 `Window`），它因此
    /// 不需要激活。
    bool activatesOnShow = true;
    Element content; ///< 窗口承载的内容元素；空元素表示没有内容。
};

} // namespace jewel
