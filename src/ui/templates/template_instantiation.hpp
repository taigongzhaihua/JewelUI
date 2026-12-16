#pragma once

/// @file
/// @brief 控件模板实例化的内部接口。
///
/// 协调器在应用控件属性之后调用它，`ContentControl` 也通过它确定内容应放置的
/// 位置（设计 05 §7.3）。作为 `Control` 的友元，实例状态保持私有。
///
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。

#include <jewel/ui/control.hpp>

#include <string_view>

/// @brief 模板实例化的内部实现细节
namespace jewel::detail {

/// @brief 控件模板实例化的框架访问入口
///
/// 负责解析模板、维护实例与部件表，并把元素子控件挂载到内容部件上。
/// @par 线程安全
/// 仅限 UI 线程。
/// @par 生命周期
/// 实例的生存期由控件决定；本类只转发操作，不持有额外状态。
class TemplateAccess {
public:
    /// @brief 解析并应用控件模板
    ///
    /// 解析顺序为控件覆盖 → 注册表键 → 注册表默认 → 控件默认；解析结果变化时
    /// 重建实例。
    /// @param[in,out] control 目标控件。
    /// @return 发生重建时为 `true`；可在每次协调时安全调用。
    static bool applyTemplate(Control& control);

    /// @brief 丢弃当前模板实例
    ///
    /// 取消订阅绑定、遗忘部件并清空模板子控件；卸载时与重建前调用。
    /// @param[in,out] control 目标控件。
    static void detachTemplate(Control& control);

    /// @brief 模板控件的元素子控件应挂载到的宿主
    /// @param[in,out] control 目标控件。
    /// @return `PART_Content` 部件对应的控件；控件没有模板或未声明该部件时
    /// 返回 `nullptr`。
    static Widget* contentHost(Control& control);

    /// @brief 模板控件的元素子项应挂载到的宿主
    /// @param[in,out] control 目标控件。
    /// @return `PART_Items` 部件对应的控件；没有模板或未声明该部件时返回 `nullptr`。
    static Widget* itemsHost(Control& control);

    /// @brief 控件当前绘制使用的模板
    /// @param[in] control 目标控件。
    /// @return 已解析的模板；没有解析结果时返回无效模板。
    static const ControlTemplate& appliedTemplate(const Control& control);

    /// @brief 控件当前是否持有模板实例
    /// @param[in] control 目标控件。
    /// @return 存在实例时为 `true`。
    static bool hasInstance(const Control& control) { return control.hasTemplateInstance(); }

private:
    /// @brief 记录模板元素中带部件名的项
    ///
    /// 按相同顺序遍历模板元素与新挂载的控件。
    /// @param[in] element 当前模板元素。
    /// @param[in] widget 对应控件。
    /// @param[in,out] control 模板宿主控件。
    static void collectParts(const Element& element, Widget& widget, Control& control);

    /// @brief 检查必需部件与部件类型
    ///
    /// 记录缺失的必需部件与类型不匹配的部件。
    /// @param[in] control 模板宿主控件。
    /// @param[in] applied 已应用的模板。
    static void checkParts(Control& control, const ControlTemplate& applied);
};

} // namespace jewel::detail
