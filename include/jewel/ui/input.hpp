#pragma once

/// @file
/// @brief 路由事件类型、输入路由器 `InputRouter` 与焦点管理器 `FocusManager`。

// MSVC 未启用 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/core/input.hpp>
#include <jewel/core/ref.hpp>
#include <jewel/graphics/geometry.hpp>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string_view>
#include <vector>

namespace jewel {

/// @brief 前向声明控件类型。
class Widget;

// 路由事件及其路由器（设计 05 §9）。词汇表本身（`PointerAction`、`KeyCode`、
// `Modifier` 等）定义在基础模块中，使平台层与 UI 层共用同一套定义。

/// @brief 事件路由所处的阶段。
enum class RoutingPhase : std::uint8_t {
    Capture, ///< 捕获阶段：从根向命中目标下行。
    Target,  ///< 目标阶段：在命中目标上派发。
    Bubble   ///< 冒泡阶段：从命中目标向根上行。
};

/// @brief 所有路由事件共有的字段（设计 05 §9.1）。
///
/// `source` 是命中测试目标，全程不变；`target` 是当前执行处理函数的控件。
/// 把 `handled` 置为 `true` 会终止路由，捕获、目标、冒泡的常规语义由此成立。
struct RoutedEventArgs {
    Widget* source = nullptr; ///< 命中测试目标，全程不变。
    Widget* target = nullptr; ///< 当前执行处理函数的控件。
    RoutingPhase phase = RoutingPhase::Target; ///< 当前所处的路由阶段。
    bool handled = false; ///< 是否已被处理；`true` 终止路由。
};

/// @brief 指针（鼠标、触摸、笔）事件的字段。
struct PointerEventArgs : RoutedEventArgs {
    PointerDevice device = PointerDevice::Mouse; ///< 产生事件的设备类型。
    PointerAction action = PointerAction::Move; ///< 指针动作。
    PointerButton button = PointerButton::None; ///< 涉及的按键；移动时为空。
    Point position; ///< 当前控件坐标系中的位置，单位 DIP。
    Point windowPosition; ///< 窗口（场景）坐标系中的位置，单位 DIP；全程不变。
    float wheelDelta = 0.0f; ///< 滚轮格数，背离用户为正。
    Modifier modifiers = Modifier::None; ///< 按下的修饰键。
    std::uint32_t pointerId = 0; ///< 触点标识；鼠标为 0，触摸与笔各自唯一。
};

/// @brief 按键事件的字段。
struct KeyEventArgs : RoutedEventArgs {
    KeyAction action = KeyAction::Down; ///< 按下还是释放。
    KeyCode code = KeyCode::Unknown; ///< 按键代码；无法识别时为 `Unknown`。
    Modifier modifiers = Modifier::None; ///< 按下的修饰键。
    bool repeat = false; ///< 是否为按住不放产生的重复事件。
    /// @brief 该键产生的 UTF-8 文本。
    ///
    /// 不产生文本时为空；仅在处理函数执行期间有效。
    std::string_view text;
};

/// @brief 文本输入事件的字段。
struct TextInputEventArgs : RoutedEventArgs {
    /// @brief 输入的 UTF-8 文本。
    ///
    /// 只投递给获得焦点的控件；仅在处理函数执行期间有效，输入法组合由平台解析。
    std::string_view text;

    /// @brief 这段文本是输入法的组合串（尚未提交）时为 `true`。
    ///
    /// 组合串只用于就地显示，不写入控件的文本；提交后的最终文本再由一次普通
    /// 文本输入送入。
    bool composition = false;
};

/// @brief 焦点变化事件的字段。
struct FocusEventArgs : RoutedEventArgs {
    bool focused = false; ///< 刚获得焦点为 `true`，失去焦点为 `false`。
};

/// @brief 前向声明焦点管理器。
class JEWEL_API FocusManager;

/// @brief 把平台输入转换为控件树上的路由调用（设计 05 §9.1）。
///
/// 路由器拥有命中测试、悬停状态、指针捕获与焦点管理器，由承载控件树的窗口创建。
/// 位置以窗口 DIP 表示；每个派发的事件都携带处理它的控件的局部坐标，
/// 因此处理函数无需自行换算。
///
/// 路由顺序为捕获（根到目标）、目标、冒泡（目标到根）；把 `handled` 置为 `true`
/// 的处理函数会终止路由。
///
/// @par 生命周期
/// 根控件必须比路由器存活更久；路由器由窗口持有，随窗口一起销毁。
/// @par 线程安全
/// 仅限 UI 线程。
class JEWEL_API InputRouter {
public:
    /// @brief 为控件树根创建路由器。
    /// @param[in] root 控件树根，必须比路由器存活更久。
    explicit InputRouter(Widget& root);

    /// @brief 销毁路由器并释放捕获与焦点状态。
    ~InputRouter();

    /// @brief 禁止复制：路由器独占输入状态。
    InputRouter(const InputRouter&) = delete;

    /// @brief 禁止复制赋值：路由器独占输入状态。
    InputRouter& operator=(const InputRouter&) = delete;

    /// @brief 控件树根。
    /// @return 构造时传入的根控件引用。
    Widget& root() const noexcept;

    /// @brief 派发指针按下事件。
    /// @param[in] windowPosition 窗口坐标系中的位置，单位 DIP。
    /// @param[in] button 按下的按键。
    /// @param[in] modifiers 按下的修饰键。
    /// @param[in] device 产生事件的设备类型。
    /// @param[in] pointerId 触点标识；鼠标为 0。
    void pointerDown(Point windowPosition,
                     PointerButton button = PointerButton::Left,
                     Modifier modifiers = Modifier::None,
                     PointerDevice device = PointerDevice::Mouse,
                     std::uint32_t pointerId = 0);

    /// @brief 派发指针抬起事件。
    ///
    /// 只有按下时接住指针的控件（`pointerDown` 的捕获目标）才收得到抬起：这一下按下不在
    /// 本控件树里的（菜单浮层收走了它，本窗口随后才拿到松开）、或者按住的控件已经不在
    /// 的，抬起就此丢掉，免得"松手"被当成一次点击。
    /// @param[in] windowPosition 窗口坐标系中的位置，单位 DIP。
    /// @param[in] button 抬起的按键。
    /// @param[in] modifiers 按下的修饰键。
    /// @param[in] device 产生事件的设备类型。
    /// @param[in] pointerId 触点标识；鼠标为 0。
    void pointerUp(Point windowPosition,
                   PointerButton button = PointerButton::Left,
                   Modifier modifiers = Modifier::None,
                   PointerDevice device = PointerDevice::Mouse,
                   std::uint32_t pointerId = 0);

    /// @brief 取消还没等到抬起的那次按下。
    ///
    /// 平台的鼠标捕获被系统收走、窗口失活这类"抬起不会再来了"的情形走这里：捕获者收到
    /// 一个 `PointerAction::Cancel`（沿捕获链），控件把按下态收回去但不算点击；捕获随之
    /// 释放，悬停清空，等下一次移动重新建立。没有捕获时只清悬停。
    /// @param[in] windowPosition 窗口坐标系中的位置，单位 DIP。
    /// @param[in] modifiers 按下的修饰键。
    void pointerCancel(Point windowPosition, Modifier modifiers = Modifier::None);

    /// @brief 派发指针移动事件。
    /// @param[in] windowPosition 窗口坐标系中的位置，单位 DIP。
    /// @param[in] modifiers 按下的修饰键。
    /// @param[in] device 产生事件的设备类型。
    /// @param[in] pointerId 触点标识；鼠标为 0。
    void pointerMove(Point windowPosition,
                     Modifier modifiers = Modifier::None,
                     PointerDevice device = PointerDevice::Mouse,
                     std::uint32_t pointerId = 0);

    /// @brief 派发滚轮事件。
    /// @param[in] windowPosition 窗口坐标系中的位置，单位 DIP。
    /// @param[in] delta 滚轮格数，背离用户为正。
    /// @param[in] modifiers 按下的修饰键。
    void pointerWheel(Point windowPosition, float delta, Modifier modifiers = Modifier::None);

    /// @brief 指针离开窗口。
    ///
    /// 清除悬停状态，但有控件持有捕获时保留，使拖拽在窗口外仍然有效。
    void pointerLeave();

    /// @brief 路由一次按键。
    ///
    /// 没有处理函数消费 `Tab` 时焦点会移动，`Escape` 会取消指针捕获（按取消派发，
    /// 控件把按下态收回去）。
    /// @param[in] code 按键代码。
    /// @param[in] modifiers 按下的修饰键。
    /// @param[in] repeat 是否为按住不放产生的重复事件。
    /// @param[in] text 该键产生的 UTF-8 文本；仅在调用期间有效。
    /// @return 事件被消费或执行默认 Tab 导航时为 `true`；仅取消指针捕获不算消费。
    bool keyDown(KeyCode code,
                 Modifier modifiers = Modifier::None,
                 bool repeat = false,
                 std::string_view text = {});

    /// @brief 路由一次按键释放。
    /// @param[in] code 按键代码。
    /// @param[in] modifiers 按下的修饰键。
    void keyUp(KeyCode code, Modifier modifiers = Modifier::None);

    /// @brief 把文本投递给获得焦点的控件。
    /// @param[in] text UTF-8 文本，仅在调用期间有效。
    void textInput(std::string_view text);

    /// @brief 把输入法的组合串投递给获得焦点的控件。
    ///
    /// 组合串只用于就地显示；空串表示组合被取消或结束，提交后的最终文本仍由
    /// `textInput()` 送入。
    /// @param[in] text 当前组合串的 UTF-8 文本，仅在调用期间有效。
    void textComposition(std::string_view text);

    /// @brief 取消捕获并清除悬停；窗口失去激活状态时调用。
    void reset();

    /// @brief 设置指针捕获。
    ///
    /// `pointerDown` 会自动设置、`pointerUp` 会自动释放；捕获期间移动与释放都发给
    /// 捕获目标，即使指针已离开该控件。
    /// @param[in] widget 捕获指针的控件。
    void capture(Widget& widget);

    /// @brief 释放 `widget` 持有的指针捕获。
    /// @param[in] widget 请求释放捕获的控件；不是当前捕获目标时忽略。
    void releaseCapture(const Widget& widget);

    /// @brief 当前持有指针捕获的控件。
    /// @return 捕获目标；没有捕获时为 `nullptr`。
    Widget* captured() const;

    /// @brief 某个控件是否持有指针捕获。
    /// @param[in] widget 待查询的控件。
    /// @return 该控件持有捕获时为 `true`。
    bool isCaptured(const Widget& widget) const;

    /// @brief 指针当前悬停的控件。
    /// @return 悬停控件；指针不在任何控件上时为 `nullptr`。
    Widget* hovered() const;

    /// @brief 设置"悬停控件变了"的回调。
    ///
    /// 工具提示这类跟随指针的东西只有这一个入口：路由器知道指针进了哪个控件，但它不该
    /// 知道提示条长什么样。回调在路由完成之后调用，参数是新的悬停控件（指针离开所有控件
    /// 时为空）。传入空的 `std::function` 取消回调。
    /// @param[in] handler 回调；为空表示取消。
    void onHoverChanged(std::function<void(Widget*)> handler);

    /// @brief 本树的焦点管理器。
    /// @return 焦点管理器的引用。
    FocusManager& focus() noexcept;

    /// @brief 本树的焦点管理器。
    /// @return 焦点管理器的常量引用。
    const FocusManager& focus() const noexcept;

private:
    class Impl;
    std::unique_ptr<Impl> impl_;
};

/// @brief 一棵控件树的键盘焦点（设计 05 §9.2）。
///
/// 焦点链由可见、启用且可聚焦的控件按视觉顺序组成，并按 `Control::tabIndex`
/// 稳定排序，相同索引保持视觉顺序。`Tab` 与 `Shift+Tab` 沿链移动；焦点变化会向
/// 失去焦点与获得焦点的控件分别发送 `FocusEventArgs`。
///
/// @par 生命周期
/// 根控件必须比焦点管理器存活更久。
/// @par 线程安全
/// 仅限 UI 线程。
class JEWEL_API FocusManager {
public:
    /// @brief 为控件树根创建焦点管理器。
    /// @param[in] root 控件树根，必须比焦点管理器存活更久。
    explicit FocusManager(Widget& root);

    /// @brief 销毁焦点管理器并清除焦点。
    ~FocusManager();

    /// @brief 禁止复制：焦点状态不可复制。
    FocusManager(const FocusManager&) = delete;

    /// @brief 禁止复制赋值：焦点状态不可复制。
    FocusManager& operator=(const FocusManager&) = delete;

    /// @brief 控件树根。
    /// @return 构造时传入的根控件引用。
    Widget& root() const noexcept;

    /// @brief 当前拥有键盘焦点的控件。
    /// @return 焦点控件；没有焦点时为 `nullptr`。
    Widget* focused() const;
    /// @brief 按 Tab 顺序排列的可聚焦控件。
    ///
    /// 诊断、测试与 `Tab` 导航共用这份列表。
    /// @return 控件引用列表，顺序即 Tab 顺序。
    std::vector<Ref<Widget>> tabChain() const;

    /// @brief 把焦点移到 `widget`。
    /// @param[in] widget 目标控件。
    /// @return 目标不是本树中可聚焦且启用的控件时为 `false`，焦点保持不变。
    bool focus(Widget& widget);

    /// @brief 把焦点移到 Tab 链上的下一个控件，末尾回绕到开头。
    /// @return 焦点链为空时为 `false`。
    bool focusNext();

    /// @brief 把焦点移到 Tab 链上的上一个控件，开头回绕到末尾。
    /// @return 焦点链为空时为 `false`。
    bool focusPrevious();

    /// @brief 移除当前控件的焦点。
    void clear();

    /// @brief 设置“焦点控件变了”的回调。
    ///
    /// 焦点在控件之间移动或清空时调用，参数是新的焦点控件（没有焦点时为空）。提示条
    /// 服务借它处理焦点触发的显示与收起。传入空的 `std::function` 取消回调。
    /// @param[in] handler 回调；为空表示取消。
    void onFocusChanged(std::function<void(Widget*)> handler);

private:
    class Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace jewel
