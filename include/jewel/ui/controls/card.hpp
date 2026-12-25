#pragma once

/// @file
/// @brief 卡片容器 `Card`：填充、抬升与描边三种样式的内容容器。

// MSVC 未启用 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/style/control_visual.hpp>
#include <jewel/ui/content_control.hpp>
#include <jewel/ui/element.hpp>
#include <jewel/ui/input.hpp>
#include <jewel/ui/property_descriptor.hpp>

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace jewel {

/// @brief 承载任意内容的卡片容器（设计 05 §7.1）。
///
/// 默认是不可交互的纯容器：不可聚焦、不建状态组，也不处理指针与键盘——内容怎么排、点哪儿
/// 有反应都由子元素自己决定。显式打开 `interactive()`，或设置了点击动作 / 命令之后，卡片
/// 自动变为可交互：响应悬停、按下、键盘空格/回车与焦点反馈，点击会派发动作并路由激活。
/// 外观由当前设计语言包决定：`variant()` 只说"这是哪个样式名"，名字的含义（容器色、轮廓、
/// 高度层级）全归包（设计 08 §5.9）。
///
/// @par 内边距
/// 默认四边 16 DIP，走与其它内容控件相同的 `Widget::padding()`，因此可写、可绑定；
/// 内容摆在扣掉内边距的盒子里。
///
/// @par 生命周期
/// 由 `Ref<T>` 持有；内容元素随控件保存。
/// @par 线程安全
/// 仅限 UI 线程。
class JEWEL_API Card : public ContentControl {
public:
    /// @brief 主状态组：同一时刻只有一个是当前状态。
    enum class CommonState : std::uint8_t {
        Normal,      ///< 指针不在卡片上，也没有按下。
        PointerOver, ///< 指针悬停在卡片上。
        Pressed,     ///< 指针主键在卡片上按下且尚未释放。
    };

    /// @brief 焦点状态组：与主状态组并行。
    enum class FocusState : std::uint8_t {
        Unfocused, ///< 没有键盘焦点。
        Focused,   ///< 持有键盘焦点。
    };

    /// @brief 点击回调类型。
    using ClickHandler = std::function<void(const RoutedEventArgs&)>;

    /// @brief 构造无内容的卡片：默认样式、四边 16 DIP 内边距。
    Card();

    /// @brief 以内容子元素构造卡片。
    /// @param[in] content 内容子元素，挂载后自绘。
    explicit Card(Element content);

    /// @brief 在指定调度器上构造无内容的卡片。
    /// @param[in] dispatcher 绑定到 UI 线程的调度器。
    explicit Card(Dispatcher& dispatcher);

    /// @brief 该类型的运行时标识。
    /// @return `Card` 的 `TypeId`。
    static TypeId typeTag() noexcept { return typeIdOf<Card>(); }

    /// @brief 实例的运行时类型标识。
    /// @return 恒为 `typeTag()`。
    TypeId typeId() const noexcept override { return typeTag(); }
    JEWEL_INSTANCE_FACTORY(Card)

    /// @brief 设置外观样式名。
    ///
    /// 名字由当前设计语言包解释，框架不认识任何具体名字。写入同时置重绘与重测失效——
    /// 样式名可能改内边距，也可能不改，多跑一次测量的代价可以忽略。
    /// @param value 样式名；空字符串表示用设计包的默认样式。
    /// @return 自身引用，便于链式调用。
    Card& variant(std::string value);

    /// @brief 当前外观样式名。
    /// @return 样式名；未设置时为空，表示由设计包决定。
    const std::string& variant() const noexcept { return variant_; }

    /// @brief 设置点击回调。
    ///
    /// 传入非空回调会自动打开可交互状态；指针点击、空格/回车与 `performClick()` 都走
    /// 同一个入口。传空函数清除回调，但不会自动关闭已开启的可交互状态。
    /// @param handler 点击时调用的处理器。
    /// @return 自身引用，便于链式调用。
    Card& onClick(ClickHandler handler);

    /// @brief 触发一次点击，效果与完成一次按压相同。
    ///
    /// 不可用或不可交互时无效果；指针与键盘输入最终都汇聚到这里。
    virtual void performClick();

    /// @brief 设置是否可交互。
    ///
    /// 默认 `false`：卡片不聚焦、不响应指针。打开后卡片进入 Tab 链并响应悬停、按下、
    /// 空格/回车与焦点反馈；设置非空点击回调或命令时也会自动打开。
    /// @param value 可交互时为 `true`。
    /// @return 自身引用，便于链式调用。
    Card& interactive(bool value);

    /// @brief 当前是否可交互。
    /// @return 可交互时为 `true`。
    bool isInteractive() const noexcept { return interactive_; }

    /// @brief 当前主状态。
    /// @return 组内当前状态；用于诊断与模板分支。
    CommonState commonState() const { return commonState_; }

    /// @brief 当前焦点状态。
    /// @return 组内当前状态；与主状态并行成立。
    FocusState focusState() const { return focusState_; }

private:
    std::string variantValue() const { return variant_; }
    bool interactiveValue() const { return interactive_; }
    void writeVariant(std::string value);
    void writeInteractive(bool value);

public:
    /// @brief 属性标识：外观样式名。
    ///
    /// 样式名归设计包解释，因此键只比较字符串；写入一键同时置重绘与重测失效，
    /// 因为样式名可能改变内边距。
    static inline const PropertyDescriptor<std::string> VariantProperty =
        detail::makeProperty<std::string, Card, &Card::writeVariant, &Card::variantValue>(
            "Card.Variant", Invalidation::Measure);

    /// @brief 属性标识：是否可交互。
    static inline const PropertyDescriptor<bool> InteractiveProperty =
        detail::makeProperty<bool, Card, &Card::writeInteractive, &Card::interactiveValue>(
            "Card.Interactive", Invalidation::Paint);

protected:
    /// @brief 测量内容子控件，再让外观实现给出自己的期望尺寸。
    ///
    /// 内边距由框架在 `measure()` 之外统一加回，因此这里只回答内容尺寸。
    /// @param[in] availableSize 可用尺寸，单位 DIP。
    /// @return 内容期望尺寸，单位 DIP。
    Size measure(Size availableSize) override;

    /// @brief 绘制卡片容器；内容子控件由框架按绘制顺序接在后面。
    /// @param[in] context 绘制上下文。
    void paint(PaintContext& context) override;

    /// @brief 命中区域：外观实现给出的圆角表面。
    /// @return 卡片表面形状。
    Shape surfaceGeometry() const override { return visual_->surface(view()); }

    /// @brief 指针：可交互时处理悬停、按下与点击。
    /// @param[in,out] args 指针事件。
    void onPointerEvent(PointerEventArgs& args) override;

    /// @brief 键盘：可交互时空格与回车触发一次点击。
    /// @param[in,out] args 键盘事件。
    void onKeyEvent(KeyEventArgs& args) override;

    /// @brief 焦点状态转发给外观实现。
    /// @param[in,out] args 焦点事件。
    void onFocusChanged(FocusEventArgs& args) override;

    /// @brief 禁用时清掉悬停、按下与焦点反馈。
    /// @param[in] enabled 新的可用状态。
    void onEnabledChanged(bool enabled) override;

    /// @brief 把命令接到点击上，并自动打开可交互状态。
    /// @param[in] command 命令。
    void applyCommand(const Command& command) override;

    /// @brief 收集本类声明的属性（设计 05 §3.4）。
    /// @param[out] properties 追加属性的列表。
    void collectProperties(std::vector<PropertyEntry>& properties) const override;

    /// @brief 让点击回调随元素快照往返。
    /// @return 声明式载荷。
    std::shared_ptr<const detail::ElementPayload> snapshotPayload() const override;

    /// @brief 接收元素快照里的点击回调。
    /// @param[in] payload 声明式载荷。
    void applyElement(const detail::ElementPayload& payload) override;

private:
    // 交给外观实现的输入快照；每次需要时按当前状态现做。
    style::CardView view() const;
    void setCommonState(CommonState value);
    void syncVisual();
    void pressedVisual(Point position);
    void releasedVisual();

    // 外观样式名：空表示由设计包决定，框架不认识任何具体名字。
    std::string variant_;
    ClickHandler click_;
    bool interactive_ = false;
    CommonState commonState_ = CommonState::Normal;
    FocusState focusState_ = FocusState::Unfocused;
    // 外观实现（绘制、度量）由当前设计语言包提供，编译期选定；控件只转发。
    detail::VisualSlot<style::createCardVisual> visual_{visualHost()};
};

} // namespace jewel
