#pragma once

/// @file
/// @brief 自研 SVG 渲染器的解析产物：`SvgDocument`、`SvgItem`、`SvgPalette`。
///
/// 解析的结果是一串可以直接绘制的「形状 + 画刷 + 描边」，几何落在既有的 `Shape`
/// 家族上：`<path>` 走 `PathShape::parse`，`<rect>` 走 `BoxShape`，`<circle>` 与
/// `<ellipse>` 走 `EllipseShape`，`<line>`/`<polyline>`/`<polygon>` 走 `PathShape`。
/// 因此 SVG 与本框架的其他几何共享同一条渲染、命中与裁剪链路，不会被栅格化成位图。
///
/// 解析只处理几何与样式，不提前解析主题：`currentColor` 保留成颜色引用，由
/// `SvgDocument::toShapes()` 用 `SvgPalette` 解析，因此主题切换只需重新解析颜色，
/// 不必重解析几何。
///
/// 安全：禁用 DTD 与实体展开，禁止外部引用，限制嵌套深度与元素数；解析失败返回
/// `Result`，不抛异常到调用方。

// MSVC 未启用 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <jewel/core/export.hpp>
#include <jewel/core/result.hpp>
#include <jewel/graphics/brush.hpp>
#include <jewel/graphics/color.hpp>
#include <jewel/graphics/geometry.hpp>
#include <jewel/graphics/gradient_brush.hpp>
#include <jewel/graphics/shape.hpp>
#include <jewel/graphics/stroke_style.hpp>
#include <jewel/graphics/transform.hpp>

namespace jewel {

/// @brief SVG 渐变定义（`<linearGradient>` / `<radialGradient>`）。
///
/// 坐标为引用元素的坐标系；`userSpace` 为假（`objectBoundingBox`，SVG 默认）时是
/// 0..1 的归一化值，为真（`userSpaceOnUse`）时是用户坐标，绘制前用元素包围盒换算。
struct SvgGradient {
    /// @brief 渐变种类。
    enum class Kind : std::uint8_t {
        Linear, ///< 线性渐变。
        Radial  ///< 径向渐变。
    };

    Kind kind = Kind::Linear;      ///< 渐变种类。
    bool userSpace = false;        ///< 是否使用 `userSpaceOnUse` 坐标。
    Point start{0.0f, 0.0f};       ///< 线性渐变的起点。
    Point end{1.0f, 0.0f};         ///< 线性渐变的终点。
    Point center{0.5f, 0.5f};      ///< 径向渐变的圆心。
    Point origin{0.5f, 0.5f};      ///< 径向渐变的焦点。
    Size radius{0.5f, 0.5f};       ///< 径向渐变的两轴半径。
    std::vector<GradientStop> stops; ///< 色标，按偏移升序。
    GradientSpread spread = GradientSpread::Clamp; ///< 范围之外的扩展方式。
    Transform2D transform;         ///< `gradientTransform`。

    friend bool operator==(const SvgGradient&, const SvgGradient&) = default;
};

/// @brief SVG 里的颜色引用。
///
/// 与 `Brush` 的区别：画刷已经绑定具体颜色，而 SVG 允许 `currentColor` 这样的
/// 延迟引用，它随主题变化；渐变也要在知道元素包围盒之后才能换算成画刷。解析阶段
/// 保留引用，绘制前再用 `SvgPalette` 与元素几何解析。
struct SvgPaint {
    /// @brief 颜色引用的种类。
    enum class Kind : std::uint8_t {
        None,        ///< `fill="none"` 或未设置：不绘制。
        Solid,       ///< 具体颜色。
        CurrentColor, ///< 随主题变化的当前颜色。
        Gradient     ///< `url(#id)` 引用的渐变。
    };

    Kind kind = Kind::None;                    ///< 引用种类。
    Color color = Color::fromArgb(0xFF000000); ///< `Solid` 时的颜色。
    /// @brief `Gradient` 时的渐变定义
    ///
    /// 共享不可变定义：同一渐变被多个元素引用时不复制色标。
    std::shared_ptr<const SvgGradient> gradient;

    /// @brief 判断引用是否不绘制任何内容。
    /// @return `kind` 为 `None` 时为 `true`。
    bool isNone() const noexcept { return kind == Kind::None; }

    friend bool operator==(const SvgPaint&, const SvgPaint&) = default;
};

/// @brief 「当前颜色」的取值来源。
///
/// `currentColor` 在解析时保留为引用，绘制时才解析成具体颜色；换一套调色板即可让
/// 图标跟随主题换色，几何不必重新解析。
struct SvgPalette {
    Color currentColor = Color::fromArgb(0xFF000000); ///< `currentColor` 解析成的颜色。

    friend bool operator==(const SvgPalette&, const SvgPalette&) = default;
};

/// @brief 解析后的一个可绘制元素。
///
/// 元素与所有祖先的变换已经折进 `shape`，样式已按继承规则解析，`opacity` 也已乘上
/// 祖先的取值。仍然保留颜色引用，等待 `toShapes()` 用 `SvgPalette` 解析。
struct SvgItem {
    Shape shape;              ///< 元素几何，用户坐标（已应用祖先变换）。
    SvgPaint fill;            ///< 填充颜色引用。
    float fillOpacity = 1.0f; ///< `fill-opacity`，取值 0..1。
    SvgPaint stroke;          ///< 描边颜色引用。
    float strokeOpacity = 1.0f; ///< `stroke-opacity`，取值 0..1。
    /// @brief 描边样式
    ///
    /// `width` 已按元素与祖先变换的尺度换算，虚线长度同理；元素带
    /// `vector-effect="non-scaling-stroke"` 时 `scaling` 为 `NonScaling`，宽度保持
    /// 屏幕 DIP、不再随变换缩放。`brush` 字段不使用——颜色在 `stroke` 里。
    StrokeStyle strokeStyle;
    /// @brief `clip-path` 裁剪，用户坐标
    ///
    /// 与 `shape` 同一坐标系（已应用祖先变换）。嵌套裁剪已按交集合并。
    Shape clip;
    float opacity = 1.0f; ///< `opacity` 与祖先 `opacity` 的乘积，取值 0..1。
};

/// @brief 可以交给绘制入口的一个条目。
///
/// `SvgDocument::toShapes()` 的产物：颜色已被 `SvgPalette` 解析成画刷，可以直接
/// 画进 `PaintContext`，也可以交给自定义控件的 `paint()`。
struct SvgShape {
    Shape shape;                ///< 几何，用户坐标。
    Brush fill = Brush::none(); ///< 填充画刷；`Brush::none()` 表示不填充。
    StrokeStyle stroke;         ///< 描边样式；`isEmpty()` 表示不描边。
    Shape clip;                 ///< `clip-path` 裁剪，与 `shape` 同一坐标系。
    float opacity = 1.0f;       ///< 整体不透明度，取值 0..1。

    /// @brief 对几何、裁剪与随形描边应用同一个放置变换。
    ///
    /// `StrokeScaling::ScaleWithShape` 的线宽、偏移与虚线长度按变换的面积尺度缩放；
    /// `StrokeScaling::NonScaling`（`vector-effect="non-scaling-stroke"`）保持原宽。
    /// @param[in] transform 从用户坐标到目标坐标的变换。
    /// @return 变换后的可绘制条目。
    SvgShape transformed(const Transform2D& transform) const;
};

/// @brief `preserveAspectRatio` 的对齐方式。
enum class SvgAlign : std::uint8_t {
    None,   ///< 不保持宽高比：两个轴独立拉伸。
    MinMin, ///< 左对齐、上对齐。
    MidMin, ///< 水平居中、上对齐。
    MaxMin, ///< 右对齐、上对齐。
    MinMid, ///< 左对齐、垂直居中。
    MidMid, ///< 居中（SVG 默认）。
    MaxMid, ///< 右对齐、垂直居中。
    MinMax, ///< 左对齐、下对齐。
    MidMax, ///< 水平居中、下对齐。
    MaxMax  ///< 右对齐、下对齐。
};

/// @brief `preserveAspectRatio` 的完整取值。
struct SvgAspectRatio {
    SvgAlign align = SvgAlign::MidMid; ///< 对齐方式。
    /// @brief 是否采用 `slice` 语义
    ///
    /// `false`（`meet`，SVG 默认）保证内容完整落在目标内；`true`（`slice`）保证
    /// 内容铺满目标，超出部分被裁掉。
    bool slice = false;

    friend bool operator==(const SvgAspectRatio&, const SvgAspectRatio&) = default;
};

namespace detail {
/// @brief 文档背后的不可变数据。
struct SvgData;
} // namespace detail

/// @brief 解析后的 SVG 文档。
///
/// 不可变、可缓存、可跨线程共享：副本只复制一个句柄。
///
/// @par 线程安全
/// 不可变，可跨线程共享；`toShapes()` 可并发调用。
/// @par 生命周期
/// 复制共享底层数据；最后一个句柄销毁时释放。
class JEWEL_API SvgDocument {
public:
    /// @brief 构造空文档。
    SvgDocument() noexcept = default;

    /// @brief 判断文档是否没有任何可绘制元素。
    /// @return 没有元素时为 `true`。
    bool isEmpty() const noexcept { return data_ == nullptr; }

    /// @brief 用户坐标下的内容范围。
    ///
    /// 有 `viewBox` 时是它声明的范围；没有时是所有元素的几何并集，与 SVG 的默认
    /// 视口一致。
    /// @return 内容范围，用户坐标；空文档返回空矩形。
    Rect viewBox() const noexcept;

    /// @brief 文档声明的尺寸。
    ///
    /// 取 `width`/`height` 属性；缺省时与 `viewBox()` 同尺寸，因此 `placement()`
    /// 在目标尺寸相同时得到恒等变换。
    /// @return 尺寸，用户坐标；空文档返回零尺寸。
    Size size() const noexcept;

    /// @brief `preserveAspectRatio` 的取值。
    /// @return 宽高比与对齐规则；未声明时为默认值（居中 `meet`）。
    SvgAspectRatio aspectRatio() const noexcept;

    /// @brief 解析出的元素列表。
    /// @return 按文档顺序排列的元素；空文档返回空视图。
    std::span<const SvgItem> items() const noexcept;

    /// @brief 解析过程中跳过的内容与原因。
    ///
    /// 不支持的标签、非法数值、被忽略的形状都会在这里留下一条说明；它们不影响
    /// 其余内容的绘制。
    /// @return 告警文本；空文档返回空视图。
    std::span<const std::string> warnings() const noexcept;

    /// @brief 元素数量。
    /// @return 元素条数；空文档返回 0。
    std::size_t itemCount() const noexcept { return items().size(); }

    /// @brief 计算用户坐标到目标尺寸的放置变换。
    ///
    /// 按 `viewBox` 与 `preserveAspectRatio` 把内容摆进 `target`，语义与 SVG 的
    /// 视口映射一致：`meet` 保证内容完整落在目标内，`slice` 保证内容铺满目标。
    /// @param[in] target 目标尺寸，单位 DIP；宽或高非正时返回不可逆缩放。
    /// @return 用户坐标到目标坐标的变换。
    Transform2D placement(Size target) const noexcept;

    /// @brief 用显式的宽高比规则计算放置变换。
    ///
    /// 控件按自己的拉伸模式覆盖文档声明的 `preserveAspectRatio`：`Stretch::Fill`
    /// 传入 `SvgAlign::None`，`Uniform`/`UniformToFill` 传入 `meet`/`slice`。
    /// @param[in] target 目标尺寸，单位 DIP；宽或高非正时返回不可逆缩放。
    /// @param[in] ratio 宽高比规则。
    /// @return 用户坐标到目标坐标的变换。
    Transform2D placement(Size target, SvgAspectRatio ratio) const noexcept;

    /// @brief 用调色板解析颜色，得到可直接绘制的条目。
    ///
    /// `currentColor` 解析成 `palette.currentColor`，`fill-opacity` 与
    /// `stroke-opacity` 折进画刷的 alpha，`opacity` 保留在条目上交给调用方叠加。
    /// @param[in] palette 当前颜色来源。
    /// @return 可绘制条目，按文档顺序；不可见的元素不出现。
    std::vector<SvgShape> toShapes(const SvgPalette& palette = {}) const;

    /// @brief 判断两个句柄是否指向同一份解析结果。
    ///
    /// 按底层数据比较，因此同一个文档的副本相等；内容相同但分别解析的文档不等。
    /// @return 共享同一份数据时为 `true`。
    friend bool operator==(const SvgDocument&, const SvgDocument&) noexcept = default;

    /// @brief 解析 SVG 文本。
    ///
    /// 支持 `<svg>`/`<g>` 与七种形状标签、呈现属性与内联 `style`、`transform`
    /// 列表、`viewBox` 与 `preserveAspectRatio`。`<defs>`/`<clipPath>`/`<mask>`
    /// 等定义容器不参与绘制，引用它们的特性在后续里程碑实现。
    /// @param[in] data SVG 文本，UTF-8。
    /// @return 解析出的文档；格式错误时返回 `ErrorCode::ParseError`。
    static Result<SvgDocument> parse(std::string_view data);

private:
    explicit SvgDocument(std::shared_ptr<const detail::SvgData> data) noexcept
        : data_(std::move(data)) {}

    std::shared_ptr<const detail::SvgData> data_;
};

} // namespace jewel
