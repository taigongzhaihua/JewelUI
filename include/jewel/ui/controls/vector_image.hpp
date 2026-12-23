#pragma once

/// @file
/// @brief 矢量图控件 `VectorImage`：把 `SvgDocument` 画进控件的内容槽。
///
/// 与 `Image` 的分工：`Image` 画位图，`VectorImage` 画解析后的矢量文档。两者都只是
/// 「内容 + 拉伸」的宿主，把布局与命中交给 `Control`；区别在于矢量内容在任意缩放下
/// 都保持清晰，并且能按主题换色（`palette` 的 `currentColor`）。

// MSVC 未启用 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/graphics/image_brush.hpp>
#include <jewel/graphics/svg_document.hpp>
#include <jewel/ui/control.hpp>
#include <jewel/ui/property_descriptor.hpp>

#include <vector>

namespace jewel {

/// @brief 绘制 SVG 文档的控件（设计 02 §4.3）。
///
/// 文档解析结果不可变，控件只保存句柄；`palette` 与 `tint` 变化只重算颜色与画刷，
/// 几何不重新解析。
///
/// @par 生命周期
/// 由 `Ref<T>` 持有；文档可跨控件共享。
/// @par 线程安全
/// 仅限 UI 线程。
class JEWEL_API VectorImage : public Control {
public:
    /// @brief 构造空控件：没有任何内容。
    VectorImage() noexcept = default;

    /// @brief 用矢量文档构造控件。
    /// @param document 已解析的文档；空文档表示不绘制。
    explicit VectorImage(SvgDocument document);

    /// @brief 绑定调度器构造控件。
    /// @param[in] dispatcher 绑定到 UI 线程的调度器。
    explicit VectorImage(Dispatcher& dispatcher);

    /// @brief 静态类型的运行时标识。
    /// @return `VectorImage` 的 `TypeId`。
    static TypeId typeTag() noexcept { return typeIdOf<VectorImage>(); }

    /// @brief 实例的运行时类型标识。
    /// @return 恒为 `typeTag()`。
    TypeId typeId() const noexcept override { return typeTag(); }
    JEWEL_INSTANCE_FACTORY(VectorImage)

    /// @brief 设置矢量文档。
    ///
    /// 新文档的自然尺寸不同时重新测量，否则只重绘。
    /// @param value 已解析的文档。
    /// @return 自身引用，便于链式调用。
    VectorImage& document(SvgDocument value);

    /// @brief 当前矢量文档。
    /// @return 文档句柄；未设置时为空文档。
    const SvgDocument& document() const noexcept { return document_; }

    /// @brief 设置调色板：`currentColor` 用它解析。
    /// @param value 调色板。
    /// @return 自身引用，便于链式调用。
    VectorImage& palette(SvgPalette value);

    /// @brief 当前调色板。
    /// @return 调色板；默认 `currentColor` 为黑色。
    const SvgPalette& palette() const noexcept { return palette_; }

    /// @brief 设置乘色：每个颜色通道与 `value` 相乘。
    ///
    /// 白色（默认）不改变颜色；纯色画刷与渐变停靠点都会被乘色。
    /// @param value 乘色，各通道取值 0..1。
    /// @return 自身引用，便于链式调用。
    VectorImage& tint(Color value);

    /// @brief 当前乘色。
    /// @return 乘色；默认白色。
    Color tint() const noexcept { return tint_; }

    /// @brief 设置拉伸方式。
    /// @param value 拉伸方式；默认 `Stretch::Uniform`。
    /// @return 自身引用，便于链式调用。
    VectorImage& stretch(Stretch value);

    /// @brief 当前拉伸方式。
    /// @return 拉伸方式。
    Stretch stretch() const noexcept { return stretch_; }

    /// @brief 文档的自然尺寸（相当于 `viewBox` 或 `width`/`height`）。
    /// @return 自然尺寸，单位 DIP；空文档为零尺寸。
    Size naturalSize() const noexcept;

private:
    // 属性键的读写入口需要在类型定义完成之后才能取地址。
    void writeDocument(SvgDocument value);
    SvgDocument documentValue() const { return document_; }
    void writePalette(SvgPalette value);
    SvgPalette paletteValue() const { return palette_; }
    void writeTint(Color value);
    Color tintValue() const { return tint_; }
    void writeStretch(Stretch value);
    Stretch stretchValue() const { return stretch_; }

public:
    /// @brief 属性标识：矢量文档。
    static inline const PropertyDescriptor<SvgDocument> DocumentProperty =
        detail::makeProperty<SvgDocument, VectorImage, &VectorImage::writeDocument,
                             &VectorImage::documentValue>("VectorImage.Document",
                                                          Invalidation::Measure);
    /// @brief 属性标识：调色板。
    static inline const PropertyDescriptor<SvgPalette> PaletteProperty =
        detail::makeProperty<SvgPalette, VectorImage, &VectorImage::writePalette,
                             &VectorImage::paletteValue>("VectorImage.Palette",
                                                         Invalidation::Paint);
    /// @brief 属性标识：乘色。
    static inline const PropertyDescriptor<Color> TintProperty =
        detail::makeProperty<Color, VectorImage, &VectorImage::writeTint,
                             &VectorImage::tintValue>("VectorImage.Tint", Invalidation::Paint);
    /// @brief 属性标识：拉伸方式。
    static inline const PropertyDescriptor<Stretch> StretchProperty =
        detail::makeProperty<Stretch, VectorImage, &VectorImage::writeStretch,
                             &VectorImage::stretchValue>("VectorImage.Stretch",
                                                         Invalidation::Paint);

protected:
    Size measure(Size availableSize) override;
    void paint(PaintContext& context) override;
    void collectProperties(std::vector<PropertyEntry>& properties) const override;

private:
    // 文档、调色板或乘色变化后，解析出的条目要重算一次。
    void invalidateShapes() noexcept { shapesDirty_ = true; }

    SvgDocument document_;
    SvgPalette palette_;
    Color tint_{1.0f, 1.0f, 1.0f, 1.0f};
    Stretch stretch_ = Stretch::Uniform;
    std::vector<SvgShape> shapes_;
    bool shapesDirty_ = true;
};

} // namespace jewel
