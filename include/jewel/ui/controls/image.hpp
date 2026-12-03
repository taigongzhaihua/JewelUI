#pragma once

/// @file
/// @brief 位图控件 `Image`：通过 `ImageBrush` 绘制并按边界拉伸。

// MSVC 未启用 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/graphics/image_brush.hpp>
#include <jewel/ui/control.hpp>
#include <jewel/ui/property_key.hpp>

#include <memory>

namespace jewel {

/// @brief 通过 `ImageBrush` 绘制的位图（设计 05 §7.1）。
///
/// 画刷已经拥有位图、源矩形、拉伸模式、着色与采样方式，控件只决定目标矩形，
/// 即自身的边界。没有位图的源测得空尺寸，也不绘制任何内容。
///
/// @par 生命周期
/// 由 `Ref<T>` 持有；`ImageBrush` 按值保存位图句柄，位图在所有引用消失后释放。
/// @par 线程安全
/// 仅限 UI 线程。
class JEWEL_API Image : public Control {
public:
    /// @brief 构造空图像控件，未设置位图。
    Image() noexcept = default;

    /// @brief 以画刷构造图像控件。
    /// @param source 图像画刷，按值接管。
    explicit Image(ImageBrush source);

    /// @brief 在指定调度器上构造空图像控件。
    /// @param[in] dispatcher 绑定到 UI 线程的调度器。
    explicit Image(Dispatcher& dispatcher);

    /// @brief 该类型的运行时标识。
    /// @return `Image` 的 `TypeId`。
    static TypeId typeTag() noexcept { return typeIdOf<Image>(); }

    /// @brief 实例的运行时类型标识。
    /// @return 恒为 `typeTag()`。
    TypeId typeId() const noexcept override { return typeTag(); }

    /// @brief 设置图像源。
    /// @param value 图像画刷；位图为空时控件不绘制。
    /// @return 自身引用，便于链式调用。
    Image& source(ImageBrush value);

    /// @brief 设置位图填充边界的方式。
    ///
    /// 写入画刷自身的拉伸模式，不改变控件请求的尺寸。
    /// @param value 拉伸模式。
    /// @return 自身引用，便于链式调用。
    Image& stretch(Stretch value);

    /// @brief 当前图像源。
    /// @return 图像画刷的引用；未设置时位图为空。
    const ImageBrush& source() const noexcept { return source_; }

    /// @brief 位图的自然尺寸。
    /// @return 控件请求的尺寸，单位 DIP；位图为空时为空尺寸。
    Size naturalSize() const noexcept;

private:
    // 键依赖的原始写入/读取函数对；必须先声明，因为静态成员初始化器只能引用
    // 已经声明的成员。
    void writeSource(ImageBrush value);
    void writeStretch(Stretch value);
    ImageBrush sourceValue() const { return source_; }
    Stretch stretchValue() const noexcept { return source_.stretch; }

public:
    // 属性标识（设计 05 §3.4）。
    /// @brief 属性标识：图像源。
    ///
    /// 写入该键会触发重新测量。
    /// @param Source 名称实参 `"Image.Source"` 的末段，仅参与标识比较。
    /// @param Measure 失效实参，写入后触发重新测量。
    /// @return 以 `"Image.Source"` 为名的属性标识。
    static inline const PropertyKey<ImageBrush> SourceKey =
        detail::makeProperty<ImageBrush, Image, &Image::writeSource, &Image::sourceValue>(
            "Image.Source", Invalidation::Measure);

    /// @brief 属性标识：拉伸模式。
    ///
    /// 写入该键只触发重绘，因为拉伸不改变控件请求的尺寸。
    /// @param Stretch 名称实参 `"Image.Stretch"` 的末段，仅参与标识比较。
    /// @param Paint 失效实参，写入后触发重绘。
    /// @return 以 `"Image.Stretch"` 为名的属性标识。
    static inline const PropertyKey<Stretch> StretchKey =
        detail::makeProperty<Stretch, Image, &Image::writeStretch, &Image::stretchValue>(
            "Image.Stretch", Invalidation::Paint);

protected:
    Size measure(Size availableSize) override;
    void paint(PaintContext& context) override;
    void collectProperties(std::vector<PropertyEntry>& properties) const override;

private:
    ImageBrush source_;
};

} // namespace jewel
