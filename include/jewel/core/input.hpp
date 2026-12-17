#pragma once

/// @file
/// @brief 平台层与 UI 层共享的输入词汇。

// MSVC 在未传入 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <cstdint>

namespace jewel {

/// @brief 平台层与 UI 层共享的输入词汇（设计 05 §9、设计 06 §4.4）。
///
/// 平台层把原生消息转换成这些值，UI 层负责路由，因此按键与指针按钮从一端
/// 到另一端只有一种类型。它们位于基础模块，因为两侧都拥有这些类型：
/// 如果每层各复制一套枚举，每个边界都需要一张转换表。

/// @brief 指针事件的来源设备。
enum class PointerDevice : std::uint8_t {
    Mouse, ///< 鼠标。
    Pen,   ///< 触控笔。
    Touch  ///< 触摸屏。
};

/// @brief 指针事件的语义。
///
/// `Enter`/`Leave` 描述悬停：指针移入或移出控件时由路由器产生；指针离开
/// 客户区时由平台层产生 `Leave`。`Cancel` 结束一次没等到抬起的按下：平台层在
/// 鼠标捕获被系统收走时产生它，路由器的 `Escape`、窗口失活与右键菜单抢占
/// 本次按下时也按取消派发——控件把按下态收回去，不算点击。
enum class PointerAction : std::uint8_t {
    Down,   ///< 按钮按下。
    Up,     ///< 按钮释放。
    Move,   ///< 指针移动。
    Enter,  ///< 指针进入控件。
    Leave,  ///< 指针离开控件。
    Wheel,  ///< 滚轮滚动。
    Cancel  ///< 按下被取消，抬起不会再来了。
};

/// @brief 指针按钮。
enum class PointerButton : std::uint8_t {
    None,   ///< 无按钮，例如纯移动事件。
    Left,   ///< 主按钮（通常为左键）。
    Right,  ///< 次按钮（通常为右键）。
    Middle, ///< 中键。
    X1,     ///< 侧键 1。
    X2      ///< 侧键 2。
};

/// @brief 键盘修饰键位掩码。
enum class Modifier : std::uint32_t {
    None = 0,          ///< 无修饰键。
    Shift = 1u << 0,   ///< Shift。
    Control = 1u << 1, ///< Ctrl。
    Alt = 1u << 2,     ///< Alt。
    Windows = 1u << 3, ///< Windows 键。
    CapsLock = 1u << 4,///< Caps Lock 处于开启状态。
};

/// @brief 合并两组修饰键。
/// @param[in] lhs 左侧修饰键集合。
/// @param[in] rhs 右侧修饰键集合。
/// @return 两组修饰键的并集。
constexpr Modifier operator|(Modifier lhs, Modifier rhs) noexcept {
    return static_cast<Modifier>(static_cast<std::uint32_t>(lhs) | static_cast<std::uint32_t>(rhs));
}

/// @brief 判断修饰键集合是否包含指定标志。
/// @param[in] set 待查询的集合。
/// @param[in] flag 目标标志。
/// @return 任一指定标志存在时为 `true`。要判断组合键全部按下，需分别检查各标志。
constexpr bool hasModifier(Modifier set, Modifier flag) noexcept {
    return (static_cast<std::uint32_t>(set) & static_cast<std::uint32_t>(flag)) != 0;
}

/// @brief 按键动作。
enum class KeyAction : std::uint8_t {
    Down, ///< 按下。
    Up    ///< 释放。
};

/// @brief 与键盘布局无关的物理按键。
///
/// 文本通过 `TextEvent`/`TextInputEventArgs` 单独投递，因此快捷键不依赖
/// 输入法。
enum class KeyCode : std::uint16_t {
    Unknown = 0,     ///< 未知按键。
    A,               ///< 字母 A。
    B,               ///< 字母 B。
    C,               ///< 字母 C。
    D,               ///< 字母 D。
    E,               ///< 字母 E。
    F,               ///< 字母 F。
    G,               ///< 字母 G。
    H,               ///< 字母 H。
    I,               ///< 字母 I。
    J,               ///< 字母 J。
    K,               ///< 字母 K。
    L,               ///< 字母 L。
    M,               ///< 字母 M。
    N,               ///< 字母 N。
    O,               ///< 字母 O。
    P,               ///< 字母 P。
    Q,               ///< 字母 Q。
    R,               ///< 字母 R。
    S,               ///< 字母 S。
    T,               ///< 字母 T。
    U,               ///< 字母 U。
    V,               ///< 字母 V。
    W,               ///< 字母 W。
    X,               ///< 字母 X。
    Y,               ///< 字母 Y。
    Z,               ///< 字母 Z。
    Digit0,          ///< 主键盘数字 0。
    Digit1,          ///< 主键盘数字 1。
    Digit2,          ///< 主键盘数字 2。
    Digit3,          ///< 主键盘数字 3。
    Digit4,          ///< 主键盘数字 4。
    Digit5,          ///< 主键盘数字 5。
    Digit6,          ///< 主键盘数字 6。
    Digit7,          ///< 主键盘数字 7。
    Digit8,          ///< 主键盘数字 8。
    Digit9,          ///< 主键盘数字 9。
    Escape,          ///< Esc。
    Tab,             ///< Tab。
    CapsLock,        ///< Caps Lock。
    Space,           ///< 空格。
    Enter,           ///< 回车。
    Backspace,       ///< 退格。
    Left,            ///< 左方向键。
    Right,           ///< 右方向键。
    Up,              ///< 上方向键。
    Down,            ///< 下方向键。
    Home,            ///< Home。
    End,             ///< End。
    PageUp,          ///< Page Up。
    PageDown,        ///< Page Down。
    Insert,          ///< Insert。
    Delete,          ///< Delete。
    F1,              ///< 功能键 F1。
    F2,              ///< 功能键 F2。
    F3,              ///< 功能键 F3。
    F4,              ///< 功能键 F4。
    F5,              ///< 功能键 F5。
    F6,              ///< 功能键 F6。
    F7,              ///< 功能键 F7。
    F8,              ///< 功能键 F8。
    F9,              ///< 功能键 F9。
    F10,             ///< 功能键 F10。
    F11,             ///< 功能键 F11。
    F12,             ///< 功能键 F12。
    ShiftLeft,       ///< 左 Shift。
    ShiftRight,      ///< 右 Shift。
    ControlLeft,     ///< 左 Ctrl。
    ControlRight,    ///< 右 Ctrl。
    AltLeft,         ///< 左 Alt。
    AltRight,        ///< 右 Alt。
    LeftWindows,     ///< 左 Windows 键。
    RightWindows,    ///< 右 Windows 键。
    Menu,            ///< 菜单键。
    PrintScreen,     ///< Print Screen。
    ScrollLock,      ///< Scroll Lock。
    Pause,           ///< Pause。
    NumLock,         ///< Num Lock。
    Numpad0,         ///< 小键盘数字 0。
    Numpad1,         ///< 小键盘数字 1。
    Numpad2,         ///< 小键盘数字 2。
    Numpad3,         ///< 小键盘数字 3。
    Numpad4,         ///< 小键盘数字 4。
    Numpad5,         ///< 小键盘数字 5。
    Numpad6,         ///< 小键盘数字 6。
    Numpad7,         ///< 小键盘数字 7。
    Numpad8,         ///< 小键盘数字 8。
    Numpad9,         ///< 小键盘数字 9。
    NumpadAdd,       ///< 小键盘加号。
    NumpadSubtract,  ///< 小键盘减号。
    NumpadMultiply,  ///< 小键盘乘号。
    NumpadDivide,    ///< 小键盘除号。
    NumpadDecimal,   ///< 小键盘小数点。
    NumpadEnter,     ///< 小键盘回车。
    OemSemicolon,    ///< OEM 分号键。
    OemPlus,         ///< OEM 加号键。
    OemComma,        ///< OEM 逗号键。
    OemMinus,        ///< OEM 减号键。
    OemPeriod,       ///< OEM 句号键。
    OemQuestion,     ///< OEM 问号键。
    OemTilde,        ///< OEM 波浪号键。
    OemOpenBrackets, ///< OEM 左方括号键。
    OemCloseBrackets,///< OEM 右方括号键。
    OemQuote,        ///< OEM 引号键。
    OemBackslash     ///< OEM 反斜杠键。
};

} // namespace jewel
