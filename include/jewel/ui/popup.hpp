#pragma once

/// @file
/// @brief 浮层 `Popup`：把一份内容放进自己的窗口，贴着锚点显示。

// MSVC 在未传入 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/dispatcher_object.hpp>
#include <jewel/core/export.hpp>
#include <jewel/core/geometry.hpp>
#include <jewel/core/ref.hpp>
#include <jewel/ui/element.hpp>

namespace jewel {

/// @brief 顶层窗口，定义在 `ui/window.hpp`。
class Window;

/// @brief 控件基类，定义在 `ui/widget.hpp`。
class Widget;

/// @brief 浮层相对锚点的首选方向。
///
/// 首选方向装不下时会翻到对面，因此它表达的是"优先摆哪边"，而不是"必须摆哪边"。
enum class PopupPlacement {
    Below, ///< 锚点下方，左对齐。
    Above, ///< 锚点上方，左对齐。
    Right, ///< 锚点右侧，上对齐。
    Left   ///< 锚点左侧，上对齐。
};

/// @brief 计算浮层该摆在哪儿。
///
/// 纯几何：不碰窗口、不碰平台，因此可以直接用矩形验证。锚点、浮层尺寸与工作区都在同一个
/// 坐标系里（浮层用屏幕坐标）。首选方向装不下就翻到对面，最后再夹进工作区；浮层比工作区
/// 还大时只夹左上角，避免把标题区推到屏幕外。
/// @param[in] anchor 锚点矩形。
/// @param[in] extent 浮层尺寸。
/// @param[in] workArea 可用的屏幕工作区。
/// @param[in] placement 首选方向。
/// @param[in] gap 锚点与浮层之间的间距。
/// @return 浮层矩形；尺寸与 `extent` 相同。
JEWEL_API Rect placePopup(Rect anchor,
                          Size extent,
                          Rect workArea,
                          PopupPlacement placement,
                          float gap);

/// @brief 按内容的**可见本体**摆放浮层窗口。
///
/// 内容可以为自己画的效果（阴影、光晕）在四周预留空白（`Widget::visualInset()`），窗口
/// 因此比可见本体大一圈。摆放要用可见本体去算方向与夹紧，再把落点往回收一圈：否则提示条
/// 会离锚点整整多出一个留白，屏幕上看起来就是"贴着不该贴着的地方"。
/// @param[in] anchor 锚点矩形。
/// @param[in] windowExtent 浮层窗口的尺寸，含四周留白。
/// @param[in] inset 内容四周的留白。
/// @param[in] workArea 可用的屏幕工作区。
/// @param[in] placement 首选方向。
/// @param[in] gap 锚点与可见本体之间的间距。
/// @return 浮层窗口矩形，含四周留白。
JEWEL_API Rect placePopupWindow(Rect anchor,
                                Size windowExtent,
                                Thickness inset,
                                Rect workArea,
                                PopupPlacement placement,
                                float gap);

/// @brief 浮层：一份内容 + 一个归属窗口，贴着锚点出现在自己的窗口里。
///
/// 它**不是控件**，不进控件树：内容被挂进一个独立的、归属当前窗口的浮层窗口（见设计 05
/// §12.2.2 —— 不抢激活、不进任务栏、随归属窗口结束）。这样做是因为 PC 上的浮层必须能越过
/// 窗口边界：菜单拉到窗口外面、提示条顶到屏幕边缘，窗口内的一层布是做不到的。
///
/// 内容只有一份：窗口在第一次打开时创建，之后 `showAt()` 只负责重新摆放并显示，`hide()`
/// 只隐藏——反复弹同一个提示条不会反复创建交换链。
///
/// @par 线程安全
/// 仅限 UI 线程。
class JEWEL_API Popup : public DispatcherObject {
public:
    /// @brief 为某个窗口创建浮层。
    ///
    /// 归属窗口必须活得比浮层久：浮层窗口随它一起结束。
    /// @param[in] owner 归属窗口。
    explicit Popup(Window& owner);

    /// @brief 销毁浮层及其窗口。
    ~Popup() override;

    /// @brief 设置浮层内容。
    ///
    /// 已经打开时立即替换；关闭状态下只记录，下次打开前应用。
    /// @param[in] value 内容元素。
    /// @return 自身引用，便于链式调用。
    Popup& content(Element value);

    /// @brief 直接挂一个已经构造好的控件。
    ///
    /// 菜单这类控件带着回调与状态，塞不进元素快照（`Element(Widget)` 只带走属性），因此
    /// 给一条与 `Window::content(Ref<Widget>)` 同形的通道。它与元素通道互斥，后设的生效。
    /// @param[in] view 内容控件。
    /// @return 自身引用，便于链式调用。
    Popup& content(Ref<Widget> view);

    /// @brief 设置首选方向。
    /// @param[in] value 方向；装不下时自动翻到对面。
    /// @return 自身引用，便于链式调用。
    Popup& placement(PopupPlacement value);

    /// @brief 设置锚点与浮层的间距。
    /// @param[in] value 间距，单位 DIP。
    /// @return 自身引用，便于链式调用。
    Popup& gap(float value);

    /// @brief 让浮层忽略指针输入。
    ///
    /// 提示条必须打开它：否则指针一"进入"提示条，下面的控件收到离开事件，刚弹出来的
    /// 提示条会立刻被收起。菜单这类需要点击的浮层不能打开。
    /// @return 自身引用，便于链式调用。
    Popup& ignoresPointer();

    /// @brief 使用逐像素透明的窗口。
    ///
    /// 打开后系统不再提供圆角与投影：剪影与阴影都由内容自己画（设计包的 `TooltipVisual`
    /// 一类实现负责），代价是每帧要把像素读回内存再交给系统合成，因此只适合小面积、静态的
    /// 浮层。默认关闭——系统画的圆角与阴影更便宜，也和 Win11 的原生观感一致。
    /// @return 自身引用，便于链式调用。
    Popup& transparent();

    /// @brief 让浮层抢焦点。
    ///
    /// 浮层默认不抢激活：显示时用 `SW_SHOWNOACTIVATE`，被点到也不激活（`MA_NOACTIVATE`），
    /// 归属窗口的标题栏不会变灰。自己管键盘的浮层（例如独立弹出的菜单）打开它才收得到
    /// 方向键与 Esc，代价是它一失焦就消失。挂在控件上的菜单**不**用它——键盘由宿主窗口
    /// 转交，抢了激活反而会把用户手里的焦点带走。
    /// @return 自身引用，便于链式调用。
    Popup& activates();

    /// @brief 设置是否把浮层限制在归属窗口客户区内摆放。
    ///
    /// 默认按屏幕工作区定位，允许浮层越过窗口边界；导航窄栏的提示条等需要始终留在
    /// 窗口内侧的浮层打开它。即使首选方向在窗口内装不下，也会翻到另一侧并夹进客户区。
    /// @param[in] value 限制在窗口客户区内时为 `true`。
    /// @return 自身引用，便于链式调用。
    Popup& constrainToOwner(bool value = true);

    /// @brief 在锚点旁边打开浮层。
    ///
    /// 第一次调用会创建浮层窗口并按内容定尺寸（因此不会有"先按默认尺寸闪一下"的一帧），
    /// 之后的调用复用同一个窗口。
    /// @param[in] anchor 锚点矩形，**归属窗口客户区坐标**，单位 DIP。
    void showAt(Rect anchor);

    /// @brief 在某个控件旁边打开浮层。
    ///
    /// 锚点取控件在归属窗口里的实际位置（`Widget::boundsInRoot()`）——菜单挂在按钮下
    /// 面时就是这一行，不必自己换算。
    /// @param[in] anchor 锚点控件，必须与浮层同属一个窗口。
    void showAt(const Widget& anchor);

    /// @brief 隐藏浮层但保留窗口，下次打开更快。
    void hide();

    /// @brief 浮层当前是否可见。
    /// @return 可见时为 `true`。
    bool isOpen() const noexcept;

    /// @brief 浮层自己的窗口。
    /// @return 窗口指针；尚未打开过时为空。
    Window* window() const noexcept;

private:
    /// @brief 内容四周为自绘效果预留的空白。
    /// @return 四边留白，单位 DIP；没有内容或内容不需要时全为 0。
    Thickness contentInset() const;

    Window* owner_ = nullptr;
    Element content_;
    Ref<Widget> view_;
    PopupPlacement placement_ = PopupPlacement::Below;
    float gap_ = 4.0f;
    bool ignoresPointer_ = false;
    bool transparent_ = false;
    bool activates_ = false;
    bool constrainToOwner_ = false;
    Ref<Window> window_;
};

} // namespace jewel
