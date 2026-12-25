#pragma once

/// @file
/// @brief 保留式 UI 树节点 `Widget` 与元素绑定装配入口。

// MSVC 在未传入 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/binding.hpp>
#include <jewel/core/dispatcher_object.hpp>
#include <jewel/core/export.hpp>
#include <jewel/core/ref.hpp>
#include <jewel/core/result.hpp>
#include <jewel/core/subscription.hpp>
#include <jewel/animation/property_target.hpp>
#include <jewel/graphics/geometry.hpp>
#include <jewel/graphics/shape_hit.hpp>
#include <jewel/graphics/shape.hpp>
#include <jewel/graphics/transform.hpp>
#include <jewel/style/theme.hpp>
#include <jewel/ui/command.hpp>
#include <jewel/ui/cursor.hpp>
#include <jewel/ui/element.hpp>
#include <jewel/ui/input.hpp>
#include <jewel/ui/paint_context.hpp>
#include <jewel/ui/popup.hpp>
#include <jewel/ui/property_descriptor.hpp>

#include <any>
#include <cstdint>
#include <functional>
#include <initializer_list>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace jewel {

/// @brief 动画与时间线。
namespace anim {
/// @brief 推进、替换与登记动画的时钟；窗口持有一份。
class AnimationScheduler;
} // namespace anim

/// @brief UI 树的保留式节点，承载视觉属性、两趟布局、命中测试与失效。
class Widget;

/// @brief 顶层窗口，定义在 `ui/window.hpp`。
class Window;

/// @brief 控件、布局与输入之间的内部访问入口。
namespace detail {

/// @brief 声明管道的构建器访问入口。
class PropertyPipe;
/// @brief 不可变声明属性表；与实例上的当前属性值分开保存。
struct PropertyTable;
/// @brief 直接访问控件私有状态与附加属性的访问器。
class WidgetAccess;
/// @brief 同时使测量和显示列表失效，只沿父链传播一次。
/// @param[in,out] widget 内容或外观发生变化的控件。
inline void invalidateMeasureAndPaint(Widget& widget);
/// @brief 输入路由使用的私有访问器。
class InputAccess;
/// @brief 命中测试使用的私有访问器。
class HitTestAccess;
/// @brief 元素快照的类型擦除载荷。
struct ElementPayload;

/// @brief 首次观察属性时才创建的观察者集合。
class PropertyObserverList;

// 框架的布局与绘制入口：控件的 `measure()`、`arrange()` 与 `paint()` 保持
// protected，只有布局过程、渲染器与测试调用这些函数。
/// @brief 执行一次测量。
/// @param[in,out] widget 待测量的控件。
/// @param[in] availableSize 父控件提供的可用尺寸，单位 DIP。
/// @return 控件的内容尺寸，单位 DIP。
Size measureWidget(Widget& widget, Size availableSize);
/// @brief 执行一次排列。
/// @param[in,out] widget 待排列的控件。
/// @param[in] slot 父控件分配的矩形，单位 DIP。
void arrangeWidget(Widget& widget, Rect slot);
/// @brief 执行一次绘制。
/// @param[in,out] widget 待绘制的控件。
/// @param[in,out] context 接收绘制指令的上下文。
void paintWidget(Widget& widget, PaintContext& context);
/// @brief 估计一次绘制会产出多少条指令
///
/// 绘制前用它预留记录器的容量；记录器按需增长时要重搬形状与画刷，逐帧重录一棵
/// 大树时这笔重搬会成为主要开销。
/// @param[in,out] widget 待绘制的根控件；缺失的显示列表会被顺带录制。
/// @return 指令数的上界，含裁剪与图层标记。
std::size_t paintCommandEstimate(Widget& widget);
} // namespace detail
/// @brief 水平对齐方式。
enum class HorizontalAlignment {
    Left,    ///< 靠左对齐。
    Center,  ///< 水平居中。
    Right,   ///< 靠右对齐。
    Stretch  ///< 拉伸以填满可用宽度。
};
/// @brief 垂直对齐方式。
enum class VerticalAlignment {
    Top,     ///< 靠上对齐。
    Center,  ///< 垂直居中。
    Bottom,  ///< 靠下对齐。
    Stretch  ///< 拉伸以填满可用高度。
};

/// @brief 控件的可见性三态（设计 05 §3.2）。
///
/// 与布尔相比，"不可见"分成两种：仍然占位的 `Hidden` 与完全不参与布局的
/// `Collapsed`。`Hidden` 常用于保留位置做淡入淡出、占位骨架或切换动画；`Collapsed`
/// 用于真正把控件从布局里拿掉。
enum class Visibility : std::uint8_t {
    Visible,   ///< 参与布局、绘制、命中测试与输入。
    Hidden,    ///< 参与布局（保留位置），但不绘制、不命中、不接收输入。
    Collapsed  ///< 完全不参与布局：父控件不为它分配任何空间。
};

/// @brief 命中测试的开关，默认值对应一次普通的指针查询。
struct HitTestOptions {
    bool includeInvisible = false; ///< 为 `true` 时也命中不可见控件，仅供调试。
    /// @brief 形状边界之外的命中容差，单位 DIP
    ///
    /// 细线描边（图标、1px 边框）的内部区域几乎为零，没有容差就点不中。容差只把
    /// 边界带纳入命中，形状之外的留白仍然点不中；默认 0 表示不做任何放宽。
    float tolerance = 0.0f;
};

/// @brief 命中测试的结果，未命中任何控件时 `target` 为空。
struct HitTestResult;

/// @brief UI 树的保留式节点，承载视觉属性、两趟布局、命中测试与失效。
///
/// 控件归属于 UI 线程（它们是 `DispatcherObject`）。视觉 setter 只记录取值并
/// 标记对应的失效通道；在控件挂载并完成一次布局之前，不会发生主题、字体、
/// 纹理或布局计算，这正是声明式构建保持廉价的原因。
///
/// 每个 setter 在取值不变时都不做任何事，因此用相同属性重建视图不会安排任何
/// 工作。
///
/// @par 线程安全
/// 仅限 UI 线程。
/// @par 生命周期
/// 由 `Ref<T>` 或父控件的子列表持有；子控件不得比父控件活得更久。
class JEWEL_API Widget : public DispatcherObject {
public:
    /// @brief 以调度器构造控件。
    /// @param[in] dispatcher 控件所属的调度器。
    explicit Widget(Dispatcher& dispatcher);
    /// @brief 销毁控件，并断开它与父控件的关联。
    ~Widget() override;

    /// @brief 禁止复制：控件身份不可复制。
    Widget(const Widget&) = delete;
    /// @brief 禁止复制赋值：控件身份不可复制。
    Widget& operator=(const Widget&) = delete;

    // 外观与合成：这些 setter 只标记视觉通道，布局不变，
    // 因此合成器可以在不重新布局的情况下为它们做动画。
    /// @brief 设置可见性三态。
    ///
    /// `Collapsed` 让控件退出布局；`Hidden` 保留布局位置但不绘制、不命中。两者之间
    /// 的切换不改变布局，因此只标记合成通道。
    /// @param value 新的可见性。
    /// @return 控件自身，便于链式调用。
    Widget& visibility(Visibility value);
    /// @brief 设置可见性的布尔简写。
    ///
    /// `true` 等价于 `Visibility::Visible`，`false` 等价于 `Visibility::Collapsed`；
    /// 需要"不可见但占位"时用 `visibility(Visibility::Hidden)`。
    /// @param value `false` 表示折叠。
    /// @return 控件自身，便于链式调用。
    Widget& visible(bool value);
    /// @brief 设置不透明度。
    /// @param value 不透明度，取值 0 到 1，越界值截断到端点；0 同时跳过绘制。
    /// @return 控件自身，便于链式调用。
    Widget& opacity(float value);
    /// @brief 设置控件本体的模糊半径。
    ///
    /// 整个控件（自身绘制与子树）先渲染到离屏纹理，再做类高斯模糊，因此边缘会向外
    /// 柔和扩散。裁剪（`clipToBounds()` 与 `clip(shape)`）在合成组之前打开，模糊
    /// 因此被限制在控件的裁剪形状内。
    /// @param radius 模糊半径，单位 DIP；0 表示不模糊，负值按 0 处理。
    /// @return 控件自身，便于链式调用。
    Widget& blur(float radius);
    /// @brief 设置渲染变换。
    ///
    /// 变换只影响绘制，不改变父控件分配的尺寸。
    /// @param value 二维仿射变换。
    /// @return 控件自身，便于链式调用。
    Widget& transform(Transform2D value);
    /// @brief 设置渲染变换的中心点。
    /// @param value 相对包围盒的变换原点，默认 (0.5, 0.5)。
    /// @return 控件自身，便于链式调用。
    Widget& transformOrigin(TransformOrigin value);
    /// @brief 设置是否在自身边界处裁剪子树。
    ///
    /// 该裁剪与 `clip` 指定的形状共同生效。
    /// @param value `true` 表示裁剪到本控件边界。
    /// @return 控件自身，便于链式调用。
    Widget& clipToBounds(bool value);
    /// @brief 设置解析式裁剪形状。
    /// @param value 局部坐标下的裁剪形状；空形状表示移除裁剪。
    /// @return 控件自身，便于链式调用。
    Widget& clip(Shape value);

    // 命中测试。
    /// @brief 设置自定义命中几何。
    /// @param value 局部坐标下的命中形状；空形状表示使用布局包围盒。
    /// @return 控件自身，便于链式调用。
    Widget& hitTestShape(Shape value);
    /// @brief 设置本控件与子树是否参与命中测试。
    /// @param value `false` 表示对指针完全透明。
    /// @return 控件自身，便于链式调用。
    Widget& hitTestVisible(bool value);
    /// @brief 设置指针停在本控件上时的形状。
    ///
    /// 形状沿控件树继承：子控件不表态时用最近一个表态的祖先的形状。只换形状，颜色与
    /// 大小由系统的指针方案决定。
    /// @param value 指针形状；`CursorShape::Default` 表示不表态。
    /// @return 控件自身，便于链式调用。
    Widget& cursor(CursorShape value);

    // 布局输入。
    /// @brief 设置外边距。
    /// @param value 控件四周保留的空间，单位 DIP。
    /// @return 控件自身，便于链式调用。
    Widget& margin(Thickness value);
    /// @brief 设置内边距。
    /// @param value 边界与内容之间的空间，单位 DIP；会影响控件自身尺寸。
    /// @return 控件自身，便于链式调用。
    Widget& padding(Thickness value);
    /// @brief 设置水平对齐方式。
    /// @param value 父控件分配宽度内的对齐方式。
    /// @return 控件自身，便于链式调用。
    Widget& horizontalAlignment(HorizontalAlignment value);
    /// @brief 设置垂直对齐方式。
    /// @param value 父控件分配高度内的对齐方式。
    /// @return 控件自身，便于链式调用。
    Widget& verticalAlignment(VerticalAlignment value);
    /// @brief 设置最小宽度。
    /// @param value 最小宽度，单位 DIP；负值按 0 处理。
    /// @return 控件自身，便于链式调用。
    Widget& minWidth(float value);
    /// @brief 设置最大宽度。
    /// @param value 最大宽度，单位 DIP；0 表示不受限。
    /// @return 控件自身，便于链式调用。
    Widget& maxWidth(float value);
    /// @brief 设置最小高度。
    /// @param value 最小高度，单位 DIP；负值按 0 处理。
    /// @return 控件自身，便于链式调用。
    Widget& minHeight(float value);
    /// @brief 设置最大高度。
    /// @param value 最大高度，单位 DIP；0 表示不受限。
    /// @return 控件自身，便于链式调用。
    Widget& maxHeight(float value);

    // 声明式子控件（设计 05 §2.2）。
    /// @brief 替换声明的子控件列表。
    ///
    /// 每个条目都是控件转换成的元素，因此列表是异构的；只有构建器使用它。
    /// 已挂载控件的子控件由协调器填充，不来自这里。
    /// @param value 声明的子元素列表。
    /// @return 控件自身，便于链式调用。
    Widget& children(std::initializer_list<Element> value);
    /// @brief 用一列元素替换声明的子控件列表。
    ///
    /// 数量在运行期才知道时（重复器、手写循环）用这个重载：它能接管 `std::vector`
    /// 而不用先摊成初始化列表。
    /// @param value 声明的子元素列表。
    /// @return 控件自身，便于链式调用。
    Widget& children(std::vector<Element> value);
    /// @brief 本构建器声明的子元素。
    /// @return 子元素视图；已挂载的控件为空。
    std::span<const Element> declaredChildren() const noexcept { return declaredChildren_; }

    // 主题（设计 05 §8.2）。
    /// @brief 本控件绘制时使用的主题。
    ///
    /// 依次取自身覆盖、最近祖先的覆盖，树未挂载时取默认快照；控件从这里读取
    /// 全部颜色、字体与圆角。
    /// @return 生效主题的常量引用。
    const Theme& theme() const noexcept;
    /// @brief 为本控件及其子树设置主题覆盖。
    ///
    /// 新快照可能改变字体与画刷，因此测量与绘制会向下失效。
    /// @param value 主题快照。
    /// @return 控件自身，便于链式调用。
    Widget& theme(Theme value);
    /// @brief 本控件自身是否带有主题覆盖。
    /// @return 带覆盖时为 `true`；祖先仍可能另有覆盖。
    bool hasThemeOverride() const noexcept { return theme_.has_value(); }

    // 属性（设计 05 §3.4）：setter、`Element` 值与绑定都经过属性键写入，
    // 失效通道由键负责，任何代码都不绕开键直接写属性。
    /// @brief 通过属性键写入一个属性，取值变化时通知观察者。
    /// @tparam T 属性类型。
    /// @param[in] key 属性键。
    /// @param value 新取值。
    /// @return 控件自身，便于链式调用。
    template <class T>
    Widget& setProperty(const PropertyDescriptor<T>& key, T value) {
        if (key.write(*this, value)) {
            notifyPropertyChanged(key);
        }
        return *this;
    }

    /// @brief 通过属性键读取一个属性。
    /// @tparam T 属性类型。
    /// @param[in] key 属性键。
    /// @return 当前取值。
    template <class T>
    T getProperty(const PropertyDescriptor<T>& key) const {
        return key.read(*this);
    }

    /// @brief 把属性包成动画目标（设计 05 §11.3）。
    ///
    /// 目标只持有读写回调与通道身份，不延长控件寿命；控件销毁后目标必须一并丢弃。
    /// @tparam T 属性类型。
    /// @param[in] key 属性键。
    /// @return 动画目标。
    template <class T>
    anim::PropertyTarget<T> operator[](const PropertyDescriptor<T>& key) {
        return propertyTarget(key);
    }

    /// @brief 把属性包成动画目标（只读用法）。
    /// @tparam T 属性类型。
    /// @param[in] key 属性键。
    /// @return 动画目标。
    template <class T>
    anim::PropertyTarget<T> operator[](const PropertyDescriptor<T>& key) const {
        return propertyTarget(key);
    }

    /// @brief 把属性包成动画目标。
    ///
    /// 通道身份由控件地址、属性键地址与子通道序号组成，因此同一控件同一属性上的新动画
    /// 会替换旧动画。写入走属性键的写入路径（失效照常发生），但**不**触发观察者通知：
    /// 动画每帧都在写，让绑定与模板跟着抖动没有意义。
    /// @tparam T 属性类型。
    /// @param[in] key 属性键。
    /// @return 动画目标；只读控件得到的目标写入无效。
    template <class T>
    anim::PropertyTarget<T> propertyTarget(const PropertyDescriptor<T>& key) {
        const PropertyDescriptor<T>* keyPointer = &key;
        return anim::PropertyTarget<T>(
            [this, keyPointer] { return keyPointer->read(*this); },
            [this, keyPointer](const T& value) { keyPointer->write(*this, value); },
            anim::ChannelId{this, keyPointer, 0});
    }

    /// @brief 把属性包成只读的动画目标。
    /// @tparam T 属性类型。
    /// @param[in] key 属性键。
    /// @return 动画目标；只能读当前值。
    template <class T>
    anim::PropertyTarget<T> propertyTarget(const PropertyDescriptor<T>& key) const {
        const PropertyDescriptor<T>* keyPointer = &key;
        return anim::PropertyTarget<T>([this, keyPointer] { return keyPointer->read(*this); }, {},
                                       anim::ChannelId{this, keyPointer, 0});
    }

    /// @brief 把一个绑定挂到属性上（设计 05 §3.4）。
    ///
    /// 属性管道可直接声明绑定，但只覆盖由元素树创建的控件。命令式创建
    /// 的对象（窗口根、宿主内自建的控件）用这个入口，写入路径与声明式完全一致：
    /// 只经属性键、只走键声明的失效通道，可写绑定还会把控件侧的变化写回来源。
    /// 实例必须已关联调度器，但不必已进入控件树。分离构建器请用 `属性 << 绑定` 管道。
    /// @tparam T 属性值类型。
    /// @param[in] key 属性键。
    /// @param[in] binding 值来源。
    /// @throws LogicError 控件未关联调度器时，在读取值和订阅之前抛出。
    template <class T>
    void bindProperty(const PropertyDescriptor<T>& key, const Binding<T>& binding) {
        installBinding(key, binding, false);
    }

    /// @brief 观察一个属性。
    ///
    /// 处理器在每次真实变化时运行一次，无论写入来自哪条路径；`TwoWay` 绑定与
    /// `TemplateBinding` 都建立在此之上。
    /// @tparam T 属性类型。
    /// @tparam Handler 处理器类型，需可转换为 `std::function<void(const T&)>`。
    /// @param[in] key 属性键。
    /// @param[in] handler 属性变化时调用的处理器。
    /// @return 订阅句柄；销毁后停止通知。
    template <class T, class Handler>
    Subscription observeProperty(const PropertyDescriptor<T>& key, Handler&& handler) {
        const PropertyDescriptor<T>* keyPointer = &key;
        std::function<void(const T&)> callback = std::forward<Handler>(handler);
        return addPropertyObserver(
            key, [keyPointer, callback = std::move(callback)](const Widget& widget) {
                callback(keyPointer->read(widget));
            });
    }

    /// @brief 把 `subscriptions` 保存到 `key` 的绑定槽位，替换原有绑定。
    ///
    /// 手工登记的订阅归实例所有，不随无关的元素声明重建而清除。
    /// @param[in] key 属性键。
    /// @param[in] subscriptions 需要保活的订阅。
    void trackBinding(const PropertyDescriptorBase& key, std::vector<Subscription> subscriptions);

    /// @brief 不增加引用计数的自身句柄。
    ///
    /// 供不得延长控件寿命的回调使用；只对已被树持有的控件有意义。
    /// @return 指向本控件的弱引用。
    WeakRef<Widget> weakSelf() noexcept;

    /// @brief 运行某个属性的观察者。
    ///
    /// 由所有经过属性键的写入路径调用；协调器应用类型擦除的值时无法调用带
    /// 类型的 `setProperty`，因此该函数是公开的。
    /// @param[in] key 属性键。
    void notifyPropertyChanged(const PropertyDescriptorBase& key);

    /// @brief 是否设置过某个附加属性。
    ///
    /// 空字符串与 0 也是已设置的有效取值，与"从未设置"不同；徽标等附着控件用它区分
    /// "空标签大徽标/小徽标"与"没有附着"。
    /// @param[in] property 属性标识。
    /// @return 已设置时为 `true`。
    bool hasAttached(const PropertyDescriptorBase& property) const noexcept;

    /// @brief 移除一个附加属性，按键声明的通道失效并通知观察者。
    ///
    /// 属性本来就不存在时不做任何事。
    /// @param[in] property 属性标识。
    /// @return 控件自身，便于链式调用。
    Widget& clearAttached(const PropertyDescriptorBase& property);

    // 标识与登记。
    /// @brief 设置兄弟之间的稳定标识，供协调器使用（M3-S3.2）。
    /// @param value 标识；空串表示不参与标识匹配。
    /// @return 控件自身，便于链式调用。
    Widget& key(std::string_view value);
    /// @brief 设置任意用户数据。
    ///
    /// 框架不使用该数据，只由应用自行读取。
    /// @param value 任意类型的用户数据。
    /// @return 控件自身，便于链式调用。
    Widget& tag(std::any value);
    /// @brief 设置父控件内的绘制顺序。
    /// @param value 顺序值，数值越大越晚绘制。
    /// @return 控件自身，便于链式调用。
    Widget& zIndex(int value);

    /// @brief 设置工具提示文字。
    ///
    /// 指针在这个控件上停留一小会儿就弹出一条提示，移开就收起。空串表示没有提示。
    /// 提示本身是浮层窗口（不抢焦点、能越过窗口边界），由所在窗口统一驱动，控件不必
    /// 自己处理悬停计时。
    /// @param value 提示文字，UTF-8 编码。
    /// @return 控件自身，便于链式调用。
    Widget& tooltip(std::string value);

    /// @brief 点击这个控件时打开的浮层内容。
    ///
    /// 通常是一个 `Menu`：按钮点一下、菜单在它**左下角**展开（与触发器左对齐），选完或
    /// 失焦就收起。浮层由所在窗口统一创建与复用（抢焦点、失焦关闭、Esc 收起都走同一套），
    /// 控件只声明"点我打开什么"。再次点击同一个控件会把它收起来，也就是开关语义。
    /// @param content 浮层内容；空引用表示不打开任何东西。
    /// @return 控件自身，便于链式调用。
    Widget& flyout(Ref<Widget> content);

    /// @brief 设置点击浮层相对控件的首选方向。
    ///
    /// 默认 `Below`：与控件左侧对齐、贴在下方；`Right` 贴在控件右侧并顶部对齐，
    /// `Left` 贴在左侧，`Above` 贴在顶部。只影响点击浮层，不影响右键菜单与子菜单。
    /// 方向在浮层打开时读取，写入不触发布局或绘制失效。
    /// @param value 首选方向。
    /// @return 控件自身，便于链式调用。
    Widget& flyoutPlacement(PopupPlacement value);

    /// @brief 当前点击浮层的首选方向。
    /// @return 首选方向；默认 `Below`。
    PopupPlacement flyoutPlacement() const noexcept { return flyoutPlacementValue(); }

    /// @brief 右键这个控件时打开的浮层内容。
    ///
    /// 锚点是按下时的指针位置（不是控件左上角），这也是上下文菜单与下拉菜单唯一的区别。
    /// 找不到时沿父链往上问，因此把菜单挂在容器上也能覆盖整片区域。
    /// @param content 浮层内容；空引用表示不打开任何东西。
    /// @return 控件自身，便于链式调用。
    Widget& contextMenu(Ref<Widget> content);

    /// @brief 手动打开自己身上的浮层。
    ///
    /// 默认手势已经覆盖了常见用法（激活开 flyout、右键开上下文菜单），这条入口留给
    /// 加速器（`Alt+↓`）、长按、双击这类自定义手势。它和默认手势共用同一个浮层，
    /// 因此"再叫一次就是收起"的开关语义同样成立。
    void showFlyout();

    /// @brief 手动打开自己身上的上下文菜单，锚点是自己左下角。
    ///
    /// 键盘上的"右键"（`Shift+F10`、菜单键）走的就是这条：没有指针位置可用，把菜单挂在
    /// 控件左下角。
    void showContextMenu();

    /// @brief 收起自己打开的浮层。
    void hideFlyout();

protected:
    /// @brief 控件被"激活"时的统一出口（点击、`Enter`、`Space`）。
    ///
    /// 基类只做一件事：身上挂了浮层就打开它——键盘和指针因此走同一条路，不会出现
    /// "鼠标能点开、空格没反应"。派生的控件在这里追加自己的激活行为。
    virtual void onActivated();

    /// @brief 这个控件此刻要打开的点击浮层。
    ///
    /// 控件被激活（点击、`Enter`、`Space`）与 `showFlyout()` 时窗口调用它决定打开什么：
    /// 默认实现返回 `flyout()` 属性——用户用 `flyout(...)` 声明的那份，它随元素快照一起
    /// 走。浮层内容取决于当前状态的控件重写它：先按当下的数据把浮层准备好再返回（下拉
    /// 选择框的菜单就是这么给的）；返回空表示此刻没有浮层可开，激活不产生任何效果。
    /// @return 浮层内容控件；此刻没有浮层时为空。
    virtual Ref<Widget> flyoutForOpening();

    /// @brief 挂在自己身上的浮层打开或收起的时候被叫一下。
    ///
    /// 浮层什么时候开合归窗口管（点外面、`Esc`、选完一项都会收起），但"展开态"长什么
    /// 样只有控件自己知道：控件可以据此更新外观（下拉选择框把箭头翻上去）。默认什么也
    /// 不做。
    /// @param[in] open 浮层刚打开为 `true`，刚收起为 `false`。
    virtual void onFlyoutChanged(bool open);

    /// @brief 这个控件此刻要打开的上下文菜单。
    ///
    /// 窗口在右键、`Shift+F10` 与 `showContextMenu()` 时沿父链问每一个控件：第一个返回
    /// 非空菜单的就是宿主。默认实现返回 `contextMenu()` 属性——用户用 `contextMenu(...)`
    /// 声明的那份，它随元素快照一起走。菜单内容取决于当前状态的控件重写它：先按当下的
    /// 选区、剪贴板或撤销栈把菜单准备好，再返回（文本框的默认右键菜单就是这么给的）；
    /// 返回空表示这个控件此刻没有菜单，窗口继续问它的父控件。
    /// @return 菜单控件；此刻没有菜单时为空。
    virtual Ref<Widget> contextMenuForOpening();

public:
private:
    /// @brief `Widget.Flyout` 的读端：属性键按值返回。
    Ref<Widget> flyoutValue() const { return flyout_; }
    /// @brief `Widget.ContextMenu` 的读端：属性键按值返回。
    Ref<Widget> contextMenuValue() const { return contextMenu_; }
    /// @brief `Widget.FlyoutPlacement` 的读端。
    PopupPlacement flyoutPlacementValue() const noexcept { return flyoutPlacement_; }
    void writeFlyout(Ref<Widget> value);
    void writeFlyoutPlacement(PopupPlacement value);
    void writeContextMenu(Ref<Widget> value);

public:
    /// @brief `Widget.Flyout` 属性键。
    ///
    /// 写成属性而不是普通成员，是因为浮层内容要能穿过 `Element` 快照：元素是声明式的，
    /// 快照只带属性，普通成员在重建时会悄悄丢掉。取值不改变这颗控件的任何通道——浮层
    /// 在**下一次**点击时才读它。
    /// @param Flyout 键名中的属性名，用于属性表与绑定查找。
    /// @param None 失效实参：浮层内容不影响本控件的测量与绘制。
    /// @return 以 `"Widget.Flyout"` 为名的属性键。
    static inline const PropertyDescriptor<Ref<Widget>> FlyoutProperty =
        detail::makeProperty<Ref<Widget>, Widget, &Widget::writeFlyout, &Widget::flyoutValue>(
            "Widget.Flyout", Invalidation::None);
    /// @brief `Widget.FlyoutPlacement` 属性键。
    ///
    /// 随元素快照保留，浮层下一次打开时按它选择方向。
    /// @param FlyoutPlacement 键名中的属性名，用于属性表与绑定查找。
    /// @param None 失效实参：浮层方向不影响本控件的测量与绘制。
    /// @return 以 `"Widget.FlyoutPlacement"` 为名的属性键。
    static inline const PropertyDescriptor<PopupPlacement> FlyoutPlacementProperty =
        detail::makeProperty<PopupPlacement, Widget, &Widget::writeFlyoutPlacement,
                             &Widget::flyoutPlacementValue>("Widget.FlyoutPlacement",
                                                            Invalidation::None);
    /// @brief `Widget.ContextMenu` 属性键。
    /// @param ContextMenu 键名中的属性名，用于属性表与绑定查找。
    /// @param None 失效实参：右键菜单不影响本控件的测量与绘制。
    /// @return 以 `"Widget.ContextMenu"` 为名的属性键。
    static inline const PropertyDescriptor<Ref<Widget>> ContextMenuProperty =
        detail::makeProperty<Ref<Widget>, Widget, &Widget::writeContextMenu,
                             &Widget::contextMenuValue>("Widget.ContextMenu", Invalidation::None);

    // 查询。
    /// @brief 是否已挂载到窗口。
    /// @return 已挂载时为 `true`。
    bool isLoaded() const noexcept { return loaded_; }

    /// @brief 可见性三态。
    /// @return 当前的可见性。
    Visibility visibility() const noexcept { return visibility_; }

    /// @brief 是否可见（参与绘制与命中）。
    /// @return `Visibility::Visible` 时为 `true`。
    bool isVisible() const noexcept { return visibility_ == Visibility::Visible; }

    /// @brief 父控件是否应为本控件分配空间。
    ///
    /// 只有 `Collapsed` 返回 `false`；容器用它决定是否参与布局，绘制与命中则用
    /// `isVisible()`。
    /// @return 参与布局时为 `true`。
    bool participatesInLayout() const noexcept { return visibility_ != Visibility::Collapsed; }

    /// @brief 不透明度。
    /// @return 取值 0 到 1。
    float opacity() const noexcept { return opacity_; }

    /// @brief 控件本体的模糊半径。
    /// @return 模糊半径，单位 DIP；0 表示不模糊。
    float blur() const noexcept { return blurRadius_; }

    /// @brief 渲染变换。
    /// @return 当前二维仿射变换。
    Transform2D transform() const noexcept { return transform_; }

    /// @brief 渲染变换的中心点。
    /// @return 相对包围盒的变换原点。
    TransformOrigin transformOrigin() const noexcept { return transformOrigin_; }

    /// @brief 是否在自身边界处裁剪子树。
    /// @return 启用裁剪时为 `true`。
    bool clipToBounds() const noexcept { return clipToBounds_; }

    /// @brief 解析式裁剪形状。
    /// @return 局部坐标下的裁剪形状；空形状表示没有裁剪。
    const Shape& clip() const noexcept { return clip_; }

    /// @brief 自定义命中形状。
    /// @return 局部坐标下的命中形状；空形状表示使用布局包围盒。
    const Shape& hitTestShape() const noexcept { return hitTestShape_; }

    /// @brief 本控件与子树是否参与命中测试。
    /// @return 参与命中测试时为 `true`。
    bool hitTestVisible() const noexcept { return hitTestVisible_; }

    /// @brief 本控件自己声明的指针形状。
    /// @return 设置过的形状；未设置时是 `CursorShape::Default`（不表态）。
    CursorShape cursor() const noexcept { return cursor_; }

    /// @brief 指针停在本控件上时实际生效的形状。
    ///
    /// 从本控件向上找第一个表态的祖先，都没有就是箭头。
    /// @return 生效的形状，不会是 `CursorShape::Default`。
    CursorShape effectiveCursor() const noexcept;

    /// @brief 外边距。
    /// @return 控件四周保留的空间，单位 DIP。
    Thickness margin() const noexcept { return margin_; }

    /// @brief 内边距。
    /// @return 边界与内容之间的空间，单位 DIP。
    Thickness padding() const noexcept { return padding_; }

    /// @brief 水平对齐方式。
    /// @return 父控件分配宽度内的对齐方式。
    HorizontalAlignment horizontalAlignment() const noexcept { return horizontalAlignment_; }

    /// @brief 垂直对齐方式。
    /// @return 父控件分配高度内的对齐方式。
    VerticalAlignment verticalAlignment() const noexcept { return verticalAlignment_; }

    /// @brief 最小宽度。
    /// @return 最小宽度，单位 DIP；未设置时为 0。
    float minWidth() const noexcept { return minWidth_; }

    /// @brief 最大宽度。
    /// @return 最大宽度，单位 DIP；0 表示不受限。
    float maxWidth() const noexcept { return maxWidth_; }

    /// @brief 最小高度。
    /// @return 最小高度，单位 DIP；未设置时为 0。
    float minHeight() const noexcept { return minHeight_; }

    /// @brief 最大高度。
    /// @return 最大高度，单位 DIP；0 表示不受限。
    float maxHeight() const noexcept { return maxHeight_; }

    /// @brief 兄弟之间的稳定标识。
    /// @return 标识；未设置时为空。
    std::string_view key() const noexcept { return key_; }

    /// @brief 用户数据。
    /// @return 用户数据的常量引用；未设置时为空 `std::any`。
    const std::any& tag() const noexcept { return tag_; }

    /// @brief 父控件内的绘制顺序。
    /// @return 顺序值，数值越大越晚绘制。
    int zIndex() const noexcept { return zIndex_; }

    /// @brief 工具提示文字。
    /// @return 提示文字；未设置时为空。
    const std::string& tooltip() const noexcept { return tooltip_; }

    /// @brief 点击时打开的浮层内容。
    /// @return 浮层内容；未设置时为空引用。
    const Ref<Widget>& flyout() const noexcept { return flyout_; }

    /// @brief 右键时打开的浮层内容。
    /// @return 浮层内容；未设置时为空引用。
    const Ref<Widget>& contextMenu() const noexcept { return contextMenu_; }

    /// @brief 上一次测量得到的期望尺寸，包含内边距，不含外边距。
    /// @return 期望尺寸，单位 DIP。
    Size desiredSize() const noexcept { return desiredSize_; }

    /// @brief 排列得到的矩形，位于父控件坐标中。
    /// @return 布局矩形，单位 DIP。
    Rect layoutBounds() const noexcept { return layoutBounds_; }

    /// @brief 与本控件自身坐标对齐的布局矩形。
    /// @return 原点在 (0, 0)、尺寸与布局矩形相同的矩形。
    Rect localBounds() const noexcept {
        return Rect{0.0f, 0.0f, layoutBounds_.width, layoutBounds_.height};
    }

    /// @brief 所在窗口的 DPI 缩放。
    /// @return 缩放系数；未挂载时为 1.0。
    float dpiScale() const noexcept { return dpiScale_; }

    /// @brief 测量通道的版本号，由对应的失效递增。
    /// @return 版本号，布局过程与缓存值比较以判断是否需要重算。
    std::uint64_t measureVersion() const noexcept { return measureVersion_; }

    /// @brief 排列通道的版本号，由对应的失效递增。
    /// @return 版本号，布局过程与缓存值比较以判断是否需要重排。
    std::uint64_t arrangeVersion() const noexcept { return arrangeVersion_; }

    /// @brief 绘制通道的版本号，由对应的失效递增。
    /// @return 版本号，绘制过程与缓存值比较以判断是否需要重绘。
    std::uint64_t paintVersion() const noexcept { return paintVersion_; }

    /// @brief 合成通道的版本号。
    /// @return 由不透明度、变换与裁剪变化递增的版本号。
    std::uint64_t visualVersion() const noexcept { return visualVersion_; }

    /// @brief 属性通道的版本号。
    /// @return 由每次失效递增的局部版本号，不标识回调或命令。
    std::uint64_t propertyVersion() const noexcept { return propertyVersion_; }

    /// @brief 测量是否待重算。
    /// @return 待重算时为 `true`。
    bool isMeasureDirty() const noexcept { return measureDirty_; }

    /// @brief 排列是否待重算。
    /// @return 待重算时为 `true`。
    bool isArrangeDirty() const noexcept { return arrangeDirty_; }

    /// @brief 绘制是否待重算。
    /// @return 待重算时为 `true`。
    bool isPaintDirty() const noexcept { return paintDirty_; }

    /// @brief 本控件自身的 `measure()` 已运行次数。
    /// @return 次数；输入不变时布局缓存使其保持不变。
    std::uint64_t measureCount() const noexcept { return measureCount_; }

    /// @brief 缓存 `desiredSize()` 时使用的约束。
    /// @return 父级提供的可用尺寸，尚未扣除本控件的外边距，单位 DIP。
    Size measuredAvailableSize() const noexcept { return measuredAvailableSize_; }

    /// @brief 本控件为自身录制的绘制内容，不含子控件（设计 05 §6.2）。
    ///
    /// 首次绘制之前为空；只有显示列表键变化时才重新录制，因此不透明度、
    /// 变换与裁剪的修改会复用已有录制。
    /// @return 自身显示列表的常量引用。
    const DisplayList& ownDisplayList() const noexcept { return ownDisplayList_; }

    /// @brief 树中的父控件。
    /// @return 父控件指针；根控件为空，不持有所有权。
    Widget* parent() const noexcept;

    /// @brief 子控件列表。
    /// @return 子控件引用的视图，按声明顺序排列。
    std::span<const Ref<Widget>> children() const noexcept { return children_; }

    /// @brief 所在的顶层窗口。
    ///
    /// 浮层要找一个归属窗口、控件要问"我在哪个窗口里"时用它：沿父链走到根，根是窗口
    /// 就返回它。还没有挂进窗口（例如刚构造、或被卸下）时返回空。
    /// @return 窗口指针；不在窗口里时为空，不持有所有权。
    Window* rootWindow();
    /// @brief 所在的顶层窗口（只读重载）。
    /// @return 窗口指针；不在窗口里时为空，不持有所有权。
    const Window* rootWindow() const;

    /// @brief 本控件的边界换算到根控件坐标。
    ///
    /// 累加父链上的布局偏移，不应用渲染变换，也不转换为屏幕坐标。
    /// @return 边界矩形，根控件坐标系，单位 DIP。
    Rect boundsInRoot() const;

    /// @brief 自绘效果在四周预留的空白。
    ///
    /// 阴影、光晕这类效果必须画在容器外面，而窗口只有"内容要多大"这一条尺寸通道，因此
    /// 这份空白会被算进 `measure()`。它同时也要说清楚：**可见本体比整个控件小一圈**。
    /// 浮层用这条信息把窗口落点从可见位置反推回来，不然提示条会整整偏出留白那么多。
    /// @return 四边的留白，单位 DIP；没有自绘效果时全为 0。
    virtual Thickness visualInset() const { return Thickness{}; }

    /// @brief 对本控件的子树做命中测试。
    ///
    /// 子控件按从后到前的顺序测试，最后测试本控件自身。
    /// @param localPoint 查询点，位于本控件坐标中。
    /// @param[in] options 命中测试开关，默认对应普通指针查询。
    /// @return 命中的控件与局部坐标；未命中时 `target` 为空。
    HitTestResult hitTest(Point localPoint, const HitTestOptions& options = {}) const;

    // 输入：控件通过重写对应处理器来选择是否接收事件；路由器（M3-S3.5）
    // 遍历树并在调用处理器前完成坐标转换。
    /// @brief 捕获指针。
    ///
    /// 捕获期间，指针移动与释放都会送到本控件，即使指针已离开；在未显示的
    /// 窗口中调用不做任何事。
    void capturePointer();
    /// @brief 释放本控件持有的指针捕获。
    void releasePointer();
    /// @brief 本控件是否持有所在窗口的指针捕获。
    /// @return 持有捕获时为 `true`。
    bool hasPointerCapture() const;

    // 失效：每个通道各有版本号，属性变化只安排真正需要的工作。
    /// @brief 使测量失效，并使祖先重新测量。
    void invalidateMeasure();
    /// @brief 使排列失效。
    void invalidateArrange();
    /// @brief 使绘制失效。
    void invalidatePaint();
    /// @brief 使合成属性失效。
    void invalidateVisual();

    /// @brief 把本控件快照为声明式元素（设计 05 §2.2）。
    /// @return 描述当前控件状态的元素。
    operator Element() const;

    /// @brief 供 `Element` 与协调器使用的类型标签。
    /// @return 本控件类型独有的标签。
    virtual TypeId typeId() const noexcept;

    /// @brief 元素的挂载工厂：由调度器造一个同类型的空控件。
    ///
    /// 带 `type` 是必需的：虚拟函数会被子类继承，而子类不一定能自己造出来（需要构造参数、
    /// 或者只是测试替身），继承来的工厂造的就是**基类**。快照时比对 `type` 与元素自己的
    /// 类型，不一致就不用这个工厂，退回注册表——否则会静默挂上错误类型的控件。
    struct InstanceFactory {
        /// @brief 创建控件；空表示没有工厂。
        Ref<Widget> (*create)(Dispatcher& dispatcher) = nullptr;
        /// @brief 该工厂造出来的类型。
        TypeId type;
    };

    /// @brief 本类的挂载工厂。
    ///
    /// 元素在快照时把它带上，协调器因此**不必查全局注册表**：只有被写进代码的控件类型才
    /// 会被链接进来，没被命名的控件连同它的视觉实现一起可以被链接器裁掉（`/OPT:REF` 与
    /// LTO 只删不可达的东西，一张"所有控件"的注册表会让它们全部可达）。
    ///
    /// 能由 `Dispatcher&` 构造的控件在类体里写一行 `JEWEL_INSTANCE_FACTORY(自己)` 即可；
    /// 需要构造参数的控件留空，改用 `WidgetFactoryRegistry` 手工注册。
    /// @return 工厂；本类不能由调度器构造时为空。
    virtual InstanceFactory instanceFactory() const noexcept { return InstanceFactory{}; }

protected:
    /// @brief 为声明式构建提供的分离构造。
    ///
    /// 没有调度器，setter 只记录取值，元素快照报告版本 0，协调器因此总会应用
    /// 载荷；由协调器创建的控件改走工厂的附加构造。
    Widget() noexcept = default;

    /// @brief 计算 `availableSize` 下的内容尺寸。
    ///
    /// `measureWidget` 已去掉本控件的外边距，但内边距仍在约束内，因此容器用
    /// `contentConstraint()` 扣除内边距，框架再把内边距加回返回值。默认实现
    /// 不询问子控件，返回空尺寸。
    /// @param availableSize 可用尺寸，单位 DIP。
    /// @return 内容尺寸，单位 DIP。
    virtual Size measure(Size availableSize);
    /// @brief 在 `finalRect` 内摆放子控件。
    ///
    /// `finalRect` 是本控件在父控件坐标中的边界，子控件则摆放在本控件坐标中，
    /// 即 `contentSlot()` 内。默认实现不做任何事；容器重写它并对每个子控件
    /// 调用 `detail::arrangeWidget`。
    /// @param finalRect 本控件在父控件坐标中的边界，单位 DIP。
    virtual void arrange(Rect finalRect);
    /// @brief 输出本控件自身的绘制内容。
    ///
    /// 子控件由遍历随后绘制，因此会覆盖父控件。
    /// @param[in,out] context 接收绘制指令的上下文。
    virtual void paint(PaintContext& context);

    /// @brief 是否在子控件之后绘制前景层。
    ///
    /// 返回 `true` 时框架在录制 `paint()` 的同时调用 `paintOverChildren()`。
    /// 附加的装饰独立于此开关，在控件自身的前景之后绘制。
    /// @return 需要绘制前景层时为 `true`。
    virtual bool paintsOverChildren() const { return false; }

    /// @brief 在子控件之后输出前景绘制内容。
    ///
    /// 只有 `paintsOverChildren()` 返回 `true` 时才会被调用。坐标与 `paint()` 相同，
    /// 都是控件本地坐标，并处在控件自身的裁剪与图层之内；可以超出本地边界。
    /// @param[in,out] context 接收绘制指令的上下文。
    virtual void paintOverChildren(PaintContext& context) { (void)context; }

    /// @brief 安装元素携带的命令（设计 05 §7.5）。
    ///
    /// 能对命令作出反应的控件重写它；默认实现忽略命令。
    /// @param[in] command 元素携带的命令。
    virtual void applyCommand(const Command& command) { (void)command; }

    /// @brief 是否由自身绘制外观。
    ///
    /// 返回 `false` 表示其他对象负责绘制，本控件的 `paint()` 不得运行；带模板
    /// 实例的控件通过模板树绘制。
    /// @return 由自身绘制时为 `true`。
    virtual bool paintsOwnVisual() const { return true; }

    /// @brief 命中测试使用的形状。
    ///
    /// 默认返回 `hitTestShape()`。控件可以换成随布局与主题变化的表面形状（圆角药丸、
    /// 卡片轮廓），命中范围因此与画面一致，圆角以外不会吃掉指针事件。
    /// @return 用于命中的形状；为空表示沿用矩形边界。
    virtual Shape hitGeometry() const { return hitTestShape_; }

    /// @brief 所属窗口的动画调度器。
    ///
    /// 默认沿父链向上问，由根控件（`Window`）给出答案；控件因此不需要自己持有时钟，
    /// 也不需要知道窗口类型。没挂进窗口时为空，控件据此把动画直接落到终点。
    /// @return 调度器指针；不在窗口里时为空。
    virtual anim::AnimationScheduler* animationScheduler();

    /// @brief 报告文本光标的矩形，供输入法安放候选窗。
    ///
    /// 与 `animationScheduler()` 同样的路子：默认把矩形换算到父控件坐标再继续上移，
    /// 由根控件（`Window`）交给平台。只累加平移——旋转与缩放的容器不参与候选窗
    /// 定位，文本控件通常也不在这样的容器里。传空矩形表示没有光标（失焦）。
    /// @param[in] rect 本控件坐标系中的光标矩形，单位 DIP；空表示没有光标。
    virtual void reportImeCaret(Rect rect);

    /// @brief 在边界与裁剪之外追加的命中几何。
    ///
    /// 默认接受 `hitGeometry()` 内的任意点；形状为空时接受局部边界内的点。
    /// @param localPoint 查询点，位于本控件坐标中。
    /// @param[in] options 命中测试开关。
    /// @param[in,out] result 命中时写入目标与局部坐标。
    /// @return 命中时为 `true`。
    virtual bool
    hitTestCore(Point localPoint, const HitTestOptions& options, HitTestResult& result) const;

    // 路由输入处理器：默认实现不做任何事；`args.target` 是本控件，
    // `args.phase` 表示路由所处的阶段。置位 `args.handled` 可终止路由。
    /// @brief 处理指针事件。
    /// @param[in,out] args 指针事件参数。
    virtual void onPointerEvent(PointerEventArgs& args);
    /// @brief 处理键盘事件。
    /// @param[in,out] args 键盘事件参数。
    virtual void onKeyEvent(KeyEventArgs& args);
    /// @brief 处理键盘或输入法产生的文本，只投递给持有焦点的控件。
    /// @param[in,out] args 文本输入事件参数。
    virtual void onTextInput(TextInputEventArgs& args);
    /// @brief 处理焦点进入或离开本控件。
    /// @param[in,out] args 焦点事件参数；`args.focused` 表示进入还是离开。
    virtual void onFocusChanged(FocusEventArgs& args);

    /// @brief 所在视口的可见窗口变了（偏移或视口尺寸）。
    ///
    /// 由滚动正文容器在偏移或视口尺寸真的变化时调用。"可见窗口"是内容自己的概念：
    /// 虚拟化容器在这里请求重建（可见窗口决定它实例化哪些条目），普通内容不必响应——
    /// 滚动只挪内容的位置，尺寸不变。容器只在挂在可滚动视口里时收到这个通知。
    virtual void onViewportChanged();

    /// @brief 替换子控件列表。
    ///
    /// 父控件持有自己的子控件；接入和移除时同步子树的加载状态，重排不重复挂载。
    /// @param children 新的子控件列表。
    void setChildren(std::vector<Ref<Widget>> children);

    /// @brief 替换子控件但不触发失效（布局期实例化用）。
    ///
    /// 同样维护父子链和加载状态，但不调用 `invalidateMeasure()`：调用方正在测量，这时把祖先弄脏
    /// 会让布局引擎多跑一趟甚至原地打转。
    /// @param children 新的子控件列表。
    void setChildrenQuiet(std::vector<Ref<Widget>> children);

    /// @brief 可用尺寸扣除内边距后的内容约束。
    ///
    /// 容器统一用它代替手工扣减内边距。
    /// @param availableSize 可用尺寸，单位 DIP。
    /// @return `measure()` 用来计算内容尺寸的约束，单位 DIP。
    Size contentConstraint(Size availableSize) const noexcept {
        return padding_.shrink(availableSize);
    }

    /// @brief 本控件坐标中扣除内边距后的内容区域。
    /// @return `arrange()` 摆放子控件的矩形，单位 DIP。
    Rect contentSlot() const noexcept { return padding_.deflate(localBounds()); }

    /// @brief 让整棵子树加入或离开已挂载的树。
    ///
    /// 由框架调用，控件自身不应调用它。
    /// @param value `true` 表示已挂载。
    void setLoaded(bool value);
    /// @brief 记录宿主窗口的 DPI 缩放。
    ///
    /// 由框架在布局之前设置。
    /// @param value 缩放系数。
    void setDpiScale(float value);
    /// @brief 在一次成功的过程后清除测量脏标记。
    void clearMeasureDirty();
    /// @brief 在一次成功的过程后清除排列脏标记。
    void clearArrangeDirty();
    /// @brief 在一次成功的过程后清除绘制脏标记。
    void clearPaintDirty();

    /// @brief 声明控件类的类型标签。
    ///
    /// `typeIdOf<MyControl>()` 返回 `MyControl` 独有的标签。
    ///
    /// 唯一性来自静态变量的地址，与取值无关：函数模板中的函数局部静态在每个
    /// 实例化中各有一个对象，因此 `typeIdOf<A>()` 与 `typeIdOf<B>()` 指向
    /// 不同对象。`Self` 在函数体中刻意未使用，它只用于强制产生不同的实例化；
    /// 去掉模板参数，或让两个类传入同一类型（例如共享基类），会让所有标签
    /// 相等。实例化具有模糊链接，因此同一二进制内的所有翻译单元看到同一
    /// 地址；跨 DLL 边界则不成立。
    /// @tparam Self 声明标签的控件类。
    /// @return 该控件类独有的类型标签。
    template <class Self>
    static TypeId typeIdOf() noexcept {
        static const char tag = 0;
        return TypeId(&tag);
    }

    /// @brief 供协调器使用的属性快照。
    ///
    /// 如今只有行为经由此处传递：数据属性是属性键（设计 05 §3.4），而回调没有
    /// 可比较的相等性。
    /// @return 类型擦除的载荷；没有需要传递的内容时为空。
    virtual std::shared_ptr<const detail::ElementPayload> snapshotPayload() const;
    /// @brief 把本控件的属性表追加到构建器产生的元素上（设计 05 §3.4）。
    ///
    /// 每次构建只用一个向量调用一次，因此属性很多的控件不必为每个属性复制
    /// 一次元素。
    /// @param[in,out] properties 待追加的属性表。
    virtual void collectProperties(std::vector<PropertyEntry>& properties) const;
    /// @brief 把声明式快照应用到本控件。
    ///
    /// 协调器按载荷身份应用行为，不以属性版本判断回调是否相同。
    /// @param[in] payload 待应用的载荷。
    virtual void applyElement(const detail::ElementPayload& payload);

private:
    friend Size detail::measureWidget(Widget& widget, Size availableSize);
    friend void detail::arrangeWidget(Widget& widget, Rect slot);
    friend void detail::paintWidget(Widget& widget, PaintContext& context);
    friend std::size_t detail::paintCommandEstimate(Widget& widget);
    friend class detail::WidgetAccess;
    friend class detail::PropertyPipe;
    template <class T>
    friend void detail::bindPropertyThrough(Widget&, const PropertyDescriptor<T>&, const Binding<T>&);
    friend void detail::invalidateMeasureAndPaint(Widget& widget);
    friend class detail::InputAccess;
    friend class detail::HitTestAccess;

    enum class LayoutChange { None, Measure, Arrange };
    // 只更新本节点，批量切换主题时不逐个后代回溯祖先。
    void markMeasureDirty();
    void propagateInvalidation(LayoutChange layout);
    template <class T>
    friend class AttachedProperty;
    const void* attachedValue(const PropertyDescriptorBase& key) const noexcept;
    bool storeAttached(const PropertyDescriptorBase& key, std::shared_ptr<const void> value);
    void invalidateAttached(const PropertyDescriptorBase& key);
    // 把 `paint()` 录制到 `ownDisplayList_`，并写入缓存键。
    void recordOwnDisplayList(bool ownOverlay);
    // 仅在显示列表的输入变化时重新录制。
    void ensureOwnDisplayList();
    // 使本控件及继承本主题的后代失效，独立主题是传播边界。
    void invalidateThemeTree();

    // 注册一个类型擦除的观察者；订阅销毁时随之移除。
    Subscription addPropertyObserver(const PropertyDescriptorBase& key,
                                     std::function<void(const Widget&)> observer);

    std::vector<Ref<Widget>> children_;
    // 非拥有回指针；控件被移除或父控件销毁时清空，
    // 因此寿命长于树的控件会看到空指针。
    Widget* parent_ = nullptr;

    std::string key_;
    std::any tag_;
    // 显式附加值，顺序也是装饰的绘制顺序。
    std::vector<PropertyEntry> attached_;
    std::shared_ptr<detail::ElementData> snapshot(std::vector<PropertyEntry>& properties) const;
    // 构建器上声明的子元素；已挂载的控件改用 `children_`。
    std::vector<Element> declaredChildren_;

    // 继承主题的节点无需构造自己的令牌和调色板。
    std::optional<Theme> theme_;

    struct BindingRevision;
    struct BindingLink {
        std::weak_ptr<std::vector<Subscription>> subscriptions;
        std::shared_ptr<BindingRevision> revision;
    };
    struct BindingSlot {
        const PropertyDescriptorBase* key = nullptr;
        std::shared_ptr<std::vector<Subscription>> subscriptions;
        std::shared_ptr<BindingRevision> revision;
    };
    template <class T>
    void installBinding(const PropertyDescriptor<T>& key, const Binding<T>& binding, bool declared);
    BindingLink beginBinding(const PropertyDescriptorBase& key, const void* declaration,
                             std::vector<Subscription> subscriptions = {});
    static bool finishBindingRead(const BindingLink& link);
    static bool acceptsBinding(const BindingLink& link);
    static std::uint64_t bindingVersion(const BindingLink& link);
    std::vector<BindingSlot> bindings_;

    // 每个属性键的观察者；只在确有观察者时创建。
    std::shared_ptr<detail::PropertyObserverList> observers_;

    Thickness margin_;
    Thickness padding_;
    HorizontalAlignment horizontalAlignment_ = HorizontalAlignment::Stretch;
    VerticalAlignment verticalAlignment_ = VerticalAlignment::Stretch;
    float minWidth_ = 0.0f;
    float maxWidth_ = 0.0f; // 0 表示不受限
    float minHeight_ = 0.0f;
    float maxHeight_ = 0.0f;

    Transform2D transform_;
    TransformOrigin transformOrigin_;
    Shape clip_;
    Shape hitTestShape_;
    float opacity_ = 1.0f;
    float blurRadius_ = 0.0f;
    Visibility visibility_ = Visibility::Visible;
    bool clipToBounds_ = false;
    bool hitTestVisible_ = true;
    CursorShape cursor_ = CursorShape::Default;
    int zIndex_ = 0;
    /// @brief 工具提示文字；空表示没有提示。
    std::string tooltip_;
    // 附在控件上的浮层内容：点击打开的与右键打开的。它们是控件，不是元素——菜单带着
    // 回调与状态，塞不进元素快照。
    Ref<Widget> flyout_;
    PopupPlacement flyoutPlacement_ = PopupPlacement::Below;
    Ref<Widget> contextMenu_;

    Size desiredSize_;
    Rect layoutBounds_;
    float dpiScale_ = 1.0f;
    bool loaded_ = false;
    bool ownsChildTree_ = false;
    bool restoreDeclaredBindings_ = false;
    // 弱引用只识别仍存活的不可变载荷，不持有回调及其捕获对象。
    std::weak_ptr<const detail::ElementPayload> appliedPayload_;
    // 协调器最后应用的元素属性声明：重建时只写入真正变了的声明，控件自己
    // 因用户交互产生的取值（例如输入框里的文本）因此不会被清掉。
    std::shared_ptr<const detail::PropertyTable> declaredProperties_;
    // 同表再次协调时仍需写入的条目；全 1 表示尚未记录或走通用路径。
    std::uint64_t propertyReplayMask_ = UINT64_MAX;
    // 本控件所在窗口的路由器；只有根控件持有，
    // 子控件通过 `parent()` 取得。
    InputRouter* inputRouter_ = nullptr;

    // 本控件自身的绘制缓存。
    DisplayList ownDisplayList_;
    // 子控件之后绘制的前景层缓存（见 `paintsOverChildren()`）。
    DisplayList overlayDisplayList_;
    // 上一次检查显示列表缓存时的输入。空显示列表也记住键，纯容器尺寸变化时
    // 不必反复构造绘制上下文。
    DisplayListKey displayListKey_;
    bool hasOwnDisplayList_ = false;
    bool recordedOwnOverlay_ = false;
    // 树上发生过变化：窗口取走后才会产出新的一帧。只有根控件用得到。
    bool frameRequested_ = false;

    // 测量缓存：缓存 desiredSize_ 时使用的输入。
    Size measuredAvailableSize_;
    std::uint64_t measuredVersion_ = 0;
    float measuredDpiScale_ = 0.0f;
    std::uint64_t measureCount_ = 0;

    std::uint64_t measureVersion_ = 0;
    std::uint64_t arrangeVersion_ = 0;
    std::uint64_t paintVersion_ = 0;
    std::uint64_t visualVersion_ = 0;
    std::uint64_t propertyVersion_ = 0;
    /// @brief 本子树"画出来的东西已经变了"的计数
    ///
    /// 布局、绘制或合成失效时让本节点与所有祖先前进；场景缓存据此判断整棵子树能否
    /// 沿用上一帧的条目，而不必逐节点比较。
    std::uint64_t subtreeStamp_ = 0;
    /// @brief 本子树"内容与相对布局已经变了"的计数
    ///
    /// 与 `subtreeStamp_` 不同：只有槽位原点移动时本控件自身的计数不前进，因此场景缓存
    /// 可以把整段条目按平移量整体复用；父控件仍会前进，于是会重新拼接移动后的子片段。
    std::uint64_t contentStamp_ = 0;
    /// @brief 进程内唯一的控件标识
    ///
    /// 场景缓存按指针记录片段，控件销毁后地址可能被新控件复用；缓存条目因此同时
    /// 比对标识。
    std::uint64_t uniqueId_ = 0;
    bool measureDirty_ = true;
    bool arrangeDirty_ = true;
    bool paintDirty_ = true;

    // 属性键背后的原始写入函数，即旧的 setter 函数体。声明在此处是因为静态
    // 成员初始化器只能引用已经声明过的成员。
    void writeVisible(bool value);
    void writeOpacity(float value);
    void writeBlur(float value);
    void writeVisibility(Visibility value);
    void writeTransform(Transform2D value);
    void writeTransformOrigin(TransformOrigin value);
    void writeClipToBounds(bool value);
    void writeClip(Shape value);
    void writeHitTestShape(Shape value);
    void writeHitTestVisible(bool value);
    void writeCursor(CursorShape value);
    void writeMargin(Thickness value);
    void writePadding(Thickness value);
    void writeHorizontalAlignment(HorizontalAlignment value);
    void writeVerticalAlignment(VerticalAlignment value);
    void writeMinWidth(float value);
    void writeMaxWidth(float value);
    void writeMinHeight(float value);
    void writeMaxHeight(float value);
    void writeZIndex(int value);
    void writeTooltip(std::string value);
    /// @brief 工具提示文字的属性读端。
    ///
    /// 属性键要求读端按值返回，公开的 `tooltip()` 则给调用方一个引用、省一次拷贝。
    /// @return 提示文字的副本。
    std::string tooltipValue() const { return tooltip_; }

public:
    // 属性标识（设计 05 §3.4）：控件的每个视觉属性都在这里，链式 setter、
    // `Element` 值与绑定写入同一个槽位。
    /// @brief `Widget.Visibility` 属性键。
    ///
    /// 只有涉及 `Collapsed` 时才使测量失效；`Visible` 与 `Hidden` 之间只改变合成。
    /// @param Visibility 键名中的属性名，用于属性表与绑定查找。
    /// @param Measure 写入后触发的失效通道。
    /// @return 属性键对象本身。
    static inline const PropertyDescriptor<Visibility> VisibilityProperty =
        detail::makeProperty<Visibility, Widget, &Widget::writeVisibility, &Widget::visibility>(
            "Widget.Visibility", Invalidation::Measure);
    /// @brief `Widget.Opacity` 属性键。
    ///
    /// 不透明度只影响合成，因此写入后只使视觉失效。
    /// @param Opacity 键名中的属性名，用于属性表与绑定查找。
    /// @param Visual 写入后触发的失效通道。
    /// @return 属性键对象本身。
    static inline const PropertyDescriptor<float> OpacityProperty =
        detail::makeProperty<float, Widget, &Widget::writeOpacity, &Widget::opacity>(
            "Widget.Opacity", Invalidation::Visual);
    /// @brief `Widget.Blur` 属性键。
    ///
    /// 本体模糊只影响合成，因此写入后只使视觉失效。
    /// @param Blur 键名中的属性名，用于属性表与绑定查找。
    /// @param Visual 写入后触发的失效通道。
    /// @return 属性键对象本身。
    static inline const PropertyDescriptor<float> BlurProperty =
        detail::makeProperty<float, Widget, &Widget::writeBlur, &Widget::blur>(
            "Widget.Blur", Invalidation::Visual);
    /// @brief `Widget.Transform` 属性键。
    ///
    /// 渲染变换不改变布局，因此写入后只使视觉失效。
    /// @param Transform 键名中的属性名，用于属性表与绑定查找。
    /// @param Visual 写入后触发的失效通道。
    /// @return 属性键对象本身。
    static inline const PropertyDescriptor<Transform2D> TransformProperty =
        detail::makeProperty<Transform2D, Widget, &Widget::writeTransform, &Widget::transform>(
            "Widget.Transform", Invalidation::Visual);
    /// @brief `Widget.TransformOrigin` 属性键。
    ///
    /// 变换原点只影响合成，因此写入后只使视觉失效。
    /// @param TransformOrigin 键名中的属性名，用于属性表与绑定查找。
    /// @param Visual 写入后触发的失效通道。
    /// @return 属性键对象本身。
    static inline const PropertyDescriptor<TransformOrigin> TransformOriginProperty =
        detail::makeProperty<TransformOrigin,
                             Widget,
                             &Widget::writeTransformOrigin,
                             &Widget::transformOrigin>("Widget.TransformOrigin",
                                                       Invalidation::Visual);
    /// @brief `Widget.ClipToBounds` 属性键。
    ///
    /// 边界裁剪只影响合成，因此写入后只使视觉失效。
    /// @param ClipToBounds 键名中的属性名，用于属性表与绑定查找。
    /// @param Visual 写入后触发的失效通道。
    /// @return 属性键对象本身。
    static inline const PropertyDescriptor<bool> ClipToBoundsProperty =
        detail::makeProperty<bool, Widget, &Widget::writeClipToBounds, &Widget::clipToBounds>(
            "Widget.ClipToBounds", Invalidation::Visual);
    /// @brief `Widget.HitTestVisible` 属性键。
    ///
    /// 命中可见性不影响布局与绘制，因此该键不标记失效通道。
    /// @param HitTestVisible 键名中的属性名，用于属性表与绑定查找。
    /// @param None 不标记任何失效通道。
    /// @return 属性键对象本身。
    static inline const PropertyDescriptor<bool> HitTestVisibleProperty =
        detail::makeProperty<bool, Widget, &Widget::writeHitTestVisible, &Widget::hitTestVisible>(
            "Widget.HitTestVisible", Invalidation::None);
    /// @brief `Widget.Cursor` 属性键。
    ///
    /// 指针形状既不进布局也不进绘制，因此该键不标记失效通道。
    /// @param Cursor 键名中的属性名，用于属性表与绑定查找。
    /// @param None 不标记任何失效通道。
    /// @return 属性键对象本身。
    static inline const PropertyDescriptor<CursorShape> CursorProperty =
        detail::makeProperty<CursorShape, Widget, &Widget::writeCursor, &Widget::cursor>(
            "Widget.Cursor", Invalidation::None);
    /// @brief `Widget.Margin` 属性键。
    ///
    /// 外边距参与布局，因此写入后使测量失效。
    /// @param Margin 键名中的属性名，用于属性表与绑定查找。
    /// @param Measure 写入后触发的失效通道。
    /// @return 属性键对象本身。
    static inline const PropertyDescriptor<Thickness> MarginProperty =
        detail::makeProperty<Thickness, Widget, &Widget::writeMargin, &Widget::margin>(
            "Widget.Margin", Invalidation::Measure);
    /// @brief `Widget.Padding` 属性键。
    ///
    /// 内边距参与布局，因此写入后使测量失效。
    /// @param Padding 键名中的属性名，用于属性表与绑定查找。
    /// @param Measure 写入后触发的失效通道。
    /// @return 属性键对象本身。
    static inline const PropertyDescriptor<Thickness> PaddingProperty =
        detail::makeProperty<Thickness, Widget, &Widget::writePadding, &Widget::padding>(
            "Widget.Padding", Invalidation::Measure);
    /// @brief `Widget.HorizontalAlignment` 属性键。
    ///
    /// 对齐方式参与布局，因此写入后使测量失效。
    /// @param HorizontalAlignment 键名中的属性名，用于属性表与绑定查找。
    /// @param Measure 写入后触发的失效通道。
    /// @return 属性键对象本身。
    static inline const PropertyDescriptor<HorizontalAlignment> HorizontalAlignmentProperty =
        detail::makeProperty<HorizontalAlignment,
                             Widget,
                             &Widget::writeHorizontalAlignment,
                             &Widget::horizontalAlignment>("Widget.HorizontalAlignment",
                                                           Invalidation::Measure);
    /// @brief `Widget.VerticalAlignment` 属性键。
    ///
    /// 对齐方式参与布局，因此写入后使测量失效。
    /// @param VerticalAlignment 键名中的属性名，用于属性表与绑定查找。
    /// @param Measure 写入后触发的失效通道。
    /// @return 属性键对象本身。
    static inline const PropertyDescriptor<VerticalAlignment> VerticalAlignmentProperty =
        detail::makeProperty<VerticalAlignment,
                             Widget,
                             &Widget::writeVerticalAlignment,
                             &Widget::verticalAlignment>("Widget.VerticalAlignment",
                                                         Invalidation::Measure);
    /// @brief `Widget.MinWidth` 属性键。
    ///
    /// 尺寸约束参与布局，因此写入后使测量失效。
    /// @param MinWidth 键名中的属性名，用于属性表与绑定查找。
    /// @param Measure 写入后触发的失效通道。
    /// @return 属性键对象本身。
    static inline const PropertyDescriptor<float> MinWidthProperty =
        detail::makeProperty<float, Widget, &Widget::writeMinWidth, &Widget::minWidth>(
            "Widget.MinWidth", Invalidation::Measure);
    /// @brief `Widget.MaxWidth` 属性键。
    ///
    /// 尺寸约束参与布局，因此写入后使测量失效。
    /// @param MaxWidth 键名中的属性名，用于属性表与绑定查找。
    /// @param Measure 写入后触发的失效通道。
    /// @return 属性键对象本身。
    static inline const PropertyDescriptor<float> MaxWidthProperty =
        detail::makeProperty<float, Widget, &Widget::writeMaxWidth, &Widget::maxWidth>(
            "Widget.MaxWidth", Invalidation::Measure);
    /// @brief `Widget.MinHeight` 属性键。
    ///
    /// 尺寸约束参与布局，因此写入后使测量失效。
    /// @param MinHeight 键名中的属性名，用于属性表与绑定查找。
    /// @param Measure 写入后触发的失效通道。
    /// @return 属性键对象本身。
    static inline const PropertyDescriptor<float> MinHeightProperty =
        detail::makeProperty<float, Widget, &Widget::writeMinHeight, &Widget::minHeight>(
            "Widget.MinHeight", Invalidation::Measure);
    /// @brief `Widget.MaxHeight` 属性键。
    ///
    /// 尺寸约束参与布局，因此写入后使测量失效。
    /// @param MaxHeight 键名中的属性名，用于属性表与绑定查找。
    /// @param Measure 写入后触发的失效通道。
    /// @return 属性键对象本身。
    static inline const PropertyDescriptor<float> MaxHeightProperty =
        detail::makeProperty<float, Widget, &Widget::writeMaxHeight, &Widget::maxHeight>(
            "Widget.MaxHeight", Invalidation::Measure);
    /// @brief `Widget.ZIndex` 属性键。
    ///
    /// 绘制顺序只影响合成，因此写入后只使视觉失效。
    /// @param ZIndex 键名中的属性名，用于属性表与绑定查找。
    /// @param Visual 写入后触发的失效通道。
    /// @return 属性键对象本身。
    static inline const PropertyDescriptor<int> ZIndexProperty =
        detail::makeProperty<int, Widget, &Widget::writeZIndex, &Widget::zIndex>(
            "Widget.ZIndex", Invalidation::Visual);

    /// @brief `Widget.Tooltip` 属性键。
    ///
    /// 提示文字既不参与布局也不参与绘制（它在自己的浮层窗口里画），因此写入后不触发
    /// 任何失效——下一次悬停就会看到新文字。
    /// @param Tooltip 键名中的属性名，用于属性表与绑定查找。
    /// @param None 写入后不触发失效。
    /// @return 属性键对象本身。
    static inline const PropertyDescriptor<std::string> TooltipProperty =
        detail::makeProperty<std::string, Widget, &Widget::writeTooltip, &Widget::tooltipValue>(
            "Widget.Tooltip", Invalidation::None);

    /// @brief `Widget.Clip` 属性键。
    ///
    /// 形状没有相等比较，因此该键只在几何被清空或设置时报告变化。
    static const PropertyDescriptor<Shape> ClipProperty;
    /// @brief `Widget.HitTestShape` 属性键。
    ///
    /// 与 `ClipProperty` 相同，形状没有相等比较，只在几何被清空或设置时报告变化。
    static const PropertyDescriptor<Shape> HitTestShapeProperty;

private:
    static bool applyClip(Widget& widget, const Shape& value);
    static Shape readClip(const Widget& widget);
    static bool applyHitTestShape(Widget& widget, const Shape& value);
    static Shape readHitTestShape(const Widget& widget);
};

/// @brief 命中测试的结果，未命中任何控件时 `target` 为空。
struct HitTestResult {
    Ref<Widget> target;  ///< 命中的控件；未命中时为空。
    Point localPoint;    ///< 命中点在目标控件局部坐标中的位置。
    bool inside = false; ///< 点落在目标形状之外、但仍在子树范围内时为 `false`。
    /// @brief 命中的部位
    ///
    /// 默认实现区分填充区与边界带（`HitPart::Fill`/`HitPart::Stroke`）；报告
    /// `Border`/`Text`/`Image` 的控件在自己的 `hitTestCore()` 里填写。
    HitPart part = HitPart::None;

    /// @brief 是否命中了控件。
    /// @return 命中时 `target` 非空并返回 `true`。
    explicit operator bool() const noexcept { return target != nullptr; }
};

/// @brief 元素绑定与属性键之间的内部装配入口。
namespace detail {

/// @brief 推进显示列表版本，复用测量失效的脏位和祖先传播。
/// @param[in,out] widget 要重新测量并录制的控件。
inline void invalidateMeasureAndPaint(Widget& widget) {
    ++widget.paintVersion_;
    widget.invalidateMeasure();
}

/// @brief 为直接存储的普通字段构造属性键。
/// @tparam T 字段类型。
/// @tparam Self 声明字段的控件。
/// @tparam Field 字段指针；需要规范化或联动更新时改用自定义写入函数。
/// @tparam Channel 属性变化的失效通道。
/// @param[in] name 诊断用属性名。
/// @return 使用同一写入路径的普通属性键。
template <class T, class Self, T Self::*Field, Invalidation Channel>
constexpr PropertyDescriptor<T> fieldProperty(std::string_view name) {
    const auto apply = +[](Widget& widget, const T& value) {
        T& field = dynamic_cast<Self&>(widget).*Field;
        if constexpr (requires { static_cast<bool>(field == value); }) {
            if (field == value) {
                return false;
            }
        }
        field = value;
        if constexpr (Channel == Invalidation::Measure) {
            invalidateMeasureAndPaint(widget);
        } else if constexpr (Channel == Invalidation::Paint) {
            widget.invalidatePaint();
        } else if constexpr (Channel == Invalidation::Visual) {
            widget.invalidateVisual();
        }
        return true;
    };
    const auto read = +[](const Widget& widget) { return dynamic_cast<const Self&>(widget).*Field; };
    return {name, apply, read, &bindPropertyThrough<T>, Channel};
}

/// @brief 为影响尺寸和绘制的已有字段构造属性键。
/// @tparam T 值类型。
/// @tparam Self 宿主控件。
/// @tparam Field 存储成员。
/// @param[in] name 诊断名称。
/// @return 测量属性键。
template <class T, class Self, T Self::*Field>
constexpr PropertyDescriptor<T> makeMeasuredProperty(std::string_view name) {
    return fieldProperty<T, Self, Field, Invalidation::Measure>(name);
}

/// @brief 在原有载荷之后恢复控件声明的事件，包括空处理器。
/// @param[in] base 基类载荷。
/// @param[in] restore 事件恢复函数。
/// @return 可被管道覆盖的回调快照。
JEWEL_API std::shared_ptr<const ElementPayload>
eventSnapshot(std::shared_ptr<const ElementPayload> base, std::function<void(Widget&)> restore);

/// @brief 用同一份成员指针列表保存和恢复事件。
/// @tparam Self 宿主控件。
/// @tparam Fields 回调成员指针。
/// @param[in] self 快照来源。
/// @param[in] base 基类载荷。
/// @return 包含处理器副本的事件快照。
template <auto... Fields, class Self>
auto snapshotEvents(const Self& self, std::shared_ptr<const ElementPayload> base) {
    return eventSnapshot(std::move(base),
        [... values = (self.*Fields)](Widget& widget) {
            auto& target = dynamic_cast<Self&>(widget);
            ((target.*Fields = values), ...);
        });
}

/// @brief 把 `binding` 应用到 `widget` 上的 `key`（设计 05 §3.4）。
///
/// 先通过键的写入路径推送当前值，使第一帧就处于已绑定状态，然后订阅后续
/// 更新。通知可能来自任意线程，而控件属性是 UI 线程状态，因此其他线程会经
/// 控件的调度器转发。处理器持有弱引用：订阅由控件持有，强引用会形成环。
///
/// 可写绑定（`TwoWay` 与 `OneWayToSource`）同时监听控件：控件填写的值会回传
/// 到源。`Property<T>` 只在真实变化时通知，因此源到控件再到源的循环一轮即
/// 收敛。
/// @tparam T 属性类型。
/// @param[in,out] widget 接收绑定的控件。
/// @param[in] key 绑定的目标属性键。
/// @param[in] binding 值来源。
/// @return 无返回值；订阅保存在控件上。
template <class T>
void bindPropertyThrough(Widget& widget, const PropertyDescriptor<T>& key, const Binding<T>& binding) {
    widget.installBinding(key, binding, true);
}

} // namespace detail

/// @brief 安装实例或声明绑定，已移除的订阅组不能继续投递更新。
template <class T>
void Widget::installBinding(const PropertyDescriptor<T>& key, const Binding<T>& binding, bool declared) {
    if (!isAttached()) {
        throw LogicError("Widget binding requires a dispatcher; use a property pipe on a builder");
    }
    const auto link = beginBinding(key, declared ? &binding : nullptr);
    const auto initial = binding.value();
    if (link.subscriptions.expired()) {
        return;
    }
    setProperty(key, initial);
    if (!finishBindingRead(link)) {
        return;
    }
    const PropertyDescriptor<T>* keyPointer = &key;
    const WeakRef<Widget> weak = weakSelf();
    // 数据源可以在 subscribe 内同步换绑；不能跨这次调用强持有旧订阅组。
    auto forward = binding.subscribe([weak, keyPointer, link](const T& value) {
        if (link.subscriptions.expired()) {
            return;
        }
        if (Ref<Widget> target = weak.lock()) {
            if (target->checkAccess()) {
                if (acceptsBinding(link)) {
                    target->setProperty(*keyPointer, value);
                }
                return;
            }
            const auto version = bindingVersion(link);
            target->dispatcher().post([weak, keyPointer, value, link, version] {
                if (!acceptsBinding(link) || bindingVersion(link) != version) {
                    return;
                }
                if (Ref<Widget> later = weak.lock()) {
                    later->setProperty(*keyPointer, value);
                }
            });
        }
    });
    const bool writable = binding.canWrite();
    auto subscriptions = link.subscriptions.lock();
    if (!subscriptions) {
        return;
    }
    subscriptions->reserve(writable ? 2 : 1);
    subscriptions->push_back(std::move(forward));
    if (writable) {
        subscriptions->push_back(observeProperty(key, [binding, link](const T& value) {
            if (acceptsBinding(link)) {
                binding.write(value);
            }
        }));
    }
}

/// @brief 以键本身为身份、按需存储在目标控件上的属性。
///
/// 与普通属性共用声明、绑定和观察入口。键须具有静态存储期，未设置时读取默认值。
/// @tparam T 可复制的属性值类型。
template <class T>
class AttachedProperty : public PropertyDescriptor<T> {
public:
    /// @brief 创建可用于任意控件的附加属性键。
    /// @param[in] name 含提供者前缀的属性名。
    /// @param[in] fallback 未设置时的默认值。
    /// @param[in] invalidation 取值变化时需要失效的通道。
    AttachedProperty(std::string_view name, T fallback, Invalidation invalidation)
        : PropertyDescriptor<T>(name, nullptr, nullptr, &detail::bindPropertyThrough<T>, invalidation),
          fallback_(std::move(fallback)) {}

    /// @brief 读取当前值，未设置时返回默认值。
    /// @param[in] widget 值所在的控件。
    /// @return 当前值或默认值。
    T read(const Widget& widget) const override {
        const auto* value = static_cast<const T*>(widget.attachedValue(*this));
        return value ? *value : fallback_;
    }

    /// @brief 首次显式写入即使等于默认值也保留存在性。
    /// @param[in,out] widget 目标控件。
    /// @param[in] value 新值。
    /// @return 存在性或取值变化时为真。
    bool write(Widget& widget, const T& value) const override {
        if (this->equals(widget.attachedValue(*this), &value)) {
            return false;
        }
        return widget.storeAttached(*this, std::make_shared<const T>(value));
    }

private:
    T fallback_;
};

/// @brief 装饰键的内部绘制入口。
namespace detail {

/// @brief 供显示列表录制时识别附加值中的前景装饰。
class Decoration {
public:
    /// @brief 用键对应的显式值录制装饰。
    /// @param[in,out] context 锚点的前景绘制上下文。
    /// @param[in] widget 锚点控件。
    /// @param[in] value 由当前键写入的取值。
    virtual void paintDecoration(PaintContext& context, const Widget& widget,
                                 const void* value) const = 0;

protected:
    ~Decoration() = default;
};

} // namespace detail

/// @brief 按首次附加顺序绘制的前景装饰键，显式设置才绘制，不参与布局和命中。
/// @tparam T 装饰配置类型。
template <class T>
class DecorationProperty final : public AttachedProperty<T>, public detail::Decoration {
public:
    /// @brief 在控件本地坐标中录制前景的无状态函数。
    using Painter = void(PaintContext&, const Widget&, const T&);

    /// @brief 创建具有静态存储期的装饰键。
    /// @param[in] name 含提供者前缀的键名。
    /// @param[in] fallback 未附加时的读取默认值。
    /// @param[in] painter 接收绘制上下文、锚点和配置的函数。
    DecorationProperty(std::string_view name, T fallback, Painter& painter)
        : AttachedProperty<T>(name, std::move(fallback), Invalidation::Paint), painter_(painter) {}

private:
    void paintDecoration(PaintContext& context, const Widget& widget,
                         const void* value) const override {
        painter_(context, widget, *static_cast<const T*>(value));
    }

    Painter& painter_;
};

} // namespace jewel

/// @brief 声明"本控件可以由调度器重新构造"。
///
/// 元素快照时把它带上，协调器据此挂载同类型的空控件；这样既不需要一张"所有内建控件"的
/// 注册表（那会让每个控件都变成链接期可达，裁不掉），也不必让应用手工注册。
/// 只适用于能由 `Dispatcher&` 构造的控件，写在类体里：
/// @code
/// class Widgets::Badge : public Control {
///     JEWEL_INSTANCE_FACTORY(Badge)
/// };
/// @endcode
/// 名字限定过的类型（例如 `jewel::CheckBox`）也能直接用，宏会把实参原样拼进 `new`。
/// @param Self 类名，必须是 `jewel::Widget` 的派生类。
#define JEWEL_INSTANCE_FACTORY(Self)                                                           \
    ::jewel::Widget::InstanceFactory instanceFactory() const noexcept override {               \
        return ::jewel::Widget::InstanceFactory{                                               \
            +[](::jewel::Dispatcher& dispatcher) -> ::jewel::Ref<::jewel::Widget> {             \
                return ::jewel::Ref<::jewel::Widget>(new Self(dispatcher));                    \
            },                                                                                 \
            typeIdOf<Self>()};                                                                 \
    }

/// @brief 在 public 区声明控件身份、工厂和完整与稀疏声明共用的有序属性表。
/// @param Self 控件类名，需支持默认构造和 Dispatcher& 构造。
/// @param Base 直接基类。
/// @param ... 本类新增的属性描述符，按协调写入顺序排列，不重复列出继承属性。
#define JEWEL_CONTROL(Self, Base, ...)                                                        \
    using JewelSparseOwner = Self;                                                            \
    using JewelControlBase = Base;                                                            \
    static constexpr const char* jewelControlName = #Self;                                    \
    static ::jewel::TypeId typeTag() noexcept { return typeIdOf<Self>(); }                     \
    ::jewel::TypeId typeId() const noexcept override { return typeTag(); }                     \
    JEWEL_INSTANCE_FACTORY(Self)                                                              \
protected:                                                                                   \
    friend class ::jewel::detail::PropertyPipe;                                               \
    void collectDeclaredValues(::std::vector<::jewel::PropertyEntry>& entries) const {         \
        JewelControlBase::collectDeclaredValues(entries);                                     \
        ::jewel::detail::snapshotProperties(*this, entries __VA_OPT__(,) __VA_ARGS__);         \
    }                                                                                        \
    void collectProperties(::std::vector<::jewel::PropertyEntry>& entries) const override {    \
        JewelControlBase::collectProperties(entries);                                         \
        ::jewel::detail::snapshotProperties(*this, entries __VA_OPT__(,) __VA_ARGS__);         \
    }                                                                                        \
public:

/// @brief 定义普通属性的成员存储、默认值、描述符与失效策略。
/// @param Type 可复制的值类型。
/// @param Name 不带 Property 后缀的属性名。
/// @param Default 成员初值。
/// @param Channel 失效通道。
#define JEWEL_PROPERTY(Type, Name, Default, Channel)                                          \
private:                                                                                     \
    Type jewel##Name = Default;                                                              \
    static inline const ::std::string jewel##Name##Key =                                     \
        ::std::string(jewelControlName) + "." #Name;                                          \
public:                                                                                      \
    static inline const ::jewel::PropertyDescriptor<Type> Name##Property =                    \
        ::jewel::detail::fieldProperty<Type, JewelSparseOwner, &JewelSparseOwner::jewel##Name, \
            ::jewel::Invalidation::Channel>(jewel##Name##Key);

/// @brief 声明事件处理器与控件侧触发入口；在 JEWEL_EVENTS 中列出对应成员。
/// @param Name 不含 On 前缀的事件名。
/// @param ... 事件参数类型。
#define JEWEL_EVENT(Name, ...)                                                               \
private:                                                                                     \
    ::std::function<void(__VA_ARGS__)> jewel##Name;                                          \
protected:                                                                                   \
    template <class... Args>                                                                 \
    void raise##Name(Args&&... args) {                                                       \
        if (auto handler = jewel##Name) { handler(::std::forward<Args>(args)...); }            \
    }                                                                                        \
public:                                                                                      \
    JewelSparseOwner& on##Name(::std::function<void(__VA_ARGS__)> handler) {                 \
        jewel##Name = ::std::move(handler);                                                  \
        return *this;                                                                        \
    }

/// @brief 为本类所有事件生成快照，移除管道回调时恢复构建器原值。
/// @param ... 当前类型的事件成员指针。
#define JEWEL_EVENTS(...)                                                                    \
protected:                                                                                   \
    ::std::shared_ptr<const ::jewel::detail::ElementPayload> snapshotPayload() const override { \
        return ::jewel::detail::snapshotEvents<__VA_ARGS__>(                                  \
            *this, JewelControlBase::snapshotPayload());                                      \
    }                                                                                        \
public:
