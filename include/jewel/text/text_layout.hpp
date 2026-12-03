#pragma once

/// @file
/// @brief 不可变文本布局 `TextLayout` 及其度量、行与命中结果。

// MSVC 在未传入 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/graphics/geometry.hpp>
#include <jewel/text/text_decoration.hpp>
#include <jewel/text/text_style.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string_view>
#include <vector>

namespace jewel {

/// @brief 文本布局内部访问入口。
namespace detail {
/// @brief 读取 `TextLayout` 私有载荷的访问器。
class TextLayoutAccess;

/// @brief `TextLayout` 的不可变共享载荷，定义在文本模块内部。
struct LayoutData;
} // namespace detail

/// @brief 已布局文本块的尺寸。
///
/// 所有值单位为 DIP；`width` 是行对齐所用的盒子：给定 `maxWidth` 时等于
/// 它，否则等于最宽的一行。
struct TextMetrics {
    float width = 0.0f;      ///< 布局宽度，单位 DIP。
    float height = 0.0f;     ///< 布局高度，单位 DIP。
    /// @brief 首个基线，从文本块顶部量起。
    float baseline = 0.0f;
    /// @brief 相邻基线之间的统一距离。
    float lineHeight = 0.0f;
    /// @brief 行顶到基线的距离；满足 `ascent + descent <= lineHeight`。
    float ascent = 0.0f;
    /// @brief 基线到行底的距离。
    float descent = 0.0f;
};

/// @brief 已布局的一行。
///
/// 字节偏移为半开区间，不包含换行符。
struct TextLine {
    std::size_t beginByte = 0; ///< 行首字节偏移。
    std::size_t endByte = 0;   ///< 行尾字节偏移，不含。
    /// @brief 布局空间中的行框；高度即行高。
    Rect bounds;
    /// @brief 从文本块顶部量起的基线位置。
    float baseline = 0.0f;
    /// @brief 行前进宽度，不含软换行处悬挂的行尾空格。
    float width = 0.0f;
};

/// @brief 点映射到插入符位置的结果。
///
/// `byteOffset` 始终是字形簇的起点，插入符不会落到连字或组合序列内部。
struct TextHitResult {
    std::size_t byteOffset = 0; ///< 最近的字形簇起始字节偏移。
    /// @brief 点位于簇的后半段时为 `true`，插入符应放在该簇之后。
    bool trailing = false;
    /// @brief 点位于文本块垂直范围之外时为 `false`。
    bool inside = false;
};

/// @brief 布局空间中的一条装饰线。
///
/// `decoration` 是 `TextStyle::decorations` 的下标，画刷与虚线样式由该
/// 条目提供。
struct TextDecorationRect {
    Rect bounds; ///< 装饰线占据的矩形。
    TextDecorationLine line = TextDecorationLine::Underline; ///< 装饰线位置。
    std::size_t decoration = 0; ///< `TextStyle::decorations` 中的下标。

    /// @brief 比较两条装饰线矩形。
    /// @param[in] other 待比较的矩形。
    /// @return 位置与下标完全相等时为 `true`。
    friend bool operator==(const TextDecorationRect&, const TextDecorationRect&) = default;
};

/// @brief 对字符串整形、断行与定位后的不可变结果。
///
/// 布局是按值共享载荷的句柄：复制开销低，布局工作线程读取时 UI 线程仍可
/// 继续使用。`create()` 会查询布局缓存，因此用相同文本、样式、宽度与 DPI
/// 布局两次会返回同一份缓存几何。
///
/// 布局只携带几何。绘制阶段把字形 run 转成渲染项（在 S3.4 提供
/// `PaintContext::drawText` 之前），`decorationRects()` 给出绘制方需要用
/// 装饰线自身画刷绘制的线条。
///
/// @par 线程安全
/// 不可变，可跨线程共享。
/// @par 生命周期
/// 复制共享底层载荷；最后一个句柄销毁时释放。
class JEWEL_API TextLayout {
public:
    /// @brief 构造空布局。
    TextLayout() noexcept = default;

    /// @brief 布局一段 UTF-8 文本。
    /// @param[in] utf8 待布局文本。
    /// @param[in] style 排版样式。
    /// @param[in] maxWidth 换行宽度，单位 DIP；0 或负值表示不限制宽度，
    /// 此时溢出行的对齐与两端对齐被禁用。
    /// @param[in] dpiScale DIP 到设备像素的缩放，用于度量。
    /// @return 布局结果；失败时为空布局。
    static TextLayout create(std::string_view utf8,
                             const TextStyle& style,
                             float maxWidth = 0.0f,
                             float dpiScale = 1.0f);

    /// @brief 判断布局是否为空。
    /// @return 文本为空、字体无效或整形失败时为 `true`。
    bool empty() const noexcept { return data_ == nullptr; }

    /// @brief 布局所用的文本。
    /// @return 文本视图，生命周期与布局一致。
    std::string_view text() const noexcept;

    /// @brief 影响布局的样式。
    ///
    /// 仅绘制成员不同的样式会共享布局，因此这里的
    /// `TextStyle::foreground` 属于创建缓存载荷的调用；绘制应使用
    /// `foreground()`。
    /// @return 样式引用，生命周期与布局一致。
    const TextStyle& style() const noexcept;

    /// @brief 创建此布局的调用所带的前景画刷。
    ///
    /// 前景不影响几何，所以按值保存以保持载荷共享；空画刷表示继承主题
    /// 前景。
    /// @return 前景画刷引用。
    const Brush& foreground() const noexcept;

    /// @brief 创建布局时使用的 DPI 缩放。
    /// @return DIP 到设备像素的缩放。
    float dpiScale() const noexcept;

    /// @brief 创建布局时使用的换行宽度。
    /// @return 换行宽度，单位 DIP；0 表示不限。
    float maxWidth() const noexcept;

    /// @brief 文本块度量。
    /// @return 宽、高、基线、行高与 ascent/descent。
    TextMetrics metrics() const noexcept;

    /// @brief 文本块宽度。
    /// @return 宽度，单位 DIP；含义见 `TextMetrics::width`。
    float width() const noexcept;

    /// @brief 文本块高度。
    /// @return 高度，单位 DIP。
    float height() const noexcept;

    /// @brief 行数。
    /// @return 已布局的行数。
    std::size_t lineCount() const noexcept;

    /// @brief 已布局的行。
    /// @return 行视图，生命周期与布局一致。
    std::span<const TextLine> lines() const noexcept;

    /// @brief 把布局空间中的点映射到最近的插入符位置。
    /// @param[in] localPoint 布局空间中的点。
    /// @return 最近的字节偏移、前后半段与是否在垂直范围内。
    TextHitResult hitTest(Point localPoint) const;

    /// @brief 计算插入符矩形。
    /// @param[in] byteOffset 字形簇起始字节偏移；越界时截断到文本范围。
    /// @param[in] trailing 为 `true` 时把插入符放在从 `byteOffset` 开始的
    /// 簇之后。
    /// @return 布局空间中的插入符矩形。
    Rect caretRect(std::size_t byteOffset, bool trailing = false) const;

    /// @brief 计算选区矩形。
    /// @param[in] startByte 选区起始字节偏移。
    /// @param[in] endByte 选区结束字节偏移。
    /// @return 选区触及的每一行一个矩形，从上到下；空区间或反向区间返回空。
    std::vector<Rect> selectionRect(std::size_t startByte, std::size_t endByte) const;

    /// @brief 装饰线矩形。
    /// @return 按行顺序、再按 `TextStyle::decorations` 顺序排列的装饰线。
    std::span<const TextDecorationRect> decorationRects() const noexcept;

    /// @brief 载荷身份。
    ///
    /// 调用方无需深度比较即可判断两个布局是否相同；空布局返回 0。
    /// @return 哈希值。
    std::size_t hash() const noexcept;

private:
    friend class detail::TextLayoutAccess;

    // 不可变共享载荷；定义位于文本模块内部。
    std::shared_ptr<const detail::LayoutData> data_;

    Brush foreground_;
};

} // namespace jewel
