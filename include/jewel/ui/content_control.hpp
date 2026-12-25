#pragma once

/// @file
/// @brief 只承载单个内容片段的控件 `ContentControl`。

// MSVC 未启用 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/ui/control.hpp>
#include <jewel/ui/element.hpp>
#include <jewel/ui/property_descriptor.hpp>

#include <utility>

namespace jewel {

/// @brief 只承载一个内容片段的控件。
///
/// 内容有两条设置通道，后一次调用生效：
///
/// - `content(Element)`：声明式。取值以元素形式保存，协调器把它具化成唯一子节点，
///   构建器走这条通道。
/// - `content(Ref<Widget>)`：已构建好的控件实例，供持有具体控件的宿主
///   （自定义视图、示例页面）使用，而不是元素树。
///
/// 内容挂载之前，取值只通过子节点列表影响测量尺寸，因此未挂载的内容控件表现得
/// 像空控件。
///
/// @par 生命周期
/// 内容元素随控件保存；控件通道额外持有一份 `Ref<Widget>` 强引用。
/// @par 线程安全
/// 仅限 UI 线程。
class JEWEL_API ContentControl : public Control {
public:
    /// @brief 销毁控件并释放内容引用。
    ~ContentControl() override;

    /// @brief 禁止复制：控件身份与内容所有权不可复制。
    ContentControl(const ContentControl&) = delete;

    /// @brief 禁止复制赋值：控件身份与内容所有权不可复制。
    ContentControl& operator=(const ContentControl&) = delete;

    /// @brief 以元素设置唯一内容。
    /// @param[in] value 内容元素；空元素表示没有内容。
    /// @return 自身引用，便于链式调用。
    ContentControl& content(Element value);

    /// @brief 以已构建的控件设置唯一内容，替换元素内容。
    ///
    /// 这是协调器无法创建内容时的逃生通道。
    /// @param[in] view 作为唯一子节点的控件；空引用表示没有内容。
    /// @return 自身引用，便于链式调用。
    ContentControl& content(Ref<Widget> view);

    /// @brief 设置呈现内容所用的控件模板。
    /// @param[in] value 模板；空模板使用设计语言的默认模板。
    /// @return 自身引用，便于链式调用。
    ContentControl& contentTemplate(ControlTemplate value);

    /// @brief 当前内容元素。
    /// @return 内容元素；没有元素内容时为空元素。
    const Element& content() const noexcept { return content_; }

    /// @brief 通过 `content(Ref<Widget>)` 附加的控件。
    /// @return 控件引用；内容由元素通道承载时为空引用。
    const Ref<Widget>& contentView() const noexcept { return contentView_; }

    /// @brief 呈现内容所用的控件模板。
    /// @return 当前模板；空模板表示使用设计语言的默认模板。
    const ControlTemplate& contentTemplate() const noexcept { return contentTemplate_; }

private:
    Element contentValue() const { return content_; }
    void writeContent(Element value);

public:
    /// @brief 属性标识：以元素设置的唯一内容。
    ///
    /// 供属性管道声明 `Content << element` 使用；`content(Ref<Widget>)` 的实例通道没有
    /// 对应属性键，因为它不参与元素快照往返。
    static inline const PropertyDescriptor<Element> ContentProperty =
        detail::makeProperty<Element, ContentControl, &ContentControl::writeContent,
                             &ContentControl::contentValue>("ContentControl.Content",
                                                            Invalidation::Measure);

protected:
    /// @brief 构造控件；运行时状态由 `Control` 建立。
    /// @param[in] dispatcher 控件所属的调度器。
    explicit ContentControl(Dispatcher& dispatcher);

    /// @brief 供声明式构建器使用的分离式构造。
    ContentControl() noexcept = default;

    /// @brief 任一内容通道变化后调用。
    ///
    /// 需要自行挂载内容的宿主（拥有实时表面的窗口、滚动容器）会重写它；
    /// 默认实现什么也不做，把挂载留给协调器。
    virtual void onContentChanged() {}

    /// @brief 在内边距盒内测量内容子节点。
    ///
    /// 因此内容控件的大小等于内容尺寸加内边距。
    /// @param[in] availableSize 可用尺寸，单位 DIP。
    /// @return 期望尺寸，单位 DIP。
    Size measure(Size availableSize) override;

    /// @brief 把内容子节点排列进内边距盒。
    /// @param[in] finalRect 最终矩形，单位 DIP。
    void arrange(Rect finalRect) override;

private:
    Element content_;
    Ref<Widget> contentView_;
    ControlTemplate contentTemplate_;
};

} // namespace jewel
