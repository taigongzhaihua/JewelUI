#pragma once

/// @file
/// @brief 显示列表、绘制指令与记录绘制调用的 `PaintContext`。

// MSVC 未启用 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/graphics/border_style.hpp>
#include <jewel/graphics/brush.hpp>
#include <jewel/graphics/composited_opacity.hpp>
#include <jewel/graphics/geometry.hpp>
#include <jewel/graphics/image_brush.hpp>
#include <jewel/graphics/shadow_style.hpp>
#include <jewel/graphics/shape.hpp>
#include <jewel/graphics/stroke_style.hpp>
#include <jewel/graphics/transform.hpp>
#include <jewel/text/text_layout.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>

namespace jewel {

/// @brief 显示列表与绘制记录器的内部访问通道。
namespace detail {

/// @brief `DisplayList` 的共享载荷。
struct DisplayListData;

/// @brief 绘制调用到显示列表的累积器。
struct PaintRecorder;

/// @brief `PaintContext` 的私有访问通道。
class PaintAccess;

} // namespace detail

/// @brief 绘制指令的种类。
///
/// 显示列表是扁平流：裁剪与图层标记夹住它们作用的绘制指令，
/// 因此播放只需单趟遍历并维护一个很小的状态栈。
enum class PaintCommandKind : std::uint8_t {
    Shape,     ///< 用 `brush` 绘制 `shape`；`stroked` 为真时再画 `stroke` 描边。
    Border,    ///< 按 `border` 的逐边宽度与画刷绘制 `shape` 的边框带。
    Shadow,    ///< 用 `shadow` 在 `shape` 后绘制软阴影。
    Text,      ///< 在 `origin` 处放置 `text` 的字形。
    PushClip,  ///< 开始一段裁剪，直到匹配的 `PopClip`。
    PopClip,   ///< 结束最近一次裁剪。
    PushLayer, ///< 开始一个合成组，应用 `opacity` 与 `blurRadius`。
    PopLayer,  ///< 结束最近一次合成组。
};

/// @brief 一条不可变的绘制指令，坐标基于记录它的上下文。
///
/// `transform` 是提交时的变换栈，场景构建器只需把它与播放所在的环境组合。
///
/// @par 线程安全
/// 线程安全。
struct PaintCommand {
    PaintCommandKind kind = PaintCommandKind::Shape; ///< 指令种类。
    Shape shape; ///< 形状与裁剪几何。
    /// @brief 裁剪是否只收紧剪刀矩形
    ///
    /// 为 `true` 时 `shape` 只提供包围盒，不参与几何求交（`clipToBounds` 走这条）。
    bool scissorOnly = false;
    Brush brush; ///< 绘制画刷：填充、文本着色、图像与渐变都经由它。
    StrokeStyle stroke; ///< `Shape` 指令的描边；仅 `stroked` 为真时生效。
    bool stroked = false; ///< 是否在填充之上再画描边。
    BorderStyle border; ///< `Border` 指令的逐边宽度、画刷与虚线。
    ShadowStyle shadow; ///< `Shadow` 指令的阴影样式。
    TextLayout text; ///< 要绘制的文本。
    Point origin; ///< 文本左上角的位置，单位 DIP。
    /// @brief 条目的合成不透明度
    ///
    /// `Shape`、`Border`、`Shadow` 与 `Text` 指令用它作为整个条目的合成参数；带
    /// 过渡时渲染线程每帧重新采样，因此过渡期间列表不需要重录。
    CompositedOpacity compositedOpacity;
    float opacity = 1.0f; ///< 图层打开时的不透明度；1 表示直接画进父图层。
    float blurRadius = 0.0f; ///< `PushLayer` 的组内容模糊半径，单位 DIP；0 表示不模糊。
    Transform2D transform = Transform2D::identity(); ///< 记录空间到父空间的变换。
};

/// @brief 记录 `DisplayList` 时使用的输入。
///
/// 只要控件报告相同的键，缓存的列表就可复用；只改变合成参数（不透明度、变换、裁剪）
/// 不会移动任何字段，因此这类帧无需重新记录。相等比较逐字段进行。
struct DisplayListKey {
    std::uint64_t paintVersion = 0; ///< `Widget::paintVersion()`；控件要换画法时变化。
    std::uint64_t arrangeVersion = 0; ///< `Widget::arrangeVersion()`；新槽位会改变绘制内容。
    float dpiScale = 1.0f; ///< 记录几何时每 DIP 的设备像素数。
    float width = 0.0f; ///< 列表绘制区域的宽度，单位 DIP。
    float height = 0.0f; ///< 列表绘制区域的高度，单位 DIP。

    /// @brief 键是否来自真实记录。
    /// @return 宽或高大于 0 时为 `true`；全零的键不会匹配任何控件状态。
    bool isValid() const noexcept { return width > 0.0f || height > 0.0f; }

    friend bool operator==(const DisplayListKey&, const DisplayListKey&) = default;
};

/// @brief 一个控件的不可变绘制指令序列，不含子控件。
///
/// 列表是带共享载荷的值：复制开销很小，交给场景构建器后无需加锁即可读取。
/// 损伤区域是指令绘制到的保守范围，坐标基于记录空间。
///
/// @par 生命周期
/// 载荷由 `shared_ptr` 共享，最后一个引用释放时销毁。
/// @par 线程安全
/// 线程安全。
class JEWEL_API DisplayList {
public:
    /// @brief 构造空列表。
    DisplayList() noexcept = default;

    /// @brief 列表是否没有指令。
    /// @return 没有任何指令时为 `true`。
    bool empty() const noexcept;

    /// @brief 指令数量。
    /// @return 指令条数，含裁剪与图层标记。
    std::size_t size() const noexcept;

    /// @brief 按下标访问指令。
    /// @param[in] index 指令下标，必须小于 `size()`。
    /// @return 指令的常量引用。
    const PaintCommand& operator[](std::size_t index) const;

    /// @brief 全部指令。
    /// @return 指令视图，按记录顺序排列。
    std::span<const PaintCommand> commands() const noexcept;

    /// @brief 绘制指令覆盖区域的并集。
    /// @return 损伤矩形，单位 DIP；没有绘制任何内容时为空矩形。
    Rect damage() const noexcept;

    /// @brief 记录该列表时的输入。
    /// @return 记录键。
    DisplayListKey key() const noexcept;

    /// @brief 列表中的绘制指令数（形状、文本与图像）。
    /// @return 绘制指令条数，不含裁剪与图层标记。
    std::size_t drawCount() const noexcept;

    /// @brief 达到过的最深裁剪嵌套层数。
    ///
    /// 裁剪始终配对：`finish()` 会关闭绘制过程遗留的块。
    /// @return 最大嵌套深度；没有裁剪时为 0。
    std::size_t maxClipDepth() const noexcept;

    /// @brief 达到过的最深图层嵌套层数。
    ///
    /// 图层始终配对：`finish()` 会关闭绘制过程遗留的块。
    /// @return 最大嵌套深度；没有图层时为 0。
    std::size_t maxLayerDepth() const noexcept;

private:
    friend class PaintContext;
    friend class detail::PaintAccess;

    std::shared_ptr<const detail::DisplayListData> data_;
};

/// @brief 记录控件绘制调用的目标。
///
/// 每个绘制入口都接受 `Brush`：没有签名接收裸颜色或位图，因此新增画刷种类不会
/// 改变该接口。坐标是记录控件的局部 DIP 空间；播放到父级时，框架会组合布局槽位、
/// 渲染变换与不透明度。
///
/// 记录止于控件边界：子控件记录各自的列表，由框架按绘制顺序播放。
///
/// @par 生命周期
/// 上下文持有记录器；`finish()` 交出列表后上下文为空。
/// @par 线程安全
/// 仅限 UI 线程。
class JEWEL_API PaintContext {
public:
    /// @brief 构造空上下文；不记录任何目标。
    PaintContext() noexcept;

    /// @brief 构造分离式记录器；目标尺寸仅作描述，不会播放进窗口。
    /// @param[in] targetSize 目标尺寸，单位 DIP。
    /// @param[in] dpiScale 每 DIP 的设备像素数。
    explicit PaintContext(Size targetSize, float dpiScale = 1.0f);

    /// @brief 构造记录器，并把 `key` 写入产出的列表。
    /// @param[in] targetSize 目标尺寸，单位 DIP。
    /// @param[in] dpiScale 每 DIP 的设备像素数。
    /// @param[in] key 记录键，随列表保存。
    PaintContext(Size targetSize, float dpiScale, DisplayListKey key);

    /// @brief 销毁上下文并释放未取用的记录。
    ~PaintContext();

    /// @brief 移动构造：记录器随之转移，源上下文变为空。
    /// @param[in] other 被移动的上下文。
    PaintContext(PaintContext&&) noexcept;

    /// @brief 移动赋值：记录器随之转移，源上下文变为空。
    /// @param[in] other 被移动的上下文。
    /// @return 自身引用。
    PaintContext& operator=(PaintContext&&) noexcept;

    /// @brief 禁止复制：记录器有独占状态。
    PaintContext(const PaintContext&) = delete;

    /// @brief 禁止复制赋值：记录器有独占状态。
    PaintContext& operator=(const PaintContext&) = delete;

    /// @brief 正在绘制的盒尺寸。
    /// @return 目标尺寸，单位 DIP。
    Size targetSize() const noexcept;

    /// @brief 该目标的设备像素密度。
    /// @return 每 DIP 的设备像素数。
    float dpiScale() const noexcept;

    // 绘制接口。空形状与 `Brush::none()` 填充不记录任何指令。
    /// @brief 用 `fill` 填充 `shape`。
    /// @param[in] shape 要绘制的形状。
    /// @param[in] fill 填充画刷；`Brush::none()` 时不记录。
    void drawShape(const Shape& shape, const Brush& fill);

    /// @brief 用 `fill` 填充 `shape`，再按 `stroke` 描边。
    /// @param[in] shape 要绘制的形状。
    /// @param[in] fill 填充画刷；`Brush::none()` 时不记录。
    /// @param[in] stroke 描边样式。
    void drawShape(const Shape& shape, const Brush& fill, const StrokeStyle& stroke);

    /// @brief 用 `fill` 填充 `shape`，并把条目的合成不透明度交给合成器通道。
    ///
    /// 与 `drawShape(const Shape&, const Brush&)` 的区别只有不透明度：它作为条目的
    /// 合成参数记录，带过渡时由渲染线程逐帧采样。画刷自身的不透明度仍然是画刷属性，
    /// 两者相乘。
    /// @param[in] shape 要绘制的形状。
    /// @param[in] fill 填充画刷；`Brush::none()` 时不记录。
    /// @param[in] opacity 条目的合成不透明度。
    void drawShape(const Shape& shape, const Brush& fill, const CompositedOpacity& opacity);

    /// @brief 按四条独立边绘制 `shape` 的边框带。
    ///
    /// 与 `drawShape(shape, fill, stroke)` 的区别是每条边有自己的宽度与画刷，
    /// 拐角按 CSS 边框的规则填充；`BorderStyle::radii` 为 0 的角沿用形状自身
    /// 的圆角。四边都为空时不记录。
    /// @param[in] shape 要绘制的形状。
    /// @param[in] border 逐边配置的边框样式。
    void drawBorder(const Shape& shape, const BorderStyle& border);

    /// @brief 在 `shape` 后绘制软阴影。
    ///
    /// 阴影由形状的距离场生成，不做位图模糊；调用方负责在绘制形状之前调用它。
    /// 颜色 alpha 为 0 时不记录任何指令。
    /// @param[in] shape 投下阴影的形状。
    /// @param[in] shadow 阴影颜色、边缘过渡半径与偏移。
    void drawShadow(const Shape& shape, const ShadowStyle& shadow);

    /// @brief 在 `origin` 处绘制 `layout` 的字形。
    ///
    /// 空画刷回退到布局捕获的 `TextStyle::foreground`；两者都为空时不记录。
    /// @param[in] layout 文本布局。
    /// @param[in] origin 文本左上角的位置，单位 DIP。
    /// @param[in] brush 文本着色。
    void drawText(const TextLayout& layout, Point origin, const Brush& brush);

    /// @brief 用布局自带的颜色绘制字形。
    ///
    /// 等价于 `drawText(layout, origin, layout.foreground())`。
    /// @param[in] layout 文本布局。
    /// @param[in] origin 文本左上角的位置，单位 DIP。
    void drawText(const TextLayout& layout, Point origin);

    /// @brief 裁剪此后直到匹配 `popClip()` 的所有指令。
    ///
    /// 裁剪可嵌套并求交。任意形状的裁剪会把裁剪几何与每条指令的几何求交（填充与
    /// 描边都按实际轮廓裁切），因此绘制结果与命中测试落在同一片区域。
    /// @param[in] shape 裁剪形状。
    void pushClip(const Shape& shape);

    /// @brief 只按包围盒裁剪此后直到匹配 `popClip()` 的所有指令。
    ///
    /// 与 `pushClip(const Shape&)` 的区别是只收紧剪刀矩形，不做几何求交：矩形裁剪
    /// 在着色器里由剪刀矩形完成，因此走这条重载的控件（例如 `clipToBounds`）不会
    /// 为每条指令多做一次布尔运算。
    /// @param[in] bounds 裁剪矩形，单位 DIP。
    void pushClip(const Rect& bounds);

    /// @brief 结束最近一次 `pushClip()`。
    void popClip();

    /// @brief 开始一个合成组。
    ///
    /// 不透明度与模糊作用于整组，因此组内重叠的子项不会互相透出。
    /// @param[in] opacity 组的不透明度。
    /// @param[in] blurRadius 组自身内容的模糊半径，单位 DIP。
    void pushLayer(float opacity = 1.0f, float blurRadius = 0.0f);

    /// @brief 结束最近一次 `pushLayer()`。
    void popLayer();

    /// @brief 绘制调用当前生效的变换。
    /// @return 变换矩阵。
    Transform2D transform() const noexcept;

    /// @brief 目前已推入裁剪的交集。
    /// @return 记录空间中的裁剪矩形；没有推入裁剪时为整个目标矩形。
    Rect clipBounds() const noexcept;

    /// @brief 当前裁剪嵌套深度。
    /// @return 未闭合的 `pushClip()` 数量。
    std::size_t clipDepth() const noexcept;

    /// @brief 当前图层嵌套深度。
    /// @return 未闭合的 `pushLayer()` 数量。
    std::size_t layerDepth() const noexcept;

    /// @brief 取出到目前为止记录的不可变列表，此后上下文为空。
    ///
    /// 未配对的裁剪与图层会被关闭，使列表总能干净地重放。
    /// @return 记录完成的显示列表。
    DisplayList finish();

private:
    std::shared_ptr<detail::PaintRecorder> recorder_;
    friend class detail::PaintAccess;
};

} // namespace jewel
