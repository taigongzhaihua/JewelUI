#pragma once

/// @file
/// @brief 控件视觉树模板 `ControlTemplate`。

// MSVC 在未传入 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/ui/element.hpp>
#include <jewel/ui/templates/template_binding.hpp>
#include <jewel/ui/templates/template_part.hpp>
#include <jewel/ui/type_id.hpp>
#include <jewel/ui/widget.hpp>

#include <concepts>
#include <memory>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace jewel {

/// @brief 控件用于渲染自身的视觉树模板（设计 05 §7.3）。
///
/// 模板是一个普通 `Element`，再加上控件驱动它所需的信息：承诺的具名部件，
/// 以及把控件属性连接到部件属性的模板绑定。设计语言提供默认模板，模板
/// 注册表把“控件类型 + 键”映射到模板，`Control::templateOverride` 可替换
/// 单个实例的模板。展开模板树由协调器负责（S4.4）。
///
/// @par 线程安全
/// 构造后只读；注册表变更由 UI 线程负责。
/// @par 生命周期
/// 按值持有元素与绑定描述；控件实例各自持有运行时订阅。
class JEWEL_API ControlTemplate {
public:
    /// @brief 构造空模板。
    ControlTemplate() noexcept = default;

    /// @brief 以视觉树构造模板。
    /// @param[in] content 模板的根元素。
    explicit ControlTemplate(Element content) noexcept : content_(std::move(content)) {}

    /// @brief 声明一个具名部件。
    ///
    /// `name` 必须与元素通过 `properties::Part << name` 声明的部件名一致。
    /// @param[in] name 部件名。
    /// @param[in] type 期望的控件类型。
    /// @param[in] required 是否为必需部件。
    /// @return 自身引用。
    ControlTemplate& part(std::string name, TypeId type, bool required = true);

    /// @brief 声明一个具名部件，类型取自 `T::typeTag()`。
    /// @tparam T 部件控件类型。
    /// @param[in] name 部件名。
    /// @param[in] required 是否为必需部件。
    /// @return 自身引用。
    template <class T>
    ControlTemplate& part(std::string name, bool required = true) {
        static_assert(std::is_base_of_v<Widget, T>, "a template part has to be a widget");
        return part(std::move(name), T::typeTag(), required);
    }

    /// @brief 添加一条模板绑定。
    ///
    /// 被模板化控件上的 `source` 驱动名为 `targetPart` 的部件上的 `target`
    /// （设计 05 §7.5）。
    /// @tparam T 属性值类型。
    /// @param[in] source 控件属性键。
    /// @param[in] targetPart 目标部件名。
    /// @param[in] target 部件属性键。
    /// @return 自身引用。
    template <class T>
    ControlTemplate&
    bind(const PropertyDescriptor<T>& source, std::string targetPart, const PropertyDescriptor<T>& target) {
        bindings_.push_back(
            std::make_shared<const TemplateBinding<T>>(source, std::move(targetPart), target));
        return *this;
    }

    /// @brief 判断模板是否包含视觉树。
    /// @return 根元素有效时为 `true`。
    bool isValid() const noexcept { return content_.isValid(); }

    /// @brief 模板根元素。
    /// @return 根元素引用。
    const Element& content() const noexcept { return content_; }

    /// @brief 声明的部件。
    /// @return 部件列表。
    std::span<const TemplatePart> parts() const noexcept { return parts_; }

    /// @brief 声明的模板绑定。
    /// @return 绑定描述列表。
    std::span<const std::shared_ptr<const TemplateBindingBase>> bindings() const noexcept {
        return bindings_;
    }

    /// @brief 判断模板是否声明了某个部件。
    /// @param[in] name 部件名。
    /// @return 已声明时为 `true`。
    bool declaresPart(std::string_view name) const noexcept;

private:
    Element content_;
    std::vector<TemplatePart> parts_;
    std::vector<std::shared_ptr<const TemplateBindingBase>> bindings_;
};

} // namespace jewel
