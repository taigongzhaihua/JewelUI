#pragma once

/// @file
/// @brief 悬浮操作按钮 `Fab`：MD3 的 small / regular / large / extended 四种形态。

// MSVC 未启用 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/graphics/shape.hpp>
#include <jewel/style/control_visual.hpp>
#include <jewel/ui/command.hpp>
#include <jewel/ui/controls/button.hpp>
#include <jewel/ui/input.hpp>
#include <jewel/ui/property_key.hpp>
#include <jewel/ui/visual_states.hpp>

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace jewel {

/// @brief 悬浮操作按钮（设计 05 §7.1.19）。
///
/// 语义是"按钮 + 一个图标"：`Fab` 派生自 `Button`，点击判定、空格与回车、焦点与禁用、
/// 命令全部继承。图标是一个子元素——通常是一个 `VectorImage`；标签则与 `Button` 共用
/// 文本属性（`Button::TextKey`，可用 `label()` 设置）。
///
/// @code{.cpp}
/// jewel::Fab add;
/// add.content(jewel::Element(jewel::VectorImage(document)));
/// add.size(jewel::style::FabSize::Large);
/// add.label("新建");
/// @endcode
///
/// @par 尺寸与形态
/// 尺寸名归设计包解释，MD3 包认识四种形态（`style::FabSize`）：
///
/// - `Small`：40×40，圆角 12，图标 24。
/// - `Regular`（默认）：56×56，圆角 16，图标 24。
/// - `Large`：96×96，圆角 28，图标 36。
/// - `Extended`：高 56、最小宽 80，圆角 16，图标 24 + `LabelLarge` 标签；标签非空时
///   自动按扩展形态排版，因此只设置 `label()` 也会得到扩展 FAB。
///
/// @par 配色
/// `variant()` 的样式名同样归设计包解释；MD3 包认识 `"primary"`（默认）、`"secondary"`、
/// `"tertiary"` 与 `"surface"`，分别取对应容器色与内容色（surface 为
/// `SurfaceContainerHigh` + `Primary` 内容）。容器、阴影、状态层、水波纹与焦点环由
/// `FabVisual` 负责，图标子元素通过 `currentColor` 跟随内容色。
///
/// @par 生命周期
/// 由 `Ref<T>` 持有；点击回调在控件存活期间有效。
/// @par 线程安全
/// 仅限 UI 线程。
class JEWEL_API Fab : public Button {
public:
    /// @brief 构造没有图标也没有标签的普通尺寸 FAB。
    Fab() noexcept = default;

    /// @brief 用图标元素构造普通尺寸 FAB。
    /// @param icon 图标元素，挂载后按图标槽缩放并自绘。
    explicit Fab(Element icon);

    /// @brief 用图标元素与标签构造扩展 FAB。
    /// @param icon 图标元素，挂载后按图标槽缩放并自绘。
    /// @param label 标签文本，按 UTF-8 保存。
    Fab(Element icon, std::string label);

    /// @brief 用标签构造不带图标的扩展 FAB。
    /// @param label 标签文本，按 UTF-8 保存。
    explicit Fab(std::string label);

    /// @brief 在指定调度器上构造没有图标的 FAB。
    /// @param[in] dispatcher 绑定到 UI 线程的调度器。
    explicit Fab(Dispatcher& dispatcher);

    /// @brief 该类型的运行时标识。
    /// @return `Fab` 的 `TypeId`。
    static TypeId typeTag() noexcept { return typeIdOf<Fab>(); }

    /// @brief 实例的运行时类型标识。
    /// @return 恒为 `typeTag()`。
    TypeId typeId() const noexcept override { return typeTag(); }
    JEWEL_INSTANCE_FACTORY(Fab)

    /// @brief 设置尺寸与形态。
    /// @param value 尺寸名；默认 `style::FabSize::Regular`。
    /// @return 自身引用，便于链式调用。
    Fab& size(style::FabSize value);

    /// @brief 当前尺寸与形态。
    /// @return 尺寸名；标签非空时实际按扩展形态排版。
    style::FabSize size() const noexcept { return size_; }

    /// @brief 设置扩展 FAB 的标签。
    ///
    /// 标签写入 `Button::TextKey`；非空时实际形态切换为扩展（高 56）。
    /// @param value 标签文本；空字符串表示不绘制标签。
    /// @return 自身引用，便于链式调用。
    Fab& label(std::string value);

    /// @brief 当前标签文本。
    /// @return 标签文本的引用；未设置时为空。
    const std::string& label() const noexcept { return text(); }

    /// @brief 设置配色样式名。
    /// @param value 样式名；空表示 `"primary"`。
    /// @return 自身引用，便于链式调用。
    Fab& variant(std::string value);

    /// @brief 当前配色样式名。
    /// @return 样式名；未设置时为空。
    const std::string& variant() const noexcept { return Button::variant(); }

private:
    void writeSize(style::FabSize value);
    style::FabSize sizeValue() const noexcept { return size_; }

public:
    // 属性标识（设计 05 §3.4）。标签与样式名直接复用基类的 `TextKey` 与 `VariantKey`。
    /// @brief 属性标识：尺寸与形态。
    ///
    /// 写入该键会触发重新测量；`Element` 值与 `Binding` 都经由它写入。
    /// @param Size 名称实参 `"Fab.Size"` 的末段，仅参与标识比较。
    /// @param Measure 失效实参，写入后触发重新测量。
    /// @return 以 `"Fab.Size"` 为名的属性标识。
    static inline const PropertyKey<style::FabSize> SizeKey =
        detail::makeProperty<style::FabSize, Fab, &Fab::writeSize, &Fab::sizeValue>(
            "Fab.Size", Invalidation::Measure);

protected:
    Size measure(Size availableSize) override;
    void arrange(Rect finalRect) override;
    void paint(PaintContext& context) override;
    void collectProperties(std::vector<PropertyEntry>& properties) const override;
    /// @brief 命中区域：由外观实现给出的容器轮廓，轮廓以外不吃指针事件。
    /// @return 外观实现给的容器形状。
    Shape surfaceGeometry() const override { return visual_->surface(view()); }
    /// @brief 状态变化后通知外观实现。
    void visualStateChanged() override;
    /// @brief 指针按下交给外观实现。
    /// @param[in] position 按压点，控件本地坐标。
    void visualPressed(Point position) override;
    /// @brief 指针抬起交给外观实现。
    void visualReleased() override;

private:
    // 交给外观实现的输入快照；每次需要时按当前状态现做。
    style::FabView view() const;
    // 把当前内容颜色写给挂着的矢量图标（`currentColor`）。
    void applyIconColor();

    style::FabSize size_ = style::FabSize::Regular;
    // 外观实现（绘制、度量、动画）由当前设计语言包提供，编译期选定；控件只转发状态。
    std::unique_ptr<style::FabVisual> visual_ = style::createFabVisual(visualHost());
};

} // namespace jewel
