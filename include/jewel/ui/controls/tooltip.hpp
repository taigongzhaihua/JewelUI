#pragma once

/// @file
/// @brief 工具提示 `Tooltip`：一行文字，外观（容器、阴影、字色）由设计包决定。

// MSVC 未启用 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/style/control_visual.hpp>
#include <jewel/ui/control.hpp>
#include <jewel/ui/type_id.hpp>

#include <string>
#include <vector>

namespace jewel {

/// @brief 工具提示控件：一段文字，外观由设计包实现。
///
/// 它只放语义——文字、样式名与失效路径；**卡片形状、阴影、字色、内边距与阴影留白全在
/// 设计包里**（`TooltipVisual`）。提示条由内容定尺寸，而阴影必须画在容器外面，因此
/// `measure()` 交给实现回答"文字之外还要多少空间"，控件不再自己算。
///
/// 控件本身不负责弹出：悬停计时与浮层窗口由 `Window`/`Popup` 驱动（见设计 05 §12.2）。
class JEWEL_API Tooltip : public Control {
public:
    /// @brief 工具提示的类型标识。
    /// @return 该类型的稳定标识。
    static TypeId typeTag() noexcept { return typeIdOf<Tooltip>(); }

    /// @brief 实例的运行时类型标识。
    /// @return 恒为 `typeTag()`。
    TypeId typeId() const noexcept override { return typeTag(); }
    JEWEL_INSTANCE_FACTORY(Tooltip)

    /// @brief 构造空提示条。
    Tooltip();

    /// @brief 以文字构造提示条。
    /// @param[in] text 提示文字，UTF-8 编码。
    explicit Tooltip(std::string text);

    /// @brief 以显式调度器构造提示条。
    /// @param[in] dispatcher 所属调度器。
    explicit Tooltip(Dispatcher& dispatcher);

    /// @brief 设置提示文字。
    /// @param[in] value 文字，UTF-8 编码。
    /// @return 自身引用，便于链式调用。
    Tooltip& text(std::string value);

    /// @brief 当前提示文字。
    /// @return 文字的引用。
    const std::string& text() const noexcept { return text_; }

    /// @brief 提示条四周为阴影预留的空白。
    ///
    /// 阴影画在卡片外面，而窗口只能按内容测量值定尺寸，所以这份留白被算进了期望尺寸；
    /// 浮层摆放时再把它扣掉，卡片本体才会正好落在锚点下方。
    /// @return 四边留白，单位 DIP。
    Thickness visualInset() const override;

private:
    // 每个构造函数都要走一遍：外观实现已经就绪，但样式与宽度上限还没设。
    void initialize();
    std::string textValue() const { return text_; }
    void writeText(std::string value);

public:
    /// @brief 属性标识：提示文字。
    ///
    /// 文字决定尺寸，因此写入后使测量失效；它也是提示条唯一的失效来源。
    /// @param Text 名称实参 `"Tooltip.Text"` 的末段，仅参与标识比较。
    /// @param Measure 失效实参，写入后重新测量。
    /// @return 以 `"Tooltip.Text"` 为名的属性标识。
    static inline const PropertyKey<std::string> TextKey =
        detail::makeProperty<std::string, Tooltip, &Tooltip::writeText, &Tooltip::textValue>(
            "Tooltip.Text", Invalidation::Measure);

protected:
    /// @brief 让外观实现按文字给出期望尺寸（含内边距与阴影留白）。
    /// @param[in] availableSize 可用尺寸，单位 DIP。
    /// @return 期望尺寸，单位 DIP。
    Size measure(Size availableSize) override;

    /// @brief 绘制提示条：容器、阴影与文字都由外观实现负责。
    /// @param[in,out] context 绘制上下文。
    void paint(PaintContext& context) override;

    /// @brief 把文字并入属性表（诊断与快照都读它）。
    /// @param[in,out] properties 属性表，取值追加到末尾。
    void collectProperties(std::vector<PropertyEntry>& properties) const override;

private:
    // 交给外观实现的输入快照；每次需要时按当前状态现做。
    style::TooltipView view() const;

    std::string text_;
    // 外观实现由当前设计语言包提供，编译期选定；控件只转发。
    std::unique_ptr<style::TooltipVisual> visual_ = style::createTooltipVisual(visualHost());
};

} // namespace jewel
