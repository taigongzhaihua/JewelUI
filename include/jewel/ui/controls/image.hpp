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
#include <jewel/ui/property_descriptor.hpp>

#include <memory>

namespace jewel {

/// @brief 通过 `ImageBrush` 绘制的位图（设计 05 §7.1）。
///
/// 图像始终绘制在控件外框形状内，所有拉伸与平铺模式共用这一条裁剪边界。
///
/// 图像源就是画刷，理由是"图像值"在框架里只有这一个类型：`Bitmap` 只是像素缓冲，
/// 拉伸、平铺、九宫格、采样方式与色调都需要一个落点，而 `ImageBrush` 已经全部拥有。
/// 因此控件不必再持有同名的外观属性，只决定目标矩形（自身内容盒）与形状。
///
/// 解码不在这里：文件路径要先经 `Bitmap::loadFromFile()` 变成位图，因为控件属性
/// 写入没有错误通道，异步解码属于后续里程碑。
///
/// 没有位图的源测得空尺寸，也不绘制任何内容。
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

    /// @brief 以位图构造图像控件，默认按 `Stretch::Auto` 绘制。
    ///
    /// 位图两轴都不超过边界时保持原尺寸，否则等比缩小到完整放入内容盒。常见用法
    /// 不必先拼一个画刷；需要拉伸、等比裁剪、平铺、九宫格或色调时改用画刷构造。
    /// @param source 已解码的位图。
    explicit Image(Bitmap source);

    /// @brief 在指定调度器上构造空图像控件。
    /// @param[in] dispatcher 绑定到 UI 线程的调度器。
    explicit Image(Dispatcher& dispatcher);

    /// @brief 该类型的运行时标识。
    /// @return `Image` 的 `TypeId`。
    static TypeId typeTag() noexcept { return typeIdOf<Image>(); }

    /// @brief 实例的运行时类型标识。
    /// @return 恒为 `typeTag()`。
    TypeId typeId() const noexcept override { return typeTag(); }
    JEWEL_INSTANCE_FACTORY(Image)

    /// @brief 设置图像源。
    ///
    /// 拉伸、平铺、九宫格与色调都是画刷的字段：改它们也走这条路径，只有一个真相。
    /// 只有位图本身变化才触发重新测量。
    /// @param value 图像画刷；位图为空时控件不绘制。
    /// @return 自身引用，便于链式调用。
    Image& source(ImageBrush value);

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
    ImageBrush sourceValue() const { return source_; }

public:
    // 属性标识（设计 05 §3.4）。
    /// @brief 属性标识：图像源（位图与它的画法）。
    ///
    /// 写入该键只重新测量位图真的换了尺寸的情况，其余字段变化只重绘。
    /// @param Source 名称实参 `"Image.Source"` 的末段，仅参与标识比较。
    /// @param Measure 失效实参，位图变化时触发重新测量。
    /// @return 以 `"Image.Source"` 为名的属性标识。
    static inline const PropertyDescriptor<ImageBrush> SourceProperty =
        detail::makeProperty<ImageBrush, Image, &Image::writeSource, &Image::sourceValue>(
            "Image.Source", Invalidation::Measure);

protected:
    Size measure(Size availableSize) override;
    void paint(PaintContext& context) override;
    void collectProperties(std::vector<PropertyEntry>& properties) const override;
    /// @brief 图像表面：命中范围与圆角一致。
    /// @return 表面形状。
    Shape surfaceGeometry() const override { return imageShape(); }

private:
    // 图像内容占据的圆角矩形，绘制与命中共用。
    Shape imageShape() const;
    ImageBrush source_;
};

} // namespace jewel
