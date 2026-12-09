#pragma once

/// @file
/// @brief 平台输入契约：窗口输入事件载荷与输入接收者接口
///
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。

// 事件词汇（指针动作、键码、修饰键）来自基础模块，UI 层消费的值与各后端产出的
// 值完全一致；本文件只声明事件载荷。

#include <jewel/core/input.hpp>

#include <cstdint>
#include <platform/api/display.hpp>
#include <string>

/// @brief 平台抽象层：输入事件与事件接收者
namespace jewel::platform {

/// @brief 交给窗口输入接收者的指针、按键、文本与焦点载荷
///
/// `Point` 保持平台类型：平台层不依赖图形模块。
struct PointerEvent {
    PointerAction action = PointerAction::Move; ///< 指针动作种类。
    PointerButton button = PointerButton::None; ///< 涉及的按键，移动与离开时为 `None`。
    Point position{};                           ///< 客户区坐标，单位 DIP。
    float wheelDelta = 0.0f;                    ///< 滚轮增量，单位格，正值表示远离用户。
    Modifier modifiers = Modifier::None;        ///< 事件发生时的修饰键集合。
};

/// @brief 一次按键状态变化
struct KeyEvent {
    KeyAction action = KeyAction::Down;  ///< 按下或抬起。
    KeyCode code = KeyCode::Unknown;     ///< 平台无关的键码。
    Modifier modifiers = Modifier::None; ///< 事件发生时的修饰键集合。
    bool repeat = false;                 ///< 是否为按住产生的自动重复。
};

/// @brief 一段文本输入
///
/// 已提交的输入直接进入文本；输入法的组合串以 `composition == true` 反复送来，
/// 每次给出当前的组合内容（可能是空串，表示组合被取消或结束），提交时再由
/// `composition == false` 的事件送出最终文本。组合串只是"显示用"的数据，输入法
/// 本身怎么组合、弹什么窗口都不由框架决定——框架只负责把光标位置告诉它。
struct TextEvent {
    std::string text;      ///< UTF-8 文本，可能包含多个码位。
    bool composition = false; ///< 是否为组合中的文本（尚未提交）。
};

/// @brief 窗口焦点变化
struct FocusEvent {
    bool focused = false; ///< 窗口获得焦点时为 `true`。
};

/// @brief 窗口翻译后输入的接收者
///
/// 回调在窗口所属线程上按到达顺序触发；实现方不得在回调中销毁窗口或解除自身注册。
class IInputSink {
public:
    /// @brief 构造空接收者
    IInputSink() = default;

    /// @brief 禁止复制：接收者身份唯一
    IInputSink(const IInputSink&) = delete;

    /// @brief 禁止复制赋值：接收者身份唯一
    IInputSink& operator=(const IInputSink&) = delete;

    /// @brief 销毁接收者；窗口不会自动解除注册
    virtual ~IInputSink() = default;

    /// @brief 接收指针按下、抬起、移动、离开与滚轮事件
    /// @param[in] event 事件载荷，坐标已换算为 DIP。
    virtual void onPointerEvent(const PointerEvent& event) = 0;

    /// @brief 接收按键按下与抬起事件
    /// @param[in] event 事件载荷。
    virtual void onKeyEvent(const KeyEvent& event) = 0;

    /// @brief 接收文本输入
    /// @param[in] event 事件载荷，`text` 为 UTF-8。
    virtual void onTextEvent(const TextEvent& event) = 0;

    /// @brief 接收窗口焦点变化
    /// @param[in] event 事件载荷。
    virtual void onFocusEvent(const FocusEvent& event) = 0;

    /// @brief 接收 DPI 变化
    /// @param[in] dpiScale 新的设备像素与 DIP 的比值，恒为正。
    virtual void onDpiChanged(float dpiScale) = 0;

    /// @brief 接收客户区尺寸变化
    /// @param[in] size 新的客户区尺寸，单位 DIP。
    virtual void onResized(Size size) = 0;

    /// @brief 接收关闭请求
    ///
    /// 关闭不可取消：回调返回后窗口即被销毁，需要阻止关闭的界面应自行忽略。
    virtual void onCloseRequested() = 0;

    /// @brief 交互式缩放开始或结束
    ///
    /// 用户拖动窗口边框期间会先收到一次 `active = true`，结束时收到 `active = false`。
    /// 这段时间里尺寸每秒会变几十次，实现方可以只更新视口、把布局推迟到结束之后。
    /// @param[in] active 是否进入交互式缩放。
    virtual void onResizeSession(bool active) { (void)active; }

    /// @brief 接收一次帧请求
    ///
    /// 由 `IWindow::requestFrame()` 触发，窗口据此产出下一帧；实现方在一帧里再
    /// 请求一帧即可形成逐帧动画，节拍由消息循环与呈现是否阻塞决定。
    virtual void onFrameTick() {}
};

} // namespace jewel::platform
