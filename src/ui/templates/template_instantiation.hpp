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
/// 每次试装只收集本层声明与实例的对应关系，验证通过后交给控件。
class TemplateAccess {
public:
    /// @brief 在协调器确定实际挂载实例时记录部件。
    void recordPart(const Element& element, Widget& widget);

    /// @brief 解析并应用控件模板
    ///
    /// 解析顺序为控件覆盖 → 注册表键 → 注册表默认 → 控件默认；解析结果变化时
    /// 重建实例。
    /// @param[in,out] control 目标控件。
    /// @return 发生重建时为 `true`；可在每次协调时安全调用。
    static bool applyTemplate(Control& control);

    /// @brief 模板控件的元素子控件应挂载到的宿主
    /// @param[in,out] control 目标控件。
    /// @return `PART_Content` 部件对应的控件；控件没有模板或未声明该部件时
    /// 返回 `nullptr`。
    static Widget* contentHost(Control& control);

    /// @brief 已实例化模板中快照和协调共用的声明子项宿主。
    /// @param[in,out] control 目标控件。
    /// @return 优先 `PART_Items`，其次 `PART_Content`，没有可写宿主时为空。
    static Widget* childHost(const Control& control);

    /// @brief 控件当前绘制使用的模板
    /// @param[in] control 目标控件。
    /// @return 已解析的模板；没有解析结果时返回无效模板。
    static const ControlTemplate& appliedTemplate(const Control& control);

    /// @brief 控件当前是否持有模板实例
    /// @param[in] control 目标控件。
    /// @return 存在实例时为 `true`。
    static bool hasInstance(const Control& control) { return control.hasTemplateInstance(); }

private:
    static void replaceInstance(Control& control, std::unique_ptr<Control::TemplateInstance> instance);
    static Widget* resolveHost(const std::vector<Control::TemplatePartEntry>& parts);
    bool checkParts(const ControlTemplate& contract) const;
    std::vector<Control::TemplatePartEntry> parts_;
    bool valid_ = true;
};

} // namespace jewel::detail
